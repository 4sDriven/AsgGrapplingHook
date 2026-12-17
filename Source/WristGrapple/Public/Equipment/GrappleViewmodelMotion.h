#pragma once

#include "CoreMinimal.h"

/** Camera-space locomotion offset for the wrist viewmodel (cm + degrees). */
struct FGrappleViewmodelOffset
{
	float Forward = 0.f;
	float Right = 0.f;
	float Up = 0.f;
	float Pitch = 0.f;
	float Yaw = 0.f;
	float Roll = 0.f;

	bool IsNearlyZero(float Tolerance = 0.005f) const
	{
		return FMath::Abs(Forward) <= Tolerance && FMath::Abs(Right) <= Tolerance && FMath::Abs(Up) <= Tolerance
			&& FMath::Abs(Pitch) <= Tolerance && FMath::Abs(Yaw) <= Tolerance && FMath::Abs(Roll) <= Tolerance;
	}

	FGrappleViewmodelOffset& operator+=(const FGrappleViewmodelOffset& Other)
	{
		Forward += Other.Forward; Right += Other.Right; Up += Other.Up;
		Pitch += Other.Pitch; Yaw += Other.Yaw; Roll += Other.Roll;
		return *this;
	}

	friend FGrappleViewmodelOffset operator*(const FGrappleViewmodelOffset& Offset, float Scale)
	{
		FGrappleViewmodelOffset Out;
		Out.Forward = Offset.Forward * Scale; Out.Right = Offset.Right * Scale; Out.Up = Offset.Up * Scale;
		Out.Pitch = Offset.Pitch * Scale; Out.Yaw = Offset.Yaw * Scale; Out.Roll = Offset.Roll * Scale;
		return Out;
	}
};

/**
 * Keyframe curves derived from the game's first-person ShockShank (electric baton) / Rebargun locomotion
 * motion, expressed as camera-space offsets relative to the tool's idle pose.
 */
namespace GrappleViewmodelMotion
{
	constexpr float JumpStartDuration = 17.f / 30.f;
	constexpr float AirLoopDuration = 59.f / 30.f;
	/** Equip gesture (reference: RebargunEquip_01, 16 frames @ 30 fps). */
	constexpr float EquipDuration = 16.f / 30.f;

	/** Zero-mean running/sprinting bob curve; Phase wraps every 1.0. */
	FGrappleViewmodelOffset SampleRun(float Phase, bool bSprint);

	/** Jump takeoff curve (0 .. JumpStartDuration), ends at the airborne hold pose. */
	FGrappleViewmodelOffset SampleJumpStart(float Age);

	/** Airborne / natural falling hold loop (Phase wraps every 1.0). */
	FGrappleViewmodelOffset SampleAirLoop(float Phase);

	/** Equip raise gesture (0 .. EquipDuration); zero at the end (idle base pose). */
	FGrappleViewmodelOffset SampleEquip(float Age);
}
