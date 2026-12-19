#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "KC/KCShipPawn.h"
#include "KC/KCTrafficDirector.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKCVehicleShellTest, "KithCollateral.Traffic.MakePilotable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKCVehicleShellTest::RunTest(const FString& Parameters)
{
	// Throwaway game world.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	// A car-sized vehicle: 4 x 7 x 2 m box.
	AStaticMeshActor* Car = World->SpawnActor<AStaticMeshActor>(FVector(1000.f, 0.f, 500.f), FRotator::ZeroRotator);
	Car->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Car->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Car->SetActorScale3D(FVector(4.f, 7.f, 2.f));

	AKCTrafficDirector* Director = World->SpawnActor<AKCTrafficDirector>();
	AKCShipPawn* Shell = Director->MakePilotable(Car);
	TestNotNull(TEXT("shell spawned"), Shell);
	if (Shell)
	{
		TestTrue(TEXT("vehicle rides on the shell"), Car->GetAttachParentActor() == Shell);
		TestTrue(TEXT("boardable without a seat"), Shell->bBoardAnywhere && Shell->CanBeBoarded());
		TestTrue(TEXT("reach: 2 m from the side counts"), Shell->IsNearHull(FVector(1000.f + 200.f + 200.f, 0.f, 500.f), 300.f));
		TestFalse(TEXT("reach: 10 m away does not"), Shell->IsNearHull(FVector(1000.f + 200.f + 1000.f, 0.f, 500.f), 300.f));
		TestNull(TEXT("a taken vehicle can't be taken twice"), Director->MakePilotable(Car));
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
