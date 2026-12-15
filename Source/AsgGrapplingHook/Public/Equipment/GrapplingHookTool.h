#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "Equipment/FGWeapon.h"
#include "Input/FGBoundMappingContextHandle.h"
#include "Projectiles/GrappleProjectile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Equipment/GrappleWristArmComponent.h"
#include "Equipment/GrappleViewmodelMotion.h"
#include "GrapplingHookTool.generated.h"

class AGrapplingHookTool;
class UFGCharacterMovementComponent;
class UFGInputMappingContext;
class AFGPlayerController;
class UFGEnhancedInputComponent;
class UGrappleControlsHintWidget;
class UGrappleRecoilCameraModifier;
class UImage;
class UTexture2D;
class AFGHUD;

UCLASS()
class ASGGRAPPLINGHOOK_API UGrapplingHookRCO : public UFGRemoteCallObject
{
	GENERATED_BODY()

public:
	UFUNCTION(Server, Reliable)
	void ServerReportGrappleFired(AGrapplingHookTool* Tool, const FVector& FireLocation, const FVector& FireVelocity);

	UFUNCTION(Server, Reliable)
	void ServerReportGrappleAttached(AGrapplingHookTool* Tool, const FVector& AnchorLocation, const FRotator& AnchorRotation, float DesiredLength);

	UFUNCTION(Server, Reliable)
	void ServerReportGrappleRetracted(AGrapplingHookTool* Tool, const FVector& ReleaseVelocity);

	UFUNCTION(Server, Reliable)
	void ServerSetDesiredCableLength(AGrapplingHookTool* Tool, float NewLength);

	UFUNCTION(Server, Unreliable)
	void ServerReportGrappleVelocity(AGrapplingHookTool* Tool, const FVector& Velocity);

	UFUNCTION(Server, Reliable)
	void ServerSetGrappleConfig(AGrapplingHookTool* Tool, float ReelSpeedRatio, float MaxCableLengthRatio, float EjectionSpeedRatio);

private:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(Replicated)
	bool bDummy = true;
};

USTRUCT(BlueprintType)
struct FGrapplingHookUpgradesChain
{
	GENERATED_BODY()

public:
	float GetActiveValue(const UObject* Context) const;
	float GetActiveValue(UWorld* Context) const;

	float GetMaximumValue(const UObject* Context) const;
	float GetMaximumValue(UWorld* Context) const;

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BaseValue = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<TSubclassOf<UFGSchematic>, float> Upgrades;

	UPROPERTY(BlueprintReadOnly)
	float ConfigRatio = 1.f;
};

UCLASS(Abstract)
class ASGGRAPPLINGHOOK_API AGrapplingHookTool : public AFGEquipment
{
	GENERATED_BODY()

	friend class UGrapplingHookRCO;

public:
	AGrapplingHookTool();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void LoadFromItemState_Implementation(const FFGDynamicStruct& ItemState) override;
	virtual FFGDynamicStruct SaveToItemState_Implementation() const override;
	virtual bool ShouldSave_Implementation() const override;

	virtual void Equip(AFGCharacterPlayer* Character) override;
	virtual void UnEquip() override;
	virtual void AddEquipmentActionBindings() override;

	// Wrist-mounted visual (v5 armor + reel + folded claw); hides the original equipment mesh.
	UPROPERTY(EditDefaultsOnly, Category="Grapple|Wrist Prototype")
	bool bEnableWristVisualPrototype = true;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WristVisualRoot = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> WristArmorMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> WristReelMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WristHandRoot = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> WristHandMesh = nullptr;

	/** Coil spring mesh on the +Y rail; front (fist-side) end fixed, stretches backward along X with the grip action. */
	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> WristSpringMesh = nullptr;

	/** Moving rear spring seat (yellow slider + screw + rear socket); slides backward together with the spring rear end. */
	UPROPERTY(Transient)
	TObjectPtr<class UStaticMeshComponent> WristSpringSeatMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequenceBase> WristPoseAnim = nullptr;

	/** Camera-attached copy of the 1P arm mesh used as our viewmodel, so it follows camera pitch like vanilla weapons. */
	UPROPERTY(Transient)
	TObjectPtr<UGrappleWristArmComponent> WristArmMesh = nullptr;

	/** Procedural camera recoil modifier owned while the wrist viewmodel exists. */
	UPROPERTY(Transient)
	TObjectPtr<UGrappleRecoilCameraModifier> RecoilCameraModifier = nullptr;

