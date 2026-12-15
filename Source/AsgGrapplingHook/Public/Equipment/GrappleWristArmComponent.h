#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "GrappleWristArmComponent.generated.h"

/**
 * Camera-attached 1P arm viewmodel copy. Plays the constant ASG_WristPose animation and, after each
 * animation evaluation, blends the finger bones toward the firing grip pose by GripAlpha (0 = open, 1 = grip).
 * The finger edits are applied to the editable component-space transforms inside FinalizeBoneTransform so
 * the renderer and socket attachments use the blended pose without needing extra anim assets.
 */
UCLASS()
class ASGGRAPPLINGHOOK_API UGrappleWristArmComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	void SetGripAlpha(float InAlpha) { GripAlpha = FMath::Clamp(InAlpha, 0.f, 1.f); }
	float GetGripAlpha() const { return GripAlpha; }

	virtual void FinalizeBoneTransform() override;

private:
	struct FFingerGripIndices
	{
		int32 BoneIndex = INDEX_NONE;
		int32 ParentIndex = INDEX_NONE;
		FQuat OpenRotation = FQuat::Identity;
		FQuat GripRotation = FQuat::Identity;
	};

	void EnsureFingerGripTable();

	TArray<FFingerGripIndices> FingerGrips;
	bool bFingerGripTableBuilt = false;
	float GripAlpha = 0.f;
};
