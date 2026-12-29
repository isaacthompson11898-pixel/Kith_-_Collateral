#include "Misc/AutomationTest.h"
#include "KC/KCCityBlockout.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBlockoutLotsTest, "KithCollateral.Blockout.Lots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBlockoutLotsTest::RunTest(const FString& Parameters)
{
	const FVector2D Extent(20000.f, 30000.f); // 400 x 600 m deck
	FKCBlockoutLayout Layout;
	const TArray<FBox2D> Lots = AKCCityBlockout::ComputeLots(Extent, Layout, 42);
	TestTrue(TEXT("a deck gets plenty of lots"), Lots.Num() > 40);

	const FBox2D Area(-Extent, Extent);
	bool bInside = true, bApart = true;
	for (int32 i = 0; i < Lots.Num(); ++i)
	{
		bInside &= Area.IsInside(Lots[i]);
		for (int32 j = i + 1; j < Lots.Num(); ++j)
		{
			// Lots never overlap: pavements keep at least 2 x Pavement between neighbours.
			bApart &= !Lots[i].ExpandBy(Layout.Pavement - 1.f).Intersect(Lots[j].ExpandBy(Layout.Pavement - 1.f));
		}
	}
	TestTrue(TEXT("all lots inside the area"), bInside);
	TestTrue(TEXT("lots keep their pavements apart"), bApart);

	TestEqual(TEXT("same seed, same city"), AKCCityBlockout::ComputeLots(Extent, Layout, 42).Num(), Lots.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCBlockoutDetailTest, "KithCollateral.Blockout.DetailBuildings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCBlockoutDetailTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);

	// Ground: a 400 m slab whose top sits at Z = 0.
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	AStaticMeshActor* Ground = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator);
	Ground->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Ground->SetActorScale3D(FVector(400.f, 400.f, 1.f));

	// Every lot gets the detail mesh (the engine cylinder: centre pivot, 100 cm tall).
	AKCCityBlockout* City = World->SpawnActor<AKCCityBlockout>(FVector(0.f, 0.f, 0.f), FRotator(0.f, 30.f, 0.f));
	City->AreaExtent = FVector2D(15000.f, 15000.f);
	City->BuildingMesh = Cube;
	City->DetailBuildings = { LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")) };
	City->DetailBuildingChance = 1.f;
	City->Regenerate();
	TestTrue(TEXT("lots were built"), City->GetBuildingCount() > 5);

	bool bOnGround = true, bInArea = true, bProportions = true;
	const FBox Area(City->GetActorTransform().TransformPosition(FVector(-15000.f, -15000.f, 0.f)) - FVector(25000.f, 25000.f, 0.f),
		City->GetActorTransform().TransformPosition(FVector(15000.f, 15000.f, 0.f)) + FVector(25000.f, 25000.f, 1e6f));
	for (UActorComponent* Comp : City->GetComponents())
	{
		const UHierarchicalInstancedStaticMeshComponent* Band = Cast<UHierarchicalInstancedStaticMeshComponent>(Comp);
		if (!Band || Band->GetStaticMesh() == Cube)
		{
			continue;
		}
		for (int32 i = 0; i < Band->GetInstanceCount(); ++i)
		{
			FTransform Xf;
			Band->GetInstanceTransform(i, Xf, /*bWorldSpace=*/true);
			const FBox Box = Band->GetStaticMesh()->GetBoundingBox().TransformBy(Xf);
			bOnGround &= FMath::IsNearlyEqual(Box.Min.Z, 0.f, 5.f);
			bProportions &= FMath::IsNearlyEqual(Xf.GetScale3D().X, Xf.GetScale3D().Y, 0.01f);
			bInArea &= Area.IsInside(Box.GetCenter());
		}
	}
	TestTrue(TEXT("detail buildings stand on the ground"), bOnGround);
	TestTrue(TEXT("detail buildings sit inside the area"), bInArea);
	TestTrue(TEXT("detail buildings keep their footprint proportions"), bProportions);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
