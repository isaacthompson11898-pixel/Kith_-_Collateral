#include "KC/KCStreetLayout.h"
#include "KC/KCBuildingLayout.h"

namespace
{
	/** Ground still to be divided, or a finished block, with the width of the street along each side. */
	struct FKCGround
	{
		double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0;
		float LowX = 0.f, HighX = 0.f, LowY = 0.f, HighY = 0.f;
		int32 Cuts = 0;
	};

	struct FKCStreetBuilder
	{
		const FKCStreetProfile& P;
		FKCRng Rng;
		FKCNeighbourhood Out;

		FKCStreetBuilder(const FKCStreetProfile& InProfile, int32 Seed)
			: P(InProfile), Rng(static_cast<uint64>(static_cast<uint32>(Seed)) + 0x5EED5EEDull) {}

		/** Narrowest and widest a block can be and still be two rows deep with a lane, not a yard, behind them. */
		double MinBlock() const { return 2.0 * P.Depth.Low + P.LaneWidth.Low; }
		double MaxBlock() const { return 2.0 * P.Depth.High + P.LaneWidth.High; }

		float PlotSize(int32 Steps) const { return Steps * P.PlotStep + P.PlotWall; }
		int32 StepsIn(double Length) const { return static_cast<int32>((Length - P.PlotWall + 0.01) / P.PlotStep); }

		/** True when a side this long can become whole blocks without leaving a wide yard. */
		bool DividesWell(double Side) const
		{
			return Side <= MaxBlock() || Side >= 2.0 * MinBlock() + P.SideStreetWidth;
		}

		/** Where to start a street of this width across a side From..To; Other is the ground's size the other way. */
		double PickCut(double From, double To, double Width, double Other)
		{
			const double Lowest = From + MinBlock();
			const double Highest = To - MinBlock() - Width;
			double Cut = (Lowest + Highest) * 0.5;
			for (int32 Try = 0; Try < 16; ++Try)
			{
				const double Candidate = Lowest + (Highest - Lowest) * Rng.Unit();
				if (Other <= MaxBlock() || (DividesWell(Candidate - From) && DividesWell(To - Candidate - Width)))
				{
					Cut = Candidate;
					break;
				}
			}
			return Cut;
		}

		void Divide(const FKCGround& G)
		{
			const double W = G.X1 - G.X0, H = G.Y1 - G.Y0;
			const double Short = FMath::Min(W, H), Long = FMath::Max(W, H);
			const float Width = G.Cuts == 0 ? P.StreetWidth : P.SideStreetWidth;
			const double Cuttable = 2.0 * MinBlock() + Width;
			if ((Short <= MaxBlock() && Long <= P.MaxBlockLength) || Long < Cuttable)
			{
				FillBlock(G);
				return;
			}

			// Cut across the longer way, or both ways at once for a crossroads.
			const bool bBoth = Short > MaxBlock() && Short >= Cuttable && Rng.Range(0, 99) < P.CrossroadPercent;
			const bool bCutX = W >= H;
			const double X = bBoth || bCutX ? PickCut(G.X0, G.X1, Width, H) : 0.0;
			const double Y = bBoth || !bCutX ? PickCut(G.Y0, G.Y1, Width, W) : 0.0;

			FKCGround A = G;
			++A.Cuts;
			FKCGround B = A;
			if (bBoth || bCutX)
			{
				Out.Streets.Add(FBox2D(FVector2D(X, G.Y0), FVector2D(X + Width, G.Y1)));
				A.X1 = X;
				A.HighX = Width;
				B.X0 = X + Width;
				B.LowX = Width;
			}
			else
			{
				Out.Streets.Add(FBox2D(FVector2D(G.X0, Y), FVector2D(G.X1, Y + Width)));
				A.Y1 = Y;
				A.HighY = Width;
				B.Y0 = Y + Width;
				B.LowY = Width;
			}
			Out.TJunctions += bBoth ? 4 : 2; // each end of a street meets one that was there before it
			if (!bBoth)
			{
				Divide(A);
				Divide(B);
				return;
			}

			++Out.Crossroads;
			Out.Streets.Add(FBox2D(FVector2D(G.X0, Y), FVector2D(G.X1, Y + Width)));
			for (const FKCGround& Half : { A, B })
			{
				FKCGround Low = Half;
				Low.Y1 = Y;
				Low.HighY = Width;
				Divide(Low);
				FKCGround High = Half;
				High.Y0 = Y + Width;
				High.LowY = Width;
				Divide(High);
			}
		}

