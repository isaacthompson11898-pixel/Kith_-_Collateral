#include "KC/KCStreetLayout.h"
#include "KC/KCBuildingLayout.h"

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

TArray<FKCStreetPlot> FKCStreetGenerator::Generate(const FKCStreetProfile& Profile, float Length, int32 Seed)
{
	const float MinPlot = 100.f; // guards against a zero spread looping forever
	TArray<FKCStreetPlot> Plots;
	FKCRng Rng(static_cast<uint64>(static_cast<uint32>(Seed)) + 0x5EED5EEDull);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		float X = 0.f;
		while (X < Length)
		{
			const float RowEnd = FMath::Min(X + FMath::Max(Profile.RowLength.At(Rng.Unit()), MinPlot), Length);
			while (X < RowEnd)
			{
				FKCStreetPlot Plot;
				Plot.Start = X;
				Plot.Frontage = FMath::Max(Profile.Frontage.At(Rng.Unit()), MinPlot);
				Plot.Depth = FMath::Max(Profile.Depth.At(Rng.Unit()), MinPlot);
				Plot.Storeys = FMath::Max(static_cast<int32>(Profile.Storeys.At(Rng.Unit()) * Profile.HeightScale + 0.5f), 1);
				Plot.bRightSide = Side == 0;
				if (X + Plot.Frontage > Length)
				{
					X = Length; // the last building would stick out past the end: stop here
					break;
				}
				Plots.Add(Plot);
				X += Plot.Frontage;
			}
			X += FMath::Max(Profile.LaneWidth.At(Rng.Unit()), 1.f);
		}
	}
	return Plots;
}
