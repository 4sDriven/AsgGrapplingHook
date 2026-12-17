#include "Equipment/GrappleRecoilCameraModifier.h"

UGrappleRecoilCameraModifier::UGrappleRecoilCameraModifier()
{
	Priority = 120;
}

void UGrappleRecoilCameraModifier::AddRecoilImpulse(float PitchDeg, float YawDeg, float RollDeg, float AttackTime, float DecayTime)
{
	FRecoilImpulse Impulse;
	Impulse.PitchDeg = PitchDeg;
	Impulse.YawDeg = YawDeg;
	Impulse.RollDeg = RollDeg;
	Impulse.AttackTime = FMath::Max(AttackTime, 0.001f);
	Impulse.DecayTime = FMath::Max(DecayTime, 0.001f);
	Impulses.Add(Impulse);
}

void UGrappleRecoilCameraModifier::ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation, float FOV, FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV)
{
	float PitchOffset = 0.f;
	float YawOffset = 0.f;
	float RollOffset = 0.f;
	for (int32 Index = Impulses.Num() - 1; Index >= 0; --Index)
	{
		FRecoilImpulse& Impulse = Impulses[Index];
		Impulse.Age += DeltaTime;
		if (Impulse.Age >= Impulse.AttackTime + Impulse.DecayTime * 5.5f)
		{
			Impulses.RemoveAtSwap(Index);
			continue;
		}
		float Envelope;
		if (Impulse.Age < Impulse.AttackTime)
		{
			const float U = FMath::Clamp(Impulse.Age / Impulse.AttackTime, 0.f, 1.f);
			Envelope = U * U * (3.f - 2.f * U);
		}
		else
		{
			Envelope = FMath::Exp(-(Impulse.Age - Impulse.AttackTime) / Impulse.DecayTime);
		}
		PitchOffset += Impulse.PitchDeg * Envelope;
		YawOffset += Impulse.YawDeg * Envelope;
		RollOffset += Impulse.RollDeg * Envelope;
	}

	NewViewLocation = ViewLocation;
	NewFOV = FOV;
	NewViewRotation = ViewRotation + FRotator(PitchOffset, YawOffset, RollOffset);
}