		/** Two rows along the block's longer way, facing out. */
		void FillBlock(const FKCGround& G)
		{
			const bool bAlongX = G.X1 - G.X0 >= G.Y1 - G.Y0;
			const double Length = bAlongX ? G.X1 - G.X0 : G.Y1 - G.Y0;
			const double Deep = bAlongX ? G.Y1 - G.Y0 : G.X1 - G.X0;
			const int32 MaxDepthSteps = StepsIn((Deep - P.LaneWidth.Low) * 0.5);
			if (MaxDepthSteps < 1)
			{
				return;
			}
			for (int32 Row = 0; Row < 2; ++Row)
			{
				TArray<double> Starts;
				TArray<int32> Steps;
				FillRow(Length, Starts, Steps);
				for (int32 i = 0; i < Starts.Num(); ++i)
				{
					FKCStreetPlot Plot;
					Plot.Frontage = PlotSize(Steps[i]);
					Plot.Depth = PlotSize(FMath::Clamp(StepsIn(P.Depth.At(Rng.Unit()) + P.PlotStep * 0.5), 1, MaxDepthSteps));
					Plot.Storeys = FMath::Max(static_cast<int32>(P.Storeys.At(Rng.Unit()) * P.HeightScale + 0.5f), 1);

					const double S = Starts[i], E = S + Plot.Frontage;
					if (bAlongX)
					{
						Plot.QuarterTurns = Row == 0 ? 0 : 2;
						Plot.Corner = Row == 0 ? FVector2D(G.X0 + S, G.Y0) : FVector2D(G.X0 + E, G.Y1);
					}
					else
					{
						Plot.QuarterTurns = Row == 0 ? 3 : 1;
						Plot.Corner = Row == 0 ? FVector2D(G.X0, G.Y0 + E) : FVector2D(G.X1, G.Y0 + S);
					}

					// The ends of the row stand on street corners.
					const bool bFirst = S < 1.0, bLast = E > Length - 1.0;
					const bool bSameWay = Plot.QuarterTurns < 2; // local X runs the way the row was filled
					Plot.bStreetAtLowX = bSameWay ? bFirst : bLast;
					Plot.bStreetAtHighX = bSameWay ? bLast : bFirst;
					Plot.NarrowestStreet = bAlongX ? (Row == 0 ? G.LowY : G.HighY) : (Row == 0 ? G.LowX : G.HighX);
					if (bFirst)
					{
						Plot.NarrowestStreet = FMath::Min(Plot.NarrowestStreet, bAlongX ? G.LowX : G.LowY);
					}
					if (bLast)
					{
						Plot.NarrowestStreet = FMath::Min(Plot.NarrowestStreet, bAlongX ? G.HighX : G.HighY);
					}
					Out.Plots.Add(Plot);
				}
			}
		}

