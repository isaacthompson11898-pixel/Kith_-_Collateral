#include "KC/KCFacade.h"

namespace
{
	const float GSignThickness = 15.f;
	const float GMinSignSize = 80.f;
	const float GSignEdge = 35.f;   // keeps signs off the party walls, so neighbours' signs can't touch
	const float GSignSpacing = 60.f; // between two signs that overlap in height

	int32 PickTrade(const TArray<FKCTrade>& Trades, FKCRng& Rng)
	{
		int32 Total = 0;
		for (const FKCTrade& Trade : Trades)
		{
			Total += FMath::Max(Trade.Weight, 0);
		}
		int32 Roll = Rng.Range(0, FMath::Max(Total - 1, 0));
		for (int32 i = 0; i < Trades.Num(); ++i)
		{
			Roll -= FMath::Max(Trades[i].Weight, 0);
			if (Roll < 0)
			{
				return i;
			}
		}
		return 0;
	}

	/** True when this ground-floor cell's outer wall faces the street with nothing of the building in front of it. */
	bool FacesStreet(const FKCBuildingLayout& Layout, FIntPoint Cell, FIntPoint Dir)
	{
		if (Layout.CellAt(0, Cell) == EKCCellType::Outside)
		{
			return false;
		}
		for (FIntPoint C = Cell + Dir; Layout.InGrid(C); C = C + Dir)
		{
			if (Layout.CellAt(0, C) != EKCCellType::Outside)
			{
				return false;
			}
		}
		return true;
	}

	FVector2D WallMiddle(const FKCBuildingLayout& Layout, FIntPoint Cell, FIntPoint Dir)
	{
		return FVector2D(Layout.GridOrigin.X + (Cell.X + 0.5 + Dir.X * 0.5) * Layout.CellSize,
			Layout.GridOrigin.Y + (Cell.Y + 0.5 + Dir.Y * 0.5) * Layout.CellSize);
	}

	/** Adds the shops and signs of the side facing Dir. */
	void DressSide(const FKCBuildingLayout& Layout, const FKCFacadeParams& Params, FIntPoint Dir, FKCRng& Rng, FKCFacade& Facade)
	{
		const FIntPoint Step = FKCFacadeGenerator::Along(Dir);
		const float Cell = Layout.CellSize;
		const float BoardTop = Layout.StoreyHeight - 10.f;

		// Shops: each run of street-facing cells that belongs to one ground-floor room.
		TArray<FIntPoint> Front;
		for (int32 Y = 0; Y < Layout.GridSize.Y; ++Y)
		{
			for (int32 X = 0; X < Layout.GridSize.X; ++X)
			{
				const FIntPoint C(X, Y);
				if (!FacesStreet(Layout, C, Dir))
				{
					continue;
				}
				Front.Add(C);
				const int32 Room = Layout.Floors[0].RoomIds[Layout.CellIndex(C)];
				auto SameShop = [&](FIntPoint Other)
				{
					return Layout.InGrid(Other) && FacesStreet(Layout, Other, Dir) && Layout.Floors[0].RoomIds[Layout.CellIndex(Other)] == Room;
				};
				// The cell with the street door is left alone, so a one-room building keeps a real door.
				if (Room < 0 || C == Layout.Entrance.Cell || (SameShop(C - Step) && !(C - Step == Layout.Entrance.Cell)))
				{
					continue; // not a room, or already covered by the shop starting further back
				}

				FKCShop Shop;
				Shop.Dir = Dir;
				Shop.FirstCell = C;
				while (SameShop(C + Step * Shop.NumCells) && !(C + Step * Shop.NumCells == Layout.Entrance.Cell))
				{
					++Shop.NumCells;
				}
				const int32 Roll = Rng.Range(0, 99);
				Shop.Front = Roll < Params.OpenPercent ? EKCShopFront::Open : Roll < Params.OpenPercent + Params.CounterPercent ? EKCShopFront::Counter : EKCShopFront::Shut;
				Shop.Trade = PickTrade(Params.Trades, Rng);
				for (const FKCShop& Other : Facade.Shops)
				{
					if (Layout.Floors[0].RoomIds[Layout.CellIndex(Other.FirstCell)] == Room)
					{
						Shop.Trade = Other.Trade; // a corner shop is one business on both streets
						break;
					}
				}
				Facade.Shops.Add(Shop);

				if (BoardTop - Params.ShopHeight > 20.f)
				{
					const FVector2D First = WallMiddle(Layout, C, Dir);
					const FVector2D Last = WallMiddle(Layout, C + Step * (Shop.NumCells - 1), Dir);
					FKCSign Board;
					Board.Dir = Dir;
					Board.WallPoint = FVector2D((First.X + Last.X) * 0.5, (First.Y + Last.Y) * 0.5);
					Board.Bottom = Params.ShopHeight;
					Board.Top = BoardTop;
					Board.Width = Shop.NumCells * Cell - 20.f;
					Board.Reach = 25.f;
					Board.Trade = Shop.Trade;
					Facade.Signs.Add(Board);
				}
			}
		}

		// Hanging signs: scattered over the lower floors, each clear of the others.
		const float Highest = FMath::Min(Params.HighestSign, Layout.Floors.Num() * Layout.StoreyHeight);
		const int32 Wanted = static_cast<int32>(Front.Num() * Cell / 1000.f * Params.SignsPer10m + 0.5f);
		const int32 FirstHanging = Facade.Signs.Num();
		for (int32 Try = 0; Try < Wanted * 12 && Front.Num() > 0 && Facade.Signs.Num() - FirstHanging < Wanted; ++Try)
		{
			const float Tall = FMath::Min(GMinSignSize + static_cast<float>(Rng.Unit()) * (Params.MaxSignTall - GMinSignSize), Highest - Params.LowestSign);
			if (Tall < GMinSignSize)
			{
				break; // building too low for hanging signs
			}
			// Tall signs are narrow, short ones reach further out.
			const float ReachLimit = FMath::Max(Tall > 200.f ? Params.MaxSignReach * 0.5f : Params.MaxSignReach, GMinSignSize);
			const FIntPoint C = Front[Rng.Range(0, Front.Num() - 1)];
			const float Room = Cell * 0.5f - GSignEdge;
			const float Shift = static_cast<float>(Rng.Unit() * 2.0 - 1.0) * Room;
			const FVector2D Middle = WallMiddle(Layout, C, Dir);

			FKCSign Sign;
			Sign.Dir = Dir;
			Sign.bHanging = true;
			Sign.WallPoint = FVector2D(Middle.X + Step.X * Shift, Middle.Y + Step.Y * Shift);
			Sign.Bottom = Params.LowestSign + static_cast<float>(Rng.Unit()) * (Highest - Params.LowestSign - Tall);
			Sign.Top = Sign.Bottom + Tall;
			Sign.Width = GSignThickness;
			Sign.Reach = GMinSignSize + static_cast<float>(Rng.Unit()) * (ReachLimit - GMinSignSize);
			Sign.Trade = PickTrade(Params.Trades, Rng);

			bool bClear = true;
			for (int32 i = FirstHanging; i < Facade.Signs.Num() && bClear; ++i)
			{
				const FKCSign& Other = Facade.Signs[i];
				const double Gap = FMath::Abs((Sign.WallPoint.X - Other.WallPoint.X) * Step.X + (Sign.WallPoint.Y - Other.WallPoint.Y) * Step.Y);
				bClear = Gap >= GSignSpacing || Sign.Bottom > Other.Top + 20.f || Sign.Top < Other.Bottom - 20.f;
			}
			if (bClear)
			{
				Facade.Signs.Add(Sign);
			}
		}
	}
}

