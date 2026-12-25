#include "KC/KCBuildingShell.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* GBuildingSaveSlot = TEXT("KCBuildings");
	const float GCubeSize = 100.f; // side of /Engine/BasicShapes/Cube

	UKCBuildingSave* LoadBuildingSave()
	{
		UKCBuildingSave* Save = Cast<UKCBuildingSave>(UGameplayStatics::LoadGameFromSlot(GBuildingSaveSlot, 0));
		return Save ? Save : Cast<UKCBuildingSave>(UGameplayStatics::CreateSaveGameObject(UKCBuildingSave::StaticClass()));
	}
}

AKCBuildingShell::AKCBuildingShell()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Blocks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Blocks"));
	Blocks->SetupAttachment(RootComponent);
	Blocks->SetMobility(EComponentMobility::Movable); // instances are added at runtime
	Blocks->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Blocks->SetStaticMesh(Cube.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Plain.Succeeded())
	{
		SignMaterial = Plain.Object;
	}

	// A 24 m x 16 m, four-storey block with the street door in the middle of the front wall.
	Footprint.Points = { FVector2D(0.0, 0.0), FVector2D(2400.0, 0.0), FVector2D(2400.0, 1600.0), FVector2D(0.0, 1600.0) };
	Footprint.Height = 1400.f;
	Footprint.EntrancePoint = FVector2D(1200.0, 0.0);
}

void AKCBuildingShell::BeginPlay()
{
	Super::BeginPlay();
	if (bBuildOnBeginPlay)
	{
		BuildInterior();
	}
}

FName AKCBuildingShell::GetBuildingKey() const
{
	return BuildingId.IsNone() ? GetFName() : BuildingId;
}

void AKCBuildingShell::ClearInterior()
{
	Blocks->ClearInstances();
	PendingBlocks.Reset();
	for (UInstancedStaticMeshComponent* Boxes : SignBoxes)
	{
		if (Boxes)
		{
			Boxes->DestroyComponent();
		}
	}
	SignBoxes.Reset();
	for (UTextRenderComponent* Text : SignTexts)
	{
		if (Text)
		{
			Text->DestroyComponent();
		}
	}
	SignTexts.Reset();
	Facade = FKCFacade();
	Layout = FKCBuildingLayout();
	bLayoutCameFromSave = false;
}

void AKCBuildingShell::ForgetSavedLayout()
{
	UKCBuildingSave* Save = LoadBuildingSave();
	if (Save && Save->Layouts.Remove(GetBuildingKey()) > 0)
	{
		UGameplayStatics::SaveGameToSlot(Save, GBuildingSaveSlot, 0);
	}
}

void AKCBuildingShell::BuildInterior()
{
	ClearInterior();

	const FName Key = GetBuildingKey();
	const int32 FootprintHash = FKCBuildingGenerator::HashFootprint(Footprint);
	FString Error;

	// A saved layout wins, as long as the building's exterior is still the one it was made for.
	UKCBuildingSave* Save = bUseSavedLayout ? LoadBuildingSave() : nullptr;
	if (Save)
	{
		const FKCBuildingLayout* Saved = Save->Layouts.Find(Key);
		if (Saved && Saved->FootprintHash == FootprintHash && FKCBuildingGenerator::Validate(*Saved, Error))
		{
			Layout = *Saved;
			bLayoutCameFromSave = true;
		}
	}

	if (!bLayoutCameFromSave)
	{
		Layout = FKCBuildingGenerator::Generate(Footprint, Params);
		if (Layout.Tier == EKCLayoutTier::None)
		{
			UE_LOG(LogTemp, Warning, TEXT("Building %s: footprint is too small for an interior"), *Key.ToString());
			return;
		}
		if (!FKCBuildingGenerator::Validate(Layout, Error))
		{
			UE_LOG(LogTemp, Error, TEXT("Building %s: generated layout failed its checks (%s); nothing built"), *Key.ToString(), *Error);
			Layout = FKCBuildingLayout();
			return;
		}
		if (Save)
		{
			Save->Layouts.Add(Key, Layout);
			if (!UGameplayStatics::SaveGameToSlot(Save, GBuildingSaveSlot, 0))
			{
				UE_LOG(LogTemp, Warning, TEXT("Building %s: could not save the layout; it will be generated again next time"), *Key.ToString());
			}
		}
	}

	Facade = FKCFacadeGenerator::Generate(Layout, FacadeParams);
	BuildGeometry();
	BuildSigns();
	UE_LOG(LogTemp, Log, TEXT("Building %s: %d floors, %d x %d cells, %s, %d blocks"), *Key.ToString(), Layout.Floors.Num(),
		Layout.GridSize.X, Layout.GridSize.Y, bLayoutCameFromSave ? TEXT("loaded from save") : TEXT("generated"), Blocks->GetInstanceCount());
}

