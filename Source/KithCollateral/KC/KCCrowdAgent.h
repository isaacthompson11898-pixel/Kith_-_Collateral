#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KC/KCWorldSimSubsystem.h"
#include "KCCrowdAgent.generated.h"

class AKCWardVolume;
class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * One person in a ward's crowd: a greybox figure that walks the ward's streets and stops now and then.
 * Who they are comes from Morpheus by ward and slot. A meaningful interaction can promote them into a resident,
 * and from then on they show their name, job, ward and the line they remember of Ren (STREAMING.md 4.5).
 * shortcut: a cylinder and a floating label stand in for a character and the visor.
 */
UCLASS()
class KITHCOLLATERAL_API AKCCrowdAgent : public AActor
{
	GENERATED_BODY()

public:
	AKCCrowdAgent();

	/** Called by the volume right after spawning. */
	void Setup(AKCWardVolume* InVolume, int32 InWardId, int32 InSlot, const FKCCrowdReadout& InReadout);

	/** New readout after an interaction. bScanned shows the label (the visor has looked at them). */
	void ApplyReadout(const FKCCrowdReadout& InReadout, bool bInScanned);

	UFUNCTION(BlueprintPure, Category = "Crowd")
	int32 GetWardId() const { return WardId; }

	UFUNCTION(BlueprintPure, Category = "Crowd")
	int32 GetSlot() const { return Slot; }

	UFUNCTION(BlueprintPure, Category = "Crowd")
	FKCCrowdReadout GetReadout() const { return Readout; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd", meta = (Units = "cm/s"))
	float WalkSpeed = 130.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd", meta = (Units = "s"))
	float MinPause = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd", meta = (Units = "s"))
	float MaxPause = 8.f;

protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TObjectPtr<UTextRenderComponent> Label;

private:
	void Pause();
	void RefreshLook();

	UPROPERTY(Transient)
	TObjectPtr<AKCWardVolume> Volume;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Coat;

	FKCCrowdReadout Readout;
	int32 WardId = -1;
	int32 Slot = 0;
	bool bScanned = false;
	bool bWalking = false;
	float PauseLeft = 0.f;
	FVector Target = FVector::ZeroVector;
	FRandomStream Stream;
};