FKCFacadeParams::FKCFacadeParams()
{
	Trades.Add(FKCTrade(TEXT("NOODLES"), 498, FLinearColor(0.80f, 0.06f, 0.04f)));
	Trades.Add(FKCTrade(TEXT("ELECTRONICS"), 124, FLinearColor(0.02f, 0.25f, 0.80f)));
	Trades.Add(FKCTrade(TEXT("GOODS"), 121, FLinearColor(0.85f, 0.55f, 0.03f)));
	Trades.Add(FKCTrade(TEXT("REPAIRS"), 108, FLinearColor(0.75f, 0.28f, 0.02f)));
	Trades.Add(FKCTrade(TEXT("GAMES"), 79, FLinearColor(0.45f, 0.05f, 0.70f)));
	Trades.Add(FKCTrade(TEXT("CLOTHES"), 77, FLinearColor(0.80f, 0.10f, 0.40f)));
	Trades.Add(FKCTrade(TEXT("TEA"), 77, FLinearColor(0.10f, 0.45f, 0.15f)));
	Trades.Add(FKCTrade(TEXT("HAIR"), 61, FLinearColor(0.05f, 0.55f, 0.60f)));
	Trades.Add(FKCTrade(TEXT("CLINIC"), 58, FLinearColor(0.02f, 0.60f, 0.25f)));
	Trades.Add(FKCTrade(TEXT("GROCER"), 53, FLinearColor(0.35f, 0.55f, 0.05f)));
	Trades.Add(FKCTrade(TEXT("PAWN"), 15, FLinearColor(0.70f, 0.02f, 0.10f)));
}

const FKCShop* FKCFacade::FindShop(FIntPoint Cell, FIntPoint Dir) const
{
	const FIntPoint Step = FKCFacadeGenerator::Along(Dir);
	for (const FKCShop& Shop : Shops)
	{
		for (int32 k = 0; k < Shop.NumCells && Shop.Dir == Dir; ++k)
		{
			if (Shop.FirstCell + Step * k == Cell)
			{
				return &Shop;
			}
		}
	}
	return nullptr;
}

FKCFacade FKCFacadeGenerator::Generate(const FKCBuildingLayout& Layout, const FKCFacadeParams& Params, const TArray<FIntPoint>& OtherStreetSides)
{
	FKCFacade Facade;
	if (!Params.bShopsAndSigns || Params.Trades.Num() == 0 || Layout.Floors.Num() == 0)
	{
		return Facade;
	}

	// Its own seed stream, so changing the dressing never changes a layout.
	FKCRng Rng(static_cast<uint64>(static_cast<uint32>(Layout.FootprintHash)) + 0xFACADEull);
	DressSide(Layout, Params, Layout.Entrance.Dir, Rng, Facade);
	for (const FIntPoint& Dir : OtherStreetSides)
	{
		if (!(Dir == Layout.Entrance.Dir))
		{
			DressSide(Layout, Params, Dir, Rng, Facade);
		}
	}
	return Facade;
}
