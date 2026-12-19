#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

/**
 * Writes gameplay state into named variables on a character's anim Blueprint (e.g. "AimWeight", "IsCrouching").
 * Missing variables are ignored, so a character whose anim BP lacks them still works.
 */
namespace KCAnimVars
{
	inline UAnimInstance* GetAnimInstance(const AActor* Owner)
	{
		const ACharacter* Character = Cast<ACharacter>(Owner);
		return Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
	}

	inline void SetFloat(const AActor* Owner, FName Name, float Value)
	{
		if (UAnimInstance* Anim = GetAnimInstance(Owner))
		{
			FProperty* Prop = Anim->GetClass()->FindPropertyByName(Name);
			// Blueprint "Float" variables are doubles in UE5; accept either.
			if (FDoubleProperty* AsDouble = CastField<FDoubleProperty>(Prop))
			{
				AsDouble->SetPropertyValue_InContainer(Anim, Value);
			}
			else if (FFloatProperty* AsFloat = CastField<FFloatProperty>(Prop))
			{
				AsFloat->SetPropertyValue_InContainer(Anim, Value);
			}
		}
	}

	inline void SetBool(const AActor* Owner, FName Name, bool Value)
	{
		if (UAnimInstance* Anim = GetAnimInstance(Owner))
		{
			if (FBoolProperty* Prop = CastField<FBoolProperty>(Anim->GetClass()->FindPropertyByName(Name)))
			{
				Prop->SetPropertyValue_InContainer(Anim, Value);
			}
		}
	}
}
