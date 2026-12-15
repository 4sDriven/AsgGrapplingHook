#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GrappleRecoilCameraModifier.generated.h"

/**
 * Lightweight procedural camera recoil for the wrist grapple: sums a few decaying rotation impulses
 * (pitch/yaw/roll in degrees) on top of the normal view rotation, without changing control rotation/aim.
 */
UCLASS()
class ASGGRAPPLINGHOOK_API UGrappleRecoilCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	UGrappleRecoilCameraModifier();

	void AddRecoilImpulse(float PitchDeg, float YawDeg, float RollDeg, float AttackTime, float DecayTime);

protected:
	virtual void ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation, float FOV, FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV) override;

private:
	struct FRecoilImpulse
	{
		float Age = 0.f;
		float PitchDeg = 0.f;
		float YawDeg = 0.f;
		float RollDeg = 0.f;
		float AttackTime = 0.03f;
		float DecayTime = 0.08f;
	};

	TArray<FRecoilImpulse> Impulses;
};