FVector2D AKCBuildingShell::CellCenter(FIntPoint Cell) const
{
	return Layout.GridOrigin + FVector2D((Cell.X + 0.5) * Layout.CellSize, (Cell.Y + 0.5) * Layout.CellSize);
}

void AKCBuildingShell::AddBox(const FVector& Center, const FVector& Size, const FQuat& Rotation)
{
	PendingBlocks.Add(FTransform(Rotation, Center, Size / GCubeSize));
}

void AKCBuildingShell::AddWallSpan(FIntPoint Cell, FIntPoint Dir, float From, float To, float ZBottom, float ZTop)
{
	if (To - From <= 1.f || ZTop - ZBottom <= 1.f)
	{
		return;
	}
	const FVector2D Along(-Dir.Y, Dir.X);
	const FVector2D Mid = CellCenter(Cell) + FVector2D(Dir.X, Dir.Y) * (Layout.CellSize * 0.5) + Along * ((From + To) * 0.5);
	const float Length = To - From;
	const FVector Size(FMath::Abs(Along.X) * Length + FMath::Abs(Dir.X) * WallThickness, FMath::Abs(Along.Y) * Length + FMath::Abs(Dir.Y) * WallThickness, ZTop - ZBottom);
	AddBox(FVector(Mid.X, Mid.Y, (ZBottom + ZTop) * 0.5), Size);
}

void AKCBuildingShell::AddRamp(const FVector& Bottom, const FVector& Top, float Width)
{
	const FVector Run = Top - Bottom;
	const FVector Forward = Run.GetSafeNormal();
	const FVector Up = (FVector::UpVector - Forward * (Forward | FVector::UpVector)).GetSafeNormal();
	const FVector Center = (Bottom + Top) * 0.5 - Up * (FloorThickness * 0.5);
	AddBox(Center, FVector(Run.Size(), Width, FloorThickness), FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat());
}

void AKCBuildingShell::BuildGeometry()
{
	PendingBlocks.Reset();
	const int32 NumFloors = Layout.Floors.Num();
	if (NumFloors == 0)
	{
		return;
	}

	const float Cell = Layout.CellSize;
	const float Storey = Layout.StoreyHeight;
	const float Half = Cell * 0.5f;
	const float HalfDoor = FMath::Min(DoorWidth, Cell - 2.f * WallThickness) * 0.5f;
	const float Overlap = WallThickness * 0.5f; // walls run slightly past cell corners so corners close up
	const FIntPoint Dirs[4] = { FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1) };
	const bool bCore = Layout.HasCore();

	auto AddSlab = [this, Cell](FIntPoint C, float ZTop)
	{
		const FVector2D Center = CellCenter(C);
		AddBox(FVector(Center.X, Center.Y, ZTop - FloorThickness * 0.5f), FVector(Cell, Cell, FloorThickness));
	};

	for (int32 Floor = 0; Floor < NumFloors; ++Floor)
	{
		const float Z0 = Floor * Storey;
		const float WallTop = Z0 + Storey - FloorThickness; // underside of the slab above
		const float LintelBottom = FMath::Min(Z0 + DoorHeight, WallTop);

		for (int32 Y = 0; Y < Layout.GridSize.Y; ++Y)
		{
			for (int32 X = 0; X < Layout.GridSize.X; ++X)
			{
				const FIntPoint C(X, Y);
				const EKCCellType Type = Layout.CellAt(Floor, C);
				if (Type == EKCCellType::Outside)
				{
					continue;
				}

				// Floor. The stairwell has no slabs above ground; the stairs supply its landings.
				if (Type != EKCCellType::Stairs || Floor == 0)
				{
					AddSlab(C, Z0);
				}
				if (Floor == NumFloors - 1)
				{
					AddSlab(C, Z0 + Storey); // roof
				}

				for (const FIntPoint& D : Dirs)
				{
					const FIntPoint N = C + D;
					const bool bNeighbourInside = Layout.CellAt(Floor, N) != EKCCellType::Outside;
					if (bNeighbourInside && (D.X < 0 || D.Y < 0))
					{
						continue; // shared walls are built once, from the lower cell
					}
					const bool bDoor = Layout.HasDoorBetween(Floor, C, N);
					if (!bDoor && bNeighbourInside && Layout.IsOpenBetween(Floor, C, N))
					{
						continue; // same room, corridor or stairwell: no wall
					}

					const bool bStairDoor = bCore && bDoor
						&& ((C == Layout.StairCellA && N == Layout.StairCellA + Layout.LobbyDir) || (N == Layout.StairCellA && C == Layout.StairCellA + Layout.LobbyDir));
					const FKCShop* Shop = (Floor == 0 && !bDoor && !bNeighbourInside && D == Layout.Entrance.Dir) ? Facade.FindShop(Layout, C) : nullptr;
					if (Shop && Shop->Front != EKCShopFront::Shut)
					{
						// Shop opening: nothing below the sign board, or a counter to lean on.
						AddWallSpan(C, D, -Half - Overlap, Half + Overlap, FMath::Min(Z0 + FacadeParams.ShopHeight, WallTop), WallTop);
						if (Shop->Front == EKCShopFront::Counter)
						{
							AddWallSpan(C, D, -Half - Overlap, Half + Overlap, Z0, Z0 + FacadeParams.CounterHeight);
						}
					}
					else if (bStairDoor)
					{
						// The stair landing is at the elevator end of this cell: leave that open, wall the rest.
						const float Landing = FMath::Min(StairLanding, Cell);
						const FIntPoint ToElevator = Layout.ElevatorCell - Layout.StairCellA;
						const float Side = (-D.Y * ToElevator.X + D.X * ToElevator.Y) > 0 ? 1.f : -1.f; // which way along the edge the elevator is
						AddWallSpan(C, D, Side > 0.f ? -Half - Overlap : Landing - Half, Side > 0.f ? Half - Landing : Half + Overlap, Z0, WallTop);
					}
					else if (bDoor)
					{
						AddWallSpan(C, D, -Half - Overlap, -HalfDoor, Z0, WallTop);
						AddWallSpan(C, D, HalfDoor, Half + Overlap, Z0, WallTop);
						AddWallSpan(C, D, -HalfDoor, HalfDoor, LintelBottom, WallTop);
					}
					else
					{
						AddWallSpan(C, D, -Half - Overlap, Half + Overlap, Z0, WallTop);
					}
				}
			}
		}

		if (bCore)
		{
			BuildStairs(Floor, NumFloors);
		}
	}

	Blocks->AddInstances(PendingBlocks, false);
	PendingBlocks.Reset();
}