		/** Buildings wall to wall from 0 to Length, broken by lanes, with one at each end. */
		void FillRow(double Length, TArray<double>& Starts, TArray<int32>& Steps)
		{
			const int32 MinSteps = FMath::Max(StepsIn(P.Frontage.Low + P.PlotStep * 0.5), 1);
			const double MinRow = 2.0 * PlotSize(MinSteps);
			double X = 0.0;
			while (Length - X >= PlotSize(MinSteps))
			{
				double RowEnd = X + FMath::Max(static_cast<double>(P.RowLength.At(Rng.Unit())), MinRow);
				const double Lane = P.LaneWidth.At(Rng.Unit());
				const bool bLastRow = RowEnd + Lane + MinRow > Length;
				if (bLastRow)
				{
					RowEnd = Length;
				}
				const int32 First = Starts.Num();
				while (true)
				{
					const int32 Room = StepsIn(RowEnd - X);
					if (Room < MinSteps)
					{
						break;
					}
					int32 Wanted = FMath::Clamp(StepsIn(P.Frontage.At(Rng.Unit()) + P.PlotStep * 0.5), MinSteps, Room);
					if (StepsIn(RowEnd - X - PlotSize(Wanted)) < MinSteps)
					{
						Wanted = Room; // too little left for another building: this one takes it
					}
					Starts.Add(X);
					Steps.Add(Wanted);
					X += PlotSize(Wanted);
				}
				if (bLastRow)
				{
					// What is left is under one step. Open it as a slot between two buildings so the last one reaches the corner.
					const double Slot = RowEnd - X;
					const int32 Num = Starts.Num() - First;
					for (int32 i = First + (Num > 1 ? Rng.Range(1, Num - 1) : 0); i < Starts.Num(); ++i)
					{
						Starts[i] += Slot;
					}
					return;
				}
				X = RowEnd + Lane;
			}
		}
	};
}

float FKCSpread::At(double Unit) const
{
	// Straight lines through the 10%, 50% and 90% points, held flat outside them.
	if (Unit <= 0.1)
	{
		return Low;
	}
	if (Unit >= 0.9)
	{
		return High;
	}
	return static_cast<float>(Unit < 0.5 ? Low + (Typical - Low) * (Unit - 0.1) / 0.4 : Typical + (High - Typical) * (Unit - 0.5) / 0.4);
}

FBox2D FKCStreetPlot::Bounds() const
{
	const double F = Frontage, D = Depth;
	switch (QuarterTurns)
	{
	case 0: return FBox2D(FVector2D(Corner.X, Corner.Y), FVector2D(Corner.X + F, Corner.Y + D));
	case 1: return FBox2D(FVector2D(Corner.X - D, Corner.Y), FVector2D(Corner.X, Corner.Y + F));
	case 2: return FBox2D(FVector2D(Corner.X - F, Corner.Y - D), FVector2D(Corner.X, Corner.Y));
	default: return FBox2D(FVector2D(Corner.X, Corner.Y - F), FVector2D(Corner.X + D, Corner.Y));
	}
}

FKCNeighbourhood FKCStreetGenerator::Generate(const FKCStreetProfile& Profile, FVector2D Size, int32 Seed)
{
	FKCStreetBuilder Builder(Profile, Seed);
	const float Width = Profile.StreetWidth;
	FKCGround Inside;
	Inside.X0 = Inside.Y0 = Width;
	Inside.X1 = Size.X - Width;
	Inside.Y1 = Size.Y - Width;
	Inside.LowX = Inside.HighX = Inside.LowY = Inside.HighY = Width;
	if (Profile.PlotStep < 1.f || Inside.X1 - Inside.X0 < Builder.MinBlock() || Inside.Y1 - Inside.Y0 < Builder.MinBlock())
	{
		return Builder.Out; // no room for one block
	}

	Builder.Out.Streets.Add(FBox2D(FVector2D(0.0, 0.0), FVector2D(Size.X, Width)));
	Builder.Out.Streets.Add(FBox2D(FVector2D(0.0, Inside.Y1), FVector2D(Size.X, Size.Y)));
	Builder.Out.Streets.Add(FBox2D(FVector2D(0.0, 0.0), FVector2D(Width, Size.Y)));
	Builder.Out.Streets.Add(FBox2D(FVector2D(Inside.X1, 0.0), FVector2D(Size.X, Size.Y)));
	Builder.Divide(Inside);
	return Builder.Out;
}