	/** Original character 1P mesh: right-arm bones hidden while our viewmodel is active (legs/feet/body stay visible). */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> WristSourceArm = nullptr;

	bool bWristSourceArmBoneHidden = false;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> WristMuzzle = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UStaticMeshComponent>> WristPetalMeshes;

	UPROPERTY(Transient)
	TMap<TObjectPtr<class UPrimitiveComponent>, bool> HiddenEquipmentComponents;

	void RetractGrapple();

	UFUNCTION(BlueprintCallable, Category="Grapple|Config")
	void SetGrappleConfig(float NewReelSpeedRatio, float NewMaxCableLengthRatio, float NewEjectionSpeedRatio);

	UFUNCTION(BlueprintCallable, Category="Grapple|Config")
	void RefreshGrappleConfig();

	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetReelSpeedRatio() const { return UpgradesSpeed.ConfigRatio; }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetMaxCableLengthRatio() const { return UpgradesLength.ConfigRatio; }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetEjectionSpeedRatio() const { return UpgradesPower.ConfigRatio; }

	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetReelSpeedValue() const { return UpgradesSpeed.GetActiveValue(this); }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetMaxCableLengthValue() const { return UpgradesLength.GetActiveValue(this); }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetEjectionSpeedValue() const { return UpgradesPower.GetActiveValue(this); }

	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetReelSpeedMaximum() const { return UpgradesSpeed.GetMaximumValue(this); }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetMaxCableLengthMaximum() const { return UpgradesLength.GetMaximumValue(this); }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetEjectionSpeedMaximum() const { return UpgradesPower.GetMaximumValue(this); }

	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetReelSpeedBase() const { return UpgradesSpeed.BaseValue; }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetMaxCableLengthBase() const { return UpgradesLength.BaseValue; }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") float GetEjectionSpeedBase() const { return UpgradesPower.BaseValue; }

	UFUNCTION(BlueprintPure, Category="Grapple|Config") bool IsReelSpeedTunable() const { return UpgradesSpeed.GetMaximumValue(this) > UpgradesSpeed.BaseValue + KINDA_SMALL_NUMBER; }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") bool IsMaxCableLengthTunable() const { return UpgradesLength.GetMaximumValue(this) > UpgradesLength.BaseValue + KINDA_SMALL_NUMBER; }
	UFUNCTION(BlueprintPure, Category="Grapple|Config") bool IsEjectionSpeedTunable() const { return UpgradesPower.GetMaximumValue(this) > UpgradesPower.BaseValue + KINDA_SMALL_NUMBER; }

	UFUNCTION(BlueprintPure, Category="Grapple|Hint") bool ShouldShowControlsHint() const;

	UFUNCTION(Server, Unreliable)
	void ServerTickGrapple(float DeltaSeconds);
	UFUNCTION()
	void ClientTickGrapple(float DeltaSeconds);

	UFUNCTION()
	void HandleInput_PrimaryFire();
	UFUNCTION()
	void HandleInput_PrimaryFireReleased();
	UFUNCTION()
	void HandleInput_RetractCable();
	UFUNCTION()
	void HandleInput_ExtendCable();

	void TickTensionForce(float DeltaSeconds);

	void UpdateDeathState();

protected:
	UFUNCTION()
	void OnGrappleHitSurface(const FHitResult& HitResult);

	float GetDistanceToGrappleForcePoint() const;
	UFUNCTION(BlueprintPure)
	FVector GetGrappleForcePoint() const;

	UFUNCTION(BlueprintPure)
	float GetDesiredCableLengthQueries() const;

	UFUNCTION(BlueprintImplementableEvent)
	void OnGrappleFired();
	UFUNCTION(BlueprintImplementableEvent)
	void OnGrappleAttached();
	UFUNCTION(BlueprintImplementableEvent)
	void OnGrappleStartedRetracting();
	UFUNCTION(BlueprintImplementableEvent)
	void OnGrappleFinishedRetracting();

	UFUNCTION(BlueprintImplementableEvent)
	void OnDesiredCableLengthChanged(float NewRatio);

	float GetCableLengthControlStep() const;
	float GetMaxCableLength() const;
	float GetTearingDistance() const;
	float GetInitialHookVelocity() const;