void AKCBuildingShell::BuildSigns()
{
	if (Facade.Signs.Num() == 0)
	{
		return;
	}

	const FVector2D Out(Layout.Entrance.Dir.X, Layout.Entrance.Dir.Y);
	const FIntPoint Step = FKCFacadeGenerator::Along(Layout);
	const FVector2D Along(Step.X, Step.Y);
	const FRotator FaceOut = FVector(Out.X, Out.Y, 0.0).Rotation();
	const FRotator FaceAlong = FVector(Along.X, Along.Y, 0.0).Rotation();
	const float LetterAspect = 0.7f; // rough width of a letter compared with its height, for fitting

	SignBoxes.SetNum(FacadeParams.Trades.Num());
	for (const FKCSign& Sign : Facade.Signs)
	{
		if (!FacadeParams.Trades.IsValidIndex(Sign.Trade))
		{
			continue;
		}
		const FKCTrade& Trade = FacadeParams.Trades[Sign.Trade];

		TObjectPtr<UInstancedStaticMeshComponent>& Boxes = SignBoxes[Sign.Trade];
		if (!Boxes)
		{
			Boxes = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
			Boxes->SetMobility(EComponentMobility::Movable);
			Boxes->SetupAttachment(RootComponent);
			Boxes->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Boxes->SetStaticMesh(Blocks->GetStaticMesh());
			if (SignMaterial)
			{
				UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(SignMaterial, this);
				Paint->SetVectorParameterValue(TEXT("Color"), Trade.Color);
				Boxes->SetMaterial(0, Paint);
			}
			Boxes->RegisterComponent();
		}

		// The back edge sits on the outer face of the wall.
		const FVector2D Wall = Sign.WallPoint + Out * (WallThickness * 0.5);
		const FVector2D Center = Wall + Out * (Sign.Reach * 0.5);
		const float Tall = Sign.Top - Sign.Bottom;
		const FVector Middle(Center.X, Center.Y, (Sign.Bottom + Sign.Top) * 0.5);
		const FVector Size(FMath::Abs(Along.X) * Sign.Width + FMath::Abs(Out.X) * Sign.Reach, FMath::Abs(Along.Y) * Sign.Width + FMath::Abs(Out.Y) * Sign.Reach, Tall);
		Boxes->AddInstance(FTransform(FQuat::Identity, Middle, Size / GCubeSize));

		const int32 Letters = FMath::Max(Trade.SignText.Len(), 1);
		if (!Sign.bHanging)
		{
			const FVector Face = Middle + FVector(Out.X, Out.Y, 0.0) * (Sign.Reach * 0.5 + 1.0);
			AddSignText(Face, FaceOut, Trade.SignText, FMath::Min(Tall * 0.7f, Sign.Width * 0.9f / (Letters * LetterAspect)));
			continue;
		}

		// Hanging signs are read from both ends of the street. Tall ones stack their letters.
		FString Text = Trade.SignText;
		float LetterHeight = FMath::Min(Tall * 0.7f, Sign.Reach * 0.9f / (Letters * LetterAspect));
		if (Tall > Sign.Reach)
		{
			Text.Reset();
			for (int32 i = 0; i < Trade.SignText.Len(); ++i)
			{
				if (i > 0)
				{
					Text.AppendChar(TEXT('\n'));
				}
				Text.AppendChar(Trade.SignText[i]);
			}
			LetterHeight = FMath::Min(Tall * 0.85f / Letters, Sign.Reach * 0.8f);
		}
		const FVector Side = FVector(Along.X, Along.Y, 0.0) * (Sign.Width * 0.5 + 1.0);
		AddSignText(Middle + Side, FaceAlong, Text, LetterHeight);
		AddSignText(Middle - Side, FaceAlong + FRotator(0.0, 180.0, 0.0), Text, LetterHeight);
	}
}

