#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GrappleProjectile.generated.h"

class UCableComponent;
class UProceduralMeshComponent;
class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogAsgGrapple, Log, All);

UCLASS(Abstract)
class ASGGRAPPLINGHOOK_API AGrappleProjectile : public AActor
{
	GENERATED_BODY()

public:
	AGrappleProjectile();

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<USphereComponent> CollisionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** The launched three-claw grapple hook head. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ClawMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UCableComponent> CableComponent;

	/** Procedural rope used while the hook is flying (smooth sine sway instead of unstable cable physics). */
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SmoothCable;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UMaterialInterface> CableMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UMaterialInterface> CableMaterial1P;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FlightGravityScale = 1.f;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFGOnProjectileImpact, const FHitResult&, HitResult);
	FFGOnProjectileImpact OnProjectileImpactEvent;

public:
	void SetInitialVelocity(const FVector& InVelocity);
	void SetFirstPersonCableMaterial();

	/** Pass world start/end + sway phase to draw the smooth flight rope; bSway=false restores the default cable. */
	void UpdateSmoothCable(const FVector& StartWorld, const FVector& EndWorld, float Phase, bool bSway);

	void ConfigureAsSimulated(AActor* InInstigatorActor);
	void ConfigureAsCosmetic();

	void AttachToAnchor(const FVector& Location, const FRotator& Rotation, USceneComponent* AttachTo = nullptr, FName BoneName = NAME_None);

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleProjectileStop(const FHitResult& ImpactResult);

private:
	bool bWasMaterial1P = false;
	bool bCosmetic = false;
	bool bImpacted = false;

	// Per-shot randomized smooth rope parameters (initialized lazily on the first flight frame).
	bool bSmoothCableParamsInit = false;
	float SmoothCableWaves = 2.5f;
	float SmoothCableAmpRatio = 0.035f;
	float SmoothCableAmpCap = 110.f;
	float SmoothCablePhaseOffset = 0.f;
	float SmoothCableSpeedMul = 1.f;
	float SmoothCableHarmonicRatio = 0.3f;
	float SmoothCableHarmonicWaves = 1.6f;
};