	UFUNCTION(BlueprintNativeEvent)
	USceneComponent* GetCableAttachComponent() const;
	USceneComponent* GetCableAttachComponent_Implementation() const;
	UFUNCTION(BlueprintImplementableEvent)
	FVector GetShootingSourceLocation() const;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Input)
	TObjectPtr<UFGInputMappingContext> GrappleInputContext = nullptr;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Input)
	TObjectPtr<UInputAction> PrimaryFireAction = nullptr;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Input)
	TObjectPtr<UInputAction> RetractCableAction = nullptr;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category=Input)
	TObjectPtr<UInputAction> ExtendCableAction = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
	TSubclassOf<UUserWidget> CrosshairHighlightWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple")
	TSubclassOf<UGrappleControlsHintWidget> ControlsHintWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Projectile")
	TSubclassOf<AGrappleProjectile> GrappleProjectileClass = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Upgrades")
	FGrapplingHookUpgradesChain UpgradesLength;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Upgrades")
	FGrapplingHookUpgradesChain UpgradesPower;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Upgrades")
	FGrapplingHookUpgradesChain UpgradesSpeed;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Upgrades")
	FGrapplingHookUpgradesChain UpgradesDurability;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Cable")
	FName CableAttachComponentSocket;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Cable")
	float CableGravityScaleBeforeHit = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Grapple|Cable")
	float CableGravityScaleAfterHit = 3;

private:
	enum class EWristGrappleState : uint8
	{
		Idle,
		Flying,
		Pulling,
		Arrived,
		Retracting
	};

	void TickWristGrapple(float DeltaSeconds);
	void TickCrosshair();
	void ApplyCrosshairVisual(bool bCanHit);
	void EnsureVanillaCrosshairHidden();
	void RestoreVanillaCrosshair();
	void HideOriginalEquipmentComponents();
	void BuildWristVisual(AFGCharacterPlayer* Character);
	void DestroyWristVisual();
	void UpdateWristVisual(float DeltaSeconds);
	void BeginRetract(bool bFromAnchor);
	void StopPull(bool bZeroVelocity);
	void AbortActiveGrapple();
	bool CanUseGrapple() const;
	FVector GetAnchorWorldLocation() const;
	FVector GetAimOrigin() const;
	FVector GetHandLocation() const;
	USceneComponent* GetLocalCableAttachComponent() const;

	EWristGrappleState WristState = EWristGrappleState::Idle;
	FVector WristFireOrigin = FVector::ZeroVector;
	float WristFlightTime = 0.f;
	bool bWristPrimaryHeld = false;
	bool bWristPullOverrides = false;
	float WristSavedAirControl = 0.3f;
	float WristSavedGravityScale = 1.f;
	TWeakObjectPtr<class UPrimitiveComponent> WristAnchorComponent;
	FVector WristAnchorLocalLocation = FVector::ZeroVector;
	float CachedCableTeleportDistance = 500.f;
	bool bCachedCableResetAfterTeleport = false;
	bool bWristOutboundBoosted = false;
	float WristRetractSpeedCurrent = 10000.f;
	float WristClawOpenAlpha = 0.f;
	float WristReelSpinDeg = 0.f;
	float WristLastCableStraightLength = 0.f;
	float WristCableSwayPhase = 0.f;
	bool bWristGripHeld = false;
	float WristGripAlpha = 0.f;
	void TriggerWristRecoil(bool bCatchRecoil);
	void ComputeWristLocomotion(float DeltaSeconds, FGrappleViewmodelOffset& OutOffset);
	float WristFireRecoilAge = -1.f;
	float WristCatchRecoilAge = -1.f;
	float WristFireRecoilYaw = 0.f;
	float WristFireRecoilRoll = 0.f;
	float WristCatchRecoilYaw = 0.f;
	float WristCatchRecoilRoll = 0.f;
	bool bWristViewmodelOffsetsActive = false;
	bool bWristLocoInitialized = false;
	bool bWristLocoWasOnGround = true;
	float WristRunPhase = 0.f;
	float WristWalkWeight = 0.f;
	float WristAirTime = 0.f;
	float WristAirPoseWeight = 0.f;
	bool bWristJumpStartActive = false;
	float WristJumpStartAge = 0.f;
	float WristLandAge = -1.f;
	FGrappleViewmodelOffset WristLastAirOffset;
	/** Equip gesture age (seconds since Equip built the viewmodel); < 0 when finished. Purely visual, never blocks firing. */
	float WristEquipAge = -1.f;

	/** Wrist SFX played directly from C++ so they land on the same frame as the recoil/retract state changes. */
	UPROPERTY(Transient)
	TObjectPtr<class USoundBase> WristFireSound = nullptr;

	/** Second Rebar Gun fire variation (the game randomizes between two shot takes). */
	UPROPERTY(Transient)
	TObjectPtr<class USoundBase> WristFireSoundAlt = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class USoundBase> WristRetractSound = nullptr;

	/** Active retract audio component; stopped immediately when the reset ding fires (or retract is cancelled). */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> WristRetractAudio = nullptr;

	/** M1 Garand-style clip ping played when the claw finishes retracting and resets to Idle. */
	UPROPERTY(Transient)
	TObjectPtr<class USoundBase> WristResetPingSound = nullptr;

	void StartWristRetractSound();
	void StopWristRetractSound();

	void SetInputContextRegistered(AFGPlayerController* Controller, const bool bRegistered);

	void SetClientAuthoritativeMovement(bool bEnable);

	void ApplyReleaseVelocity(const FVector& ReleaseVelocity);

	void SpawnSimulatedProjectile(const FVector& FireLocation, const FVector& FireVelocity);
	void SpawnCosmeticProjectile(const FVector& FireLocation, const FVector& FireVelocity);
	void DestroyProjectile();

	void ReassertOwnerState();

	void UpdateCableVisual(float DeltaSeconds = 0.f);

	FString GrappleNetContext() const;

	UFUNCTION()
	void OnRep_ProjectileActive();
	UFUNCTION()
	void OnRep_GrappleAttached();
	UFUNCTION()
	void OnRep_DesiredCableLength();
	UFUNCTION()
	void OnRep_GrappleForcePointLocation();