void AKCBuildingShell::AddSignText(const FVector& Location, const FRotator& Facing, const FString& Text, float LetterHeight)
{
	UTextRenderComponent* Render = NewObject<UTextRenderComponent>(this, NAME_None, RF_Transient);
	Render->SetMobility(EComponentMobility::Movable);
	Render->SetupAttachment(RootComponent);
	Render->SetRelativeLocationAndRotation(Location, Facing);
	Render->SetHorizontalAlignment(EHTA_Center);
	Render->SetVerticalAlignment(EVRTA_TextCenter);
	Render->SetWorldSize(LetterHeight);
	Render->SetTextRenderColor(FColor::White);
	Render->SetText(FText::FromString(Text));
	Render->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Render->RegisterComponent();
	SignTexts.Add(Render);
}

void AKCBuildingShell::BuildStairs(int32 Floor, int32 NumFloors)
{
	// Dog-leg stair along the stairwell. Along the well (U): floor landing, two flights side by side, half landing.
	// Across it (V): flight 2 runs beside the lobby wall, flight 1 along the far wall.
	const float Cell = Layout.CellSize;
	const float Storey = Layout.StoreyHeight;
	const float Z0 = Floor * Storey;

	const FIntPoint UCell = Layout.StairCellB - Layout.StairCellA;
	const float Length = (FMath::Abs(UCell.X) + FMath::Abs(UCell.Y) + 1) * Cell;
	const float Landing = FMath::Min(StairLanding, Cell);
	const FIntPoint UStep = Layout.StairCellA - Layout.ElevatorCell;
	const FVector2D U(UStep.X, UStep.Y);
	const FVector2D V(-Layout.LobbyDir.X, -Layout.LobbyDir.Y);
	const FVector2D Origin = CellCenter(Layout.StairCellA) - U * (Cell * 0.5) - V * (Cell * 0.5);
	auto At = [&](float Along, float Across, float Z)
	{
		const FVector2D P = Origin + U * Along + V * Across;
		return FVector(P.X, P.Y, Z);
	};
	auto AddLanding = [&](float AlongFrom, float AlongTo, float ZTop)
	{
		const float Depth = AlongTo - AlongFrom;
		const FVector Size(FMath::Abs(U.X) * Depth + FMath::Abs(V.X) * Cell, FMath::Abs(U.Y) * Depth + FMath::Abs(V.Y) * Cell, FloorThickness);
		AddBox(At((AlongFrom + AlongTo) * 0.5f, Cell * 0.5f, ZTop - FloorThickness * 0.5f), Size);
	};

	if (Floor > 0)
	{
		AddLanding(0.f, Landing, Z0); // where you step off onto this floor
	}
	if (Floor < NumFloors - 1)
	{
		const float HalfUp = Z0 + Storey * 0.5f;
		AddRamp(At(Landing, Cell * 0.75f, Z0), At(Length - Landing, Cell * 0.75f, HalfUp), Cell * 0.5f);
		AddLanding(Length - Landing, Length, HalfUp);
		AddRamp(At(Length - Landing, Cell * 0.25f, HalfUp), At(Landing, Cell * 0.25f, Z0 + Storey), Cell * 0.5f);
	}
}
