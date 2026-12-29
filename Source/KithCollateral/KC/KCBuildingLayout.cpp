#include "KC/KCBuildingLayout.h"

namespace
{
	const FIntPoint GDirs[4] = { FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1) };
	const int32 GMaxGridSide = 256;

	// Working cell states while a floor is being laid out.
	const uint8 WOutside = 0;
	const uint8 WFree = 1;
	const uint8 WCorridor = 2;
	const uint8 WElevator = 3;
	const uint8 WStairs = 4;
	const uint8 WRoom = 5;

	struct FCore
	{
		FIntPoint Elevator = FIntPoint(0, 0);
		FIntPoint StairA = FIntPoint(0, 0);
		FIntPoint StairB = FIntPoint(0, 0);
		FIntPoint LobbyDir = FIntPoint(0, 0);
		FIntPoint Axis = FIntPoint(0, 0);
		FIntPoint Start = FIntPoint(0, 0);
		int32 Length = 0; // elevator cell + stair cells, in line from Start along Axis
	};

	struct FGrid
	{
		int32 W = 0;
		int32 H = 0;

		bool In(FIntPoint C) const { return C.X >= 0 && C.Y >= 0 && C.X < W && C.Y < H; }
		int32 Idx(FIntPoint C) const { return C.Y * W + C.X; }
		FIntPoint Cell(int32 Index) const { return FIntPoint(Index % W, Index / W); }
		int32 Num() const { return W * H; }
	};

	int64 Quantise(double V)
	{
		return static_cast<int64>(V >= 0.0 ? V + 0.5 : V - 0.5);
	}

	bool PointInPolygon(const TArray<FVector2D>& Pts, double X, double Y)
	{
		bool bInside = false;
		const int32 N = Pts.Num();
		for (int32 i = 0, j = N - 1; i < N; j = i++)
		{
			const double Xi = Pts[i].X, Yi = Pts[i].Y, Xj = Pts[j].X, Yj = Pts[j].Y;
			if ((Yi > Y) != (Yj > Y) && X < (Xj - Xi) * (Y - Yi) / (Yj - Yi) + Xi)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}

	/** Flood fill over cells where Passable is non-zero, from Start. Sets OutReached to 1 for every cell reached. */
	void Flood(const FGrid& G, const TArray<uint8>& Passable, FIntPoint Start, TArray<uint8>& OutReached)
	{
		OutReached.Init(0, G.Num());
		if (!G.In(Start) || !Passable[G.Idx(Start)])
		{
			return;
		}
		TArray<int32> Queue;
		Queue.Add(G.Idx(Start));
		OutReached[G.Idx(Start)] = 1;
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const FIntPoint C = G.Cell(Queue[Head]);
			for (const FIntPoint& D : GDirs)
			{
				const FIntPoint N = C + D;
				if (G.In(N) && Passable[G.Idx(N)] && !OutReached[G.Idx(N)])
				{
					OutReached[G.Idx(N)] = 1;
					Queue.Add(G.Idx(N));
				}
			}
		}
	}

	/** Cells of the footprint: a cell counts when its centre and all four corners are inside the outline. */
	void Rasterise(const FKCBuildingFootprint& Footprint, double CellSize, FGrid& OutGrid, FVector2D& OutOrigin, TArray<uint8>& OutMask)
	{
		OutGrid = FGrid();
		OutOrigin = FVector2D(0.0, 0.0);
		OutMask.Reset();
		const TArray<FVector2D>& Pts = Footprint.Points;
		if (Pts.Num() < 3 || CellSize <= 0.0)
		{
			return;
		}

		double MinX = Pts[0].X, MaxX = Pts[0].X, MinY = Pts[0].Y, MaxY = Pts[0].Y;
		for (const FVector2D& P : Pts)
		{
			MinX = FMath::Min(MinX, static_cast<double>(P.X));
			MaxX = FMath::Max(MaxX, static_cast<double>(P.X));
			MinY = FMath::Min(MinY, static_cast<double>(P.Y));
			MaxY = FMath::Max(MaxY, static_cast<double>(P.Y));
		}

		OutGrid.W = FMath::Min(static_cast<int32>((MaxX - MinX) / CellSize + 1e-6), GMaxGridSide);
		OutGrid.H = FMath::Min(static_cast<int32>((MaxY - MinY) / CellSize + 1e-6), GMaxGridSide);
		if (OutGrid.W <= 0 || OutGrid.H <= 0)
		{
			OutGrid = FGrid();
			return;
		}

		// Centre the grid in the outline so leftover space is shared between opposite walls.
		OutOrigin = FVector2D(MinX + ((MaxX - MinX) - OutGrid.W * CellSize) * 0.5, MinY + ((MaxY - MinY) - OutGrid.H * CellSize) * 0.5);

		const double Inset = 1.0; // test just inside the cell so outlines that run along cell edges still count
		OutMask.Init(0, OutGrid.Num());
		for (int32 Y = 0; Y < OutGrid.H; ++Y)
		{
			for (int32 X = 0; X < OutGrid.W; ++X)
			{
				const double X0 = OutOrigin.X + X * CellSize + Inset, X1 = OutOrigin.X + (X + 1) * CellSize - Inset;
				const double Y0 = OutOrigin.Y + Y * CellSize + Inset, Y1 = OutOrigin.Y + (Y + 1) * CellSize - Inset;
				const bool bIn = PointInPolygon(Pts, (X0 + X1) * 0.5, (Y0 + Y1) * 0.5)
					&& PointInPolygon(Pts, X0, Y0) && PointInPolygon(Pts, X1, Y0)
					&& PointInPolygon(Pts, X0, Y1) && PointInPolygon(Pts, X1, Y1);
				OutMask[OutGrid.Idx(FIntPoint(X, Y))] = bIn ? 1 : 0;
			}
		}

		// Keep only the largest connected piece.
		TArray<uint8> Seen;
		Seen.Init(0, OutGrid.Num());
		TArray<uint8> Best;
		int32 BestCount = 0;
		for (int32 i = 0; i < OutGrid.Num(); ++i)
		{
			if (!OutMask[i] || Seen[i])
			{
				continue;
			}
			TArray<uint8> Piece;
			Flood(OutGrid, OutMask, OutGrid.Cell(i), Piece);
			int32 Count = 0;
			for (int32 k = 0; k < OutGrid.Num(); ++k)
			{
				if (Piece[k])
				{
					Seen[k] = 1;
					++Count;
				}
			}
			if (Count > BestCount)
			{
				BestCount = Count;
				Best = Piece;
			}
		}
		if (BestCount > 0)
		{
			OutMask = Best;
		}
	}

	int32 CountCells(const TArray<uint8>& Mask)
	{
		int32 Count = 0;
		for (const uint8 V : Mask)
		{
			Count += V ? 1 : 0;
		}
		return Count;
	}

	/**
	 * Picks where the core goes: CoreLength cells in a row with a lobby of the same length beside them, as central as possible,
	 * running along the footprint's longer side. Prefers spots that don't cut any floor space off from the lobby.
	 * On success Mask is reduced to the cells that can be reached from the lobby (plus the core).
	 */
	bool PlaceCore(const FGrid& G, TArray<uint8>& Mask, int32 CoreLength, FKCRng& Rng, FCore& OutCore)
	{
		struct FCandidate
		{
			FIntPoint Start;
			FIntPoint Axis;
			FIntPoint Lobby;
			double Score;
		};

		double CentreX = 0.0, CentreY = 0.0;
		int32 MinX = G.W, MaxX = -1, MinY = G.H, MaxY = -1, Count = 0;
		for (int32 i = 0; i < G.Num(); ++i)
		{
			if (Mask[i])
			{
				const FIntPoint C = G.Cell(i);
				CentreX += C.X + 0.5;
				CentreY += C.Y + 0.5;
				MinX = FMath::Min(MinX, C.X);
				MaxX = FMath::Max(MaxX, C.X);
				MinY = FMath::Min(MinY, C.Y);
				MaxY = FMath::Max(MaxY, C.Y);
				++Count;
			}
		}
		if (Count < CoreLength * 2)
		{
			return false;
		}
		CentreX /= Count;
		CentreY /= Count;
		const bool bLongX = (MaxX - MinX) >= (MaxY - MinY);

		TArray<FCandidate> Candidates;
		for (int32 AxisIndex = 0; AxisIndex < 2; ++AxisIndex)
		{
			const FIntPoint Axis = AxisIndex == 0 ? FIntPoint(1, 0) : FIntPoint(0, 1);
			const FIntPoint Perp = AxisIndex == 0 ? FIntPoint(0, 1) : FIntPoint(1, 0);
			const double AxisPenalty = ((AxisIndex == 0) == bLongX) ? 0.0 : 1.0e6;
			for (int32 i = 0; i < G.Num(); ++i)
			{
				const FIntPoint Start = G.Cell(i);
				for (int32 Side = -1; Side <= 1; Side += 2)
				{
					const FIntPoint Lobby = Perp * Side;
					bool bFits = true;
					double BlockX = 0.0, BlockY = 0.0;
					for (int32 k = 0; k < CoreLength && bFits; ++k)
					{
						const FIntPoint CoreCell = Start + Axis * k;
						const FIntPoint LobbyCell = CoreCell + Lobby;
						bFits = G.In(CoreCell) && G.In(LobbyCell) && Mask[G.Idx(CoreCell)] && Mask[G.Idx(LobbyCell)];
						BlockX += CoreCell.X + LobbyCell.X + 1.0;
						BlockY += CoreCell.Y + LobbyCell.Y + 1.0;
					}
					if (!bFits)
					{
						continue;
					}
					const double Dx = BlockX / (2.0 * CoreLength) - CentreX, Dy = BlockY / (2.0 * CoreLength) - CentreY;
					FCandidate Candidate;
					Candidate.Start = Start;
					Candidate.Axis = Axis;
					Candidate.Lobby = Lobby;
					Candidate.Score = AxisPenalty + Dx * Dx + Dy * Dy + Rng.Range(0, 999) * 1.0e-7; // seeded tie-break
					Candidates.Add(Candidate);
				}
			}
		}
		if (Candidates.Num() == 0)
		{
			return false;
		}

		// Try candidates best first; take the first that leaves the rest of the floor in one piece.
		TArray<uint8> Tried;
		Tried.Init(0, Candidates.Num());
		int32 Fallback = -1;
		TArray<uint8> FallbackReach;
		for (int32 Attempt = 0; Attempt < Candidates.Num(); ++Attempt)
		{
			int32 Pick = -1;
			for (int32 i = 0; i < Candidates.Num(); ++i)
			{
				if (!Tried[i] && (Pick < 0 || Candidates[i].Score < Candidates[Pick].Score))
				{
					Pick = i;
				}
			}
			Tried[Pick] = 1;
			const FCandidate& C = Candidates[Pick];

			TArray<uint8> Passable = Mask;
			for (int32 k = 0; k < CoreLength; ++k)
			{
				Passable[G.Idx(C.Start + C.Axis * k)] = 0;
			}
			TArray<uint8> Reach;
			Flood(G, Passable, C.Start + C.Lobby, Reach);
			const bool bWhole = CountCells(Reach) == Count - CoreLength;
			if (Fallback < 0)
			{
				Fallback = Pick;
				FallbackReach = Reach;
			}
			if (bWhole || Attempt == Candidates.Num() - 1)
			{
				const int32 Use = bWhole ? Pick : Fallback;
				const FCandidate& Chosen = Candidates[Use];
				const bool bElevatorFirst = Rng.Range(0, 1) == 0;
				OutCore.Axis = Chosen.Axis;
				OutCore.LobbyDir = Chosen.Lobby;
				OutCore.Elevator = Chosen.Start + Chosen.Axis * (bElevatorFirst ? 0 : CoreLength - 1);
				OutCore.StairA = Chosen.Start + Chosen.Axis * (bElevatorFirst ? 1 : CoreLength - 2);
				OutCore.Start = Chosen.Start;
				OutCore.Length = CoreLength;
				OutCore.StairB = Chosen.Start + Chosen.Axis * (bElevatorFirst ? CoreLength - 1 : 0);

				// Anything the core cuts off from the lobby is sealed.
				Mask = bWhole ? Reach : FallbackReach;
				for (int32 k = 0; k < CoreLength; ++k)
				{
					Mask[G.Idx(Chosen.Start + Chosen.Axis * k)] = 1;
				}
				return true;
			}
		}
		return false;
	}

	bool IsCoreCell(const FCore& Core, FIntPoint C)
	{
		for (int32 k = 0; k < Core.Length; ++k)
		{
			if (Core.Start + Core.Axis * k == C)
			{
				return true;
			}
		}
		return false;
	}

	bool TouchesCorridor(const FGrid& G, const TArray<uint8>& Work, FIntPoint C)
	{
		for (const FIntPoint& D : GDirs)
		{
			const FIntPoint N = C + D;
			if (G.In(N) && Work[G.Idx(N)] == WCorridor)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Distance of every free cell from the nearest corridor (1 = next to one), walking only through free cells.
	 * OutParent is the cell one step closer to the corridor, or -1.
	 */
	void CorridorDistances(const FGrid& G, const TArray<uint8>& Work, TArray<int32>& OutDist, TArray<int32>& OutParent)
	{
		OutDist.Init(-1, G.Num());
		OutParent.Init(-1, G.Num());
		TArray<int32> Queue;
		for (int32 i = 0; i < G.Num(); ++i)
		{
			if (Work[i] == WFree && TouchesCorridor(G, Work, G.Cell(i)))
			{
				OutDist[i] = 1;
				Queue.Add(i);
			}
		}
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const int32 Index = Queue[Head];
			const FIntPoint C = G.Cell(Index);
			for (const FIntPoint& D : GDirs)
			{
				const FIntPoint N = C + D;
				if (G.In(N) && Work[G.Idx(N)] == WFree && OutDist[G.Idx(N)] < 0)
				{
					OutDist[G.Idx(N)] = OutDist[Index] + 1;
					OutParent[G.Idx(N)] = Index;
					Queue.Add(G.Idx(N));
				}
			}
		}
	}

	/** Splits a set of cells into its connected pieces. */
	void ConnectedPieces(const FGrid& G, const TArray<int32>& Cells, TArray<TArray<int32>>& OutPieces)
	{
		TArray<int32> PieceOf;
		PieceOf.Init(-2, G.Num()); // -2 not in the set, -1 in the set and unvisited
		for (const int32 Index : Cells)
		{
			PieceOf[Index] = -1;
		}
		for (const int32 Seed : Cells)
		{
			if (PieceOf[Seed] != -1)
			{
				continue;
			}
			const int32 PieceIndex = OutPieces.Num();
			TArray<int32> Piece;
			Piece.Add(Seed);
			PieceOf[Seed] = PieceIndex;
			for (int32 Head = 0; Head < Piece.Num(); ++Head)
			{
				const FIntPoint C = G.Cell(Piece[Head]);
				for (const FIntPoint& D : GDirs)
				{
					const FIntPoint N = C + D;
					if (G.In(N) && PieceOf[G.Idx(N)] == -1)
					{
						PieceOf[G.Idx(N)] = PieceIndex;
						Piece.Add(G.Idx(N));
					}
				}
			}
			OutPieces.Add(Piece);
		}
	}

	bool PieceIsUsableRoom(const FGrid& G, const TArray<uint8>& Work, const TArray<int32>& Piece, int32 MinCells)
	{
		if (Piece.Num() < MinCells)
		{
			return false;
		}
		for (const int32 Index : Piece)
		{
			if (TouchesCorridor(G, Work, G.Cell(Index)))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Tries to cut a block of free cells in two with a straight wall so that every resulting piece is big enough
	 * and still touches a corridor. Longer side first, cut position seeded.
	 */
	bool SplitBlock(const FGrid& G, const TArray<uint8>& Work, const TArray<int32>& Block, int32 MinCells, FKCRng& Rng, TArray<TArray<int32>>& OutPieces)
	{
		int32 MinX = G.W, MaxX = -1, MinY = G.H, MaxY = -1;
		for (const int32 Index : Block)
		{
			const FIntPoint C = G.Cell(Index);
			MinX = FMath::Min(MinX, C.X);
			MaxX = FMath::Max(MaxX, C.X);
			MinY = FMath::Min(MinY, C.Y);
			MaxY = FMath::Max(MaxY, C.Y);
		}
		const bool bXFirst = (MaxX - MinX) >= (MaxY - MinY);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const bool bAlongX = (Pass == 0) == bXFirst;
			const int32 Lo = bAlongX ? MinX : MinY;
			const int32 Extent = (bAlongX ? MaxX : MaxY) - Lo + 1;
			if (Extent < 2)
			{
				continue;
			}
			const int32 Offset = Rng.Range(0, Extent - 2);
			for (int32 Try = 0; Try < Extent - 1; ++Try)
			{
				const int32 Cut = Lo + 1 + (Offset + Try) % (Extent - 1); // cells below Cut go one side
				TArray<int32> Low, High;
				for (const int32 Index : Block)
				{
					const FIntPoint C = G.Cell(Index);
					if ((bAlongX ? C.X : C.Y) < Cut)
					{
						Low.Add(Index);
					}
					else
					{
						High.Add(Index);
					}
				}
				TArray<TArray<int32>> Pieces;
				ConnectedPieces(G, Low, Pieces);
				ConnectedPieces(G, High, Pieces);
				bool bAllUsable = Pieces.Num() >= 2;
				for (const TArray<int32>& Piece : Pieces)
				{
					bAllUsable = bAllUsable && PieceIsUsableRoom(G, Work, Piece, MinCells);
				}
				if (bAllUsable)
				{
					OutPieces = Pieces;
					return true;
				}
			}
		}
		return false;
	}

	/** Lays out one floor. Mask holds the usable cells (core included); Core is null below the core tiers. */
	void BuildFloor(const FGrid& G, const TArray<uint8>& Mask, const FCore* Core, EKCLayoutTier Tier, const FKCBuildingParams& Params,
		FKCRng& Rng, bool bGroundFloor, FIntPoint EntranceCell, FKCFloorLayout& Out)
	{
		TArray<uint8> Work;
		Work.Init(WOutside, G.Num());
		for (int32 i = 0; i < G.Num(); ++i)
		{
			Work[i] = Mask[i] ? WFree : WOutside;
		}

		TArray<TArray<int32>> Rooms;

		if (Tier == EKCLayoutTier::SingleRoom)
		{
			TArray<int32> All;
			for (int32 i = 0; i < G.Num(); ++i)
			{
				if (Work[i] == WFree)
				{
					All.Add(i);
				}
			}
			Rooms.Add(All);
		}
		else if (Core)
		{
			for (int32 k = 0; k < Core->Length; ++k)
			{
				Work[G.Idx(Core->Start + Core->Axis * k)] = WStairs;
			}
			Work[G.Idx(Core->Elevator)] = WElevator;

			if (Tier == EKCLayoutTier::CoreAndLobby)
			{
				for (int32 i = 0; i < G.Num(); ++i)
				{
					if (Work[i] == WFree)
					{
						Work[i] = WCorridor;
					}
				}
			}
			else
			{
				// Lobby in front of the core, then a spine corridor running on from both ends of it. Narrow buildings
				// stop at the lobby, so the front and back rooms keep the full width.
				for (int32 k = 0; k < Core->Length; ++k)
				{
					Work[G.Idx(Core->Start + Core->Axis * k + Core->LobbyDir)] = WCorridor;
				}
				const bool bNarrow = (Core->Axis.X != 0 ? G.H : G.W) <= 3;
				for (int32 Sign = -1; Sign <= 1 && !bNarrow; Sign += 2)
				{
					const FIntPoint End = Core->Start + Core->Axis * (Sign < 0 ? 0 : Core->Length - 1) + Core->LobbyDir;
					for (FIntPoint C = End + Core->Axis * Sign; G.In(C) && Work[G.Idx(C)] == WFree; C = C + Core->Axis * Sign)
					{
						Work[G.Idx(C)] = WCorridor;
					}
				}

				// Ground floor: a hall from the street door to the nearest corridor.
				if (bGroundFloor && G.In(EntranceCell) && Work[G.Idx(EntranceCell)] == WFree)
				{
					TArray<int32> Dist, Parent;
					CorridorDistances(G, Work, Dist, Parent);
					for (int32 Index = G.Idx(EntranceCell); Index >= 0; Index = Parent[Index])
					{
						Work[Index] = WCorridor;
					}
				}

				// Cut branch corridors until no free cell is deeper than MaxRoomDepth.
				const int32 MaxDepth = FMath::Max(Params.MaxRoomDepth, 1);
				for (int32 Guard = 0; Guard < G.Num(); ++Guard)
				{
					TArray<int32> Dist, Parent;
					CorridorDistances(G, Work, Dist, Parent);
					int32 Far = -1;
					for (int32 i = 0; i < G.Num(); ++i)
					{
						if (Dist[i] > MaxDepth && (Far < 0 || Dist[i] > Dist[Far]))
						{
							Far = i;
						}
					}
					if (Far < 0)
					{
						break;
					}
					for (int32 Index = Parent[Far]; Index >= 0; Index = Parent[Index])
					{
						Work[Index] = WCorridor;
					}
				}

				// What is left becomes rooms: split each block while every part keeps corridor access.
				TArray<int32> Free;
				for (int32 i = 0; i < G.Num(); ++i)
				{
					if (Work[i] == WFree)
					{
						Free.Add(i);
					}
				}
				TArray<TArray<int32>> Pending;
				ConnectedPieces(G, Free, Pending);
				const int32 MaxCells = FMath::Max(Params.MaxRoomCells, 1);
				const int32 MinCells = FMath::Max(Params.MinRoomCells, 1);
				while (Pending.Num() > 0)
				{
					const TArray<int32> Block = Pending.Pop();
					TArray<TArray<int32>> Pieces;
					if (Block.Num() > MaxCells && SplitBlock(G, Work, Block, MinCells, Rng, Pieces))
					{
						for (const TArray<int32>& Piece : Pieces)
						{
							Pending.Add(Piece);
						}
					}
					else
					{
						Rooms.Add(Block);
					}
				}
			}
		}

		// Write the floor out.
		Out.Cells.Init(EKCCellType::Outside, G.Num());
		Out.RoomIds.Init(-1, G.Num());
		Out.RoomCount = Rooms.Num();
		Out.Doors.Reset();
		for (int32 i = 0; i < G.Num(); ++i)
		{
			switch (Work[i])
			{
			case WCorridor: Out.Cells[i] = EKCCellType::Corridor; break;
			case WElevator: Out.Cells[i] = EKCCellType::Elevator; break;
			case WStairs: Out.Cells[i] = EKCCellType::Stairs; break;
			default: break;
			}
		}
		for (int32 RoomIndex = 0; RoomIndex < Rooms.Num(); ++RoomIndex)
		{
			for (const int32 Index : Rooms[RoomIndex])
			{
				Out.Cells[Index] = EKCCellType::Room;
				Out.RoomIds[Index] = RoomIndex;
				Work[Index] = WRoom;
			}
		}

		// One door per room onto a corridor, seeded.
		for (int32 RoomIndex = 0; RoomIndex < Rooms.Num(); ++RoomIndex)
		{
			TArray<FKCLayoutDoor> Options;
			for (const int32 Index : Rooms[RoomIndex])
			{
				const FIntPoint C = G.Cell(Index);
				for (const FIntPoint& D : GDirs)
				{
					const FIntPoint N = C + D;
					if (G.In(N) && Work[G.Idx(N)] == WCorridor)
					{
						FKCLayoutDoor Door;
						Door.Cell = C;
						Door.Dir = D;
						Options.Add(Door);
					}
				}
			}
			if (Options.Num() > 0)
			{
				Out.Doors.Add(Options[Rng.Range(0, Options.Num() - 1)]);
			}
		}

		if (Core)
		{
			FKCLayoutDoor ElevatorDoor;
			ElevatorDoor.Cell = Core->Elevator;
			ElevatorDoor.Dir = Core->LobbyDir;
			Out.Doors.Add(ElevatorDoor);

			FKCLayoutDoor StairDoor;
			StairDoor.Cell = Core->StairA;
			StairDoor.Dir = Core->LobbyDir;
			Out.Doors.Add(StairDoor);
		}
	}

	/** Every cell of the stairwell, from the landing end to the far end, is stairs on this floor. */
	bool StairsIntact(const FKCBuildingLayout& Layout, int32 Floor)
	{
		const FIntPoint Step = Layout.StairCellA - Layout.ElevatorCell;
		const FIntPoint Run = Layout.StairCellB - Layout.StairCellA;
		for (int32 k = 0; k <= FMath::Abs(Run.X) + FMath::Abs(Run.Y); ++k)
		{
			if (Layout.CellAt(Floor, Layout.StairCellA + Step * k) != EKCCellType::Stairs)
			{
				return false;
			}
		}
		return true;
	}

	bool SameDoor(const FKCLayoutDoor& Door, FIntPoint A, FIntPoint B)
	{
		return (Door.Cell == A && Door.Cell + Door.Dir == B) || (Door.Cell == B && Door.Cell + Door.Dir == A);
	}
}

bool FKCBuildingLayout::HasDoorBetween(int32 Floor, FIntPoint A, FIntPoint B) const
{
	if (Floor == 0 && SameDoor(Entrance, A, B))
	{
		return true;
	}
	for (const FKCLayoutDoor& Door : Floors[Floor].Doors)
	{
		if (SameDoor(Door, A, B))
		{
			return true;
		}
	}
	return false;
}

bool FKCBuildingLayout::IsOpenBetween(int32 Floor, FIntPoint A, FIntPoint B) const
{
	const EKCCellType TypeA = CellAt(Floor, A);
	const EKCCellType TypeB = CellAt(Floor, B);
	if (TypeA == EKCCellType::Outside || TypeB == EKCCellType::Outside)
	{
		return false;
	}
	if (TypeA == TypeB)
	{
		if (TypeA == EKCCellType::Corridor || TypeA == EKCCellType::Stairs)
		{
			return true;
		}
		if (TypeA == EKCCellType::Room && Floors[Floor].RoomIds[CellIndex(A)] == Floors[Floor].RoomIds[CellIndex(B)])
		{
			return true;
		}
	}
	return HasDoorBetween(Floor, A, B);
}

int32 FKCBuildingGenerator::HashFootprint(const FKCBuildingFootprint& Footprint)
{
	// FNV-1a over centimetre-rounded values: stable across engine versions and platforms.
	uint32 Hash = 2166136261u;
	auto Mix = [&Hash](int64 Value)
	{
		for (int32 Byte = 0; Byte < 8; ++Byte)
		{
			Hash ^= static_cast<uint32>((static_cast<uint64>(Value) >> (Byte * 8)) & 0xFFu);
			Hash *= 16777619u;
		}
	};
	Mix(Footprint.Points.Num());
	for (const FVector2D& P : Footprint.Points)
	{
		Mix(Quantise(P.X));
		Mix(Quantise(P.Y));
	}
	Mix(Quantise(Footprint.Height));
	Mix(Quantise(Footprint.EntrancePoint.X));
	Mix(Quantise(Footprint.EntrancePoint.Y));
	if (Footprint.Variation != 0) // buildings without one keep the hash they had before it existed
	{
		Mix(Footprint.Variation);
	}
	return static_cast<int32>(Hash);
}

FKCBuildingLayout FKCBuildingGenerator::Generate(const FKCBuildingFootprint& Footprint, const FKCBuildingParams& Params)
{
	FKCBuildingLayout Layout;
	Layout.Version = GeneratorVersion;
	Layout.FootprintHash = HashFootprint(Footprint);
	Layout.CellSize = Params.CellSize;
	Layout.StoreyHeight = Params.StoreyHeight;

	FGrid G;
	TArray<uint8> Mask;
	Rasterise(Footprint, Params.CellSize, G, Layout.GridOrigin, Mask);
	if (G.Num() == 0 || CountCells(Mask) == 0)
	{
		return Layout; // Tier None
	}
	Layout.GridSize = FIntPoint(G.W, G.H);

	FKCRng Rng(static_cast<uint64>(static_cast<uint32>(Layout.FootprintHash)) * 0x2545F4914F6CDD1Dull + 0x9E3779B97F4A7C15ull);

	FCore Core;
	const int32 StairCells = FMath::Max(static_cast<int32>((Params.MinStairLength + Params.CellSize - 1.f) / Params.CellSize), 2);
	const bool bHasCore = PlaceCore(G, Mask, StairCells + 1, Rng, Core);
	if (!bHasCore)
	{
		Layout.Tier = EKCLayoutTier::SingleRoom;
	}
	else
	{
		Layout.Tier = CountCells(Mask) >= Params.MinFullCells ? EKCLayoutTier::Full : EKCLayoutTier::CoreAndLobby;
		Layout.ElevatorCell = Core.Elevator;
		Layout.StairCellA = Core.StairA;
		Layout.StairCellB = Core.StairB;
		Layout.LobbyDir = Core.LobbyDir;
	}

	// Street door: the outer wall segment nearest the entrance point, never on a core cell.
	double BestDistance = -1.0;
	for (int32 i = 0; i < G.Num(); ++i)
	{
		const FIntPoint C = G.Cell(i);
		if (!Mask[i] || (bHasCore && IsCoreCell(Core, C)))
		{
			continue;
		}
		for (const FIntPoint& D : GDirs)
		{
			const FIntPoint N = C + D;
			if (G.In(N) && Mask[G.Idx(N)])
			{
				continue;
			}
			const double MidX = Layout.GridOrigin.X + (C.X + 0.5 + D.X * 0.5) * Params.CellSize;
			const double MidY = Layout.GridOrigin.Y + (C.Y + 0.5 + D.Y * 0.5) * Params.CellSize;
			const double Dx = MidX - Footprint.EntrancePoint.X, Dy = MidY - Footprint.EntrancePoint.Y;
			const double Distance = Dx * Dx + Dy * Dy;
			if (BestDistance < 0.0 || Distance < BestDistance)
			{
				BestDistance = Distance;
				Layout.Entrance.Cell = C;
				Layout.Entrance.Dir = D;
			}
		}
	}

	const int32 Storeys = bHasCore
		? FMath::Clamp(static_cast<int32>(Footprint.Height / FMath::Max(Params.StoreyHeight, 1.f)), 1, FMath::Max(Params.MaxStoreys, 1))
		: 1;
	for (int32 Floor = 0; Floor < Storeys; ++Floor)
	{
		FKCFloorLayout FloorLayout;
		BuildFloor(G, Mask, bHasCore ? &Core : nullptr, Layout.Tier, Params, Rng, Floor == 0, Layout.Entrance.Cell, FloorLayout);
		Layout.Floors.Add(FloorLayout);
	}
	return Layout;
}

bool FKCBuildingGenerator::Validate(const FKCBuildingLayout& Layout, FString& OutError)
{
	if (Layout.Tier == EKCLayoutTier::None)
	{
		OutError = TEXT("layout is empty");
		return false;
	}
	const int32 NumCells = Layout.GridSize.X * Layout.GridSize.Y;
	if (NumCells <= 0 || Layout.Floors.Num() == 0)
	{
		OutError = TEXT("no grid or no floors");
		return false;
	}

	FGrid G;
	G.W = Layout.GridSize.X;
	G.H = Layout.GridSize.Y;

	if (!Layout.InGrid(Layout.Entrance.Cell) || Layout.CellAt(0, Layout.Entrance.Cell) == EKCCellType::Outside
		|| Layout.CellAt(0, Layout.Entrance.Cell + Layout.Entrance.Dir) != EKCCellType::Outside)
	{
		OutError = TEXT("street door does not lead from an interior cell to the outside");
		return false;
	}

	const bool bCore = Layout.HasCore();
	if (bCore)
	{
		const FIntPoint Step = Layout.StairCellA - Layout.ElevatorCell;
		const FIntPoint Run = Layout.StairCellB - Layout.StairCellA;
		const int32 RunCells = FMath::Abs(Run.X) + FMath::Abs(Run.Y);
		const bool bInLine = FMath::Abs(Step.X) + FMath::Abs(Step.Y) == 1 && RunCells >= 1 && Run == Step * RunCells;
		if (!bInLine || !Layout.InGrid(Layout.ElevatorCell) || !Layout.InGrid(Layout.StairCellB))
		{
			OutError = TEXT("core cells are not in a row");
			return false;
		}
	}
	else if (Layout.Floors.Num() != 1)
	{
		OutError = TEXT("a building without a core must be one storey");
		return false;
	}

	for (int32 Floor = 0; Floor < Layout.Floors.Num(); ++Floor)
	{
		const FKCFloorLayout& F = Layout.Floors[Floor];
		if (F.Cells.Num() != NumCells || F.RoomIds.Num() != NumCells)
		{
			OutError = TEXT("floor arrays do not match the grid");
			return false;
		}

		if (bCore)
		{
			const FIntPoint LobbyA = Layout.StairCellA + Layout.LobbyDir;
			const FIntPoint LobbyElevator = Layout.ElevatorCell + Layout.LobbyDir;
			if (Layout.CellAt(Floor, Layout.ElevatorCell) != EKCCellType::Elevator
				|| !StairsIntact(Layout, Floor))
			{
				OutError = TEXT("core is missing or moved on a floor");
				return false;
			}
			if (Layout.CellAt(Floor, LobbyA) != EKCCellType::Corridor || Layout.CellAt(Floor, LobbyElevator) != EKCCellType::Corridor
				|| !Layout.HasDoorBetween(Floor, Layout.StairCellA, LobbyA) || !Layout.HasDoorBetween(Floor, Layout.ElevatorCell, LobbyElevator))
			{
				OutError = TEXT("elevator or stairs do not open onto the lobby");
				return false;
			}
		}

		// Every room needs a door onto a corridor (a lone room with no corridor uses the street door).
		TArray<uint8> RoomHasDoor;
		RoomHasDoor.Init(0, F.RoomCount);
		for (const FKCLayoutDoor& Door : F.Doors)
		{
			const FIntPoint Other = Door.Cell + Door.Dir;
			if (!Layout.InGrid(Door.Cell) || !Layout.InGrid(Other) || FMath::Abs(Door.Dir.X) + FMath::Abs(Door.Dir.Y) != 1)
			{
				OutError = TEXT("door is off the grid");
				return false;
			}
			if (Layout.CellAt(Floor, Door.Cell) == EKCCellType::Room && Layout.CellAt(Floor, Other) == EKCCellType::Corridor)
			{
				RoomHasDoor[F.RoomIds[Layout.CellIndex(Door.Cell)]] = 1;
			}
		}
		if (bCore)
		{
			for (int32 RoomIndex = 0; RoomIndex < F.RoomCount; ++RoomIndex)
			{
				if (!RoomHasDoor[RoomIndex])
				{
					OutError = TEXT("a room has no door onto a corridor");
					return false;
				}
			}
		}

		// Everything on the floor must be walkable from where you arrive: the street door, or the stair landing.
		const FIntPoint Start = (Floor == 0) ? Layout.Entrance.Cell : Layout.StairCellA;
		TArray<uint8> Reached;
		Reached.Init(0, NumCells);
		TArray<int32> Queue;
		Queue.Add(Layout.CellIndex(Start));
		Reached[Layout.CellIndex(Start)] = 1;
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const FIntPoint C = G.Cell(Queue[Head]);
			for (const FIntPoint& D : GDirs)
			{
				const FIntPoint N = C + D;
				if (Layout.InGrid(N) && !Reached[Layout.CellIndex(N)] && Layout.IsOpenBetween(Floor, C, N))
				{
					Reached[Layout.CellIndex(N)] = 1;
					Queue.Add(Layout.CellIndex(N));
				}
			}
		}
		for (int32 i = 0; i < NumCells; ++i)
		{
			if (F.Cells[i] != EKCCellType::Outside && !Reached[i])
			{
				OutError = TEXT("part of a floor cannot be reached");
				return false;
			}
		}
	}

	OutError = FString();
	return true;
}