private:

	UPROPERTY(Transient, ReplicatedUsing=OnRep_ProjectileActive)
	bool bGrappleProjectileActive = false;

	UPROPERTY(Transient, Replicated)
	FVector GrappleFireLocation = FVector::ZeroVector;
	UPROPERTY(Transient, Replicated)
	FVector GrappleFireVelocity = FVector::ZeroVector;

	UPROPERTY(Transient, ReplicatedUsing=OnRep_DesiredCableLength)
	float DesiredCableLength = 0;

	UPROPERTY(Transient, ReplicatedUsing=OnRep_GrappleAttached)
	bool bGrappleAttached = false;

	UPROPERTY(Transient, ReplicatedUsing=OnRep_GrappleForcePointLocation)
	FVector GrappleForcePointLocation = FVector::ZeroVector;

	UPROPERTY(Transient, Replicated)
	FRotator GrappleForcePointRotation = FRotator::ZeroRotator;

	UPROPERTY(Transient, Replicated)
	float ReplicatedReelSpeedMax = -1.f;

	bool bLocalProjectileActive = false;
	bool bLocalAttached = false;
	bool bAnchorIsDynamic = false;
	FVector LocalAnchorLocation = FVector::ZeroVector;
	FRotator LocalAnchorRotation = FRotator::ZeroRotator;
	float LocalDesiredCableLength = 0.f;
	FVector LocalFireLocation = FVector::ZeroVector;
	FVector LocalFireVelocity = FVector::ZeroVector;
	float LocalFlightTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<AGrappleProjectile> GrappleProjectile = nullptr;

	float DesiredCableLengthControlQuery = 0;

	bool bInputsBound = false;

	FBoundMappingContextHandle GrappleInputContextHandle;

	bool bRetracted = true;

	bool bOwnerDead = false;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> CrosshairHighlightWidget;

	UPROPERTY(Transient)
	TObjectPtr<UImage> CrosshairImage;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CrosshairNormalTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CrosshairHitTexture;

	bool bCrosshairVisualValid = false;
	bool bCrosshairHitVisual = false;

	TWeakObjectPtr<AFGHUD> HiddenVanillaCrosshairHUD;

	UPROPERTY(Transient)
	TObjectPtr<UGrappleControlsHintWidget> ControlsHintWidget;

	void ApplyConfigRatios();
	void PushConfigToServer();

	bool ReconcileResearchSnap();

	float ConfigSnapCheckAccumulator = 0.f;

	void ReconcileControlsHintMemory();
	void RegisterReelSuccess();
	void RegisterReelOutSuccess();

	bool bWasAttachedForHint = false;
	bool bControlsHintVisible = false;
	bool bReelInputThisFrame = false;
	float ReelHoldSeconds = 0.f;
	bool bReelHoldCounted = false;
	bool bExtendInputThisFrame = false;
	float ExtendHoldSeconds = 0.f;
	bool bExtendHoldCounted = false;
};
