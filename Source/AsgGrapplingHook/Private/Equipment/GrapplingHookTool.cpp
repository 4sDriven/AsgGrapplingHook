#include "Equipment/GrapplingHookTool.h"

#include "Equipment/GrappleRecoilCameraModifier.h"
#include "Equipment/GrappleViewmodelMotion.h"
#include "GrappleLocalConfig.h"
#include "UI/GrappleControlsHintWidget.h"
#include "Misc/DateTime.h"
#include "CableComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Input/FGEnhancedInputComponent.h"
#include "Input/FGInputMappingContext.h"
#include "FGPlayerController.h"
#include "FGHUD.h"
#include "FGHealthComponent.h"
#include "FGSchematicManager.h"
#include "Net/UnrealNetwork.h"
#include "Components/SphereComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/ConfigCacheIni.h"

static constexpr float ClientTensionCompensation = 1.5f;

// UGameplayStatics::PlaySound2D goes through UE audio, not Wwise, so it bypasses both the
// game's master volume (RTPC.Menu_Volume_Master) and the Wwise event gain. Scale mod sounds
// by the master volume so they stay balanced with Rebar Gun in game audio settings.
static float GetGrappleAudioMasterScale()
{
	FString FloatValues;
	if (GConfig && GConfig->GetString(TEXT("/Script/FactoryGame.FGGameUserSettings"), TEXT("mFloatValues"), FloatValues, GGameUserSettingsIni))
	{
		const FString Key = TEXT("\"RTPC.Menu_Volume_Master\",");
		const int32 Idx = FloatValues.Find(Key, ESearchCase::IgnoreCase);
		if (Idx != INDEX_NONE)
		{
			const int32 Start = Idx + Key.Len();
			const int32 End = FloatValues.Find(TEXT(")"), ESearchCase::IgnoreCase, ESearchDir::FromStart, Start);
			if (End != INDEX_NONE)
			{
				const float Val = FCString::Atof(*FloatValues.Mid(Start, End - Start).TrimStartAndEnd());
				if (Val >= 0.f && Val <= 1.f)
				{
					return Val;
				}
			}
		}
	}
	return 1.f;
}

// Wrist grapple tunables (Unreal units: cm, cm/s)
static constexpr float WristMaxRange = 10000.f;         // 100 m
static constexpr float WristFireSpeed = 10000.f;        // 100 m/s for the first 50 m
static constexpr float WristFireBoostDistance = 5000.f; // accelerate after 50 m
static constexpr float WristFireBoostSpeed = 20000.f;   // 200 m/s beyond 50 m
static constexpr float WristPullSpeed = 3500.f;         // 35 m/s
static constexpr float WristRetractSpeed = 10000.f;     // 100 m/s within 50 m
static constexpr float WristRetractDistanceCap = 5000.f; // retract duration capped at 50 m / 100 m/s = 0.5 s
static constexpr float WristArriveDistance = 140.f;     // stop pulling near anchor
static constexpr float WristRetractDoneDistance = 60.f; // hook back in hand

// Camera-attached wrist viewmodel base transform (matches the solved v5 pose) and wrist point in camera space.
static const FVector WristViewmodelBaseLoc(-45.7138f, -1.0157f, -147.8937f);
static const FRotator WristViewmodelBaseRot(0.f, -90.f, 0.f);
static const FVector WristViewmodelWristCamRel(20.5f, 9.5f, -11.5f);

static float EvalRecoilEnvelope(float Age, float AttackTime, float DecayTime)
{
	if (Age < 0.f)
	{
		return 0.f;
	}
	if (Age < AttackTime)
	{
		const float U = FMath::Clamp(Age / FMath::Max(AttackTime, 0.001f), 0.f, 1.f);
		return U * U * (3.f - 2.f * U);
	}
	return FMath::Exp(-(Age - AttackTime) / FMath::Max(DecayTime, 0.001f));
}

// Wrist cable visual tuning: smoother, rounder physics sway while the hook is flying out.
static constexpr int32 WristCableSegments = 40;
static constexpr int32 WristCableSides = 8;
static constexpr int32 WristCableSolverIterations = 16;
static constexpr float WristCableSubstepTime = 0.005f;

static void ConfigureWristCableVisual(UCableComponent* Cable)
{
	if (!Cable)
	{
		return;
	}
	const int32 NewSegments = FMath::Max(Cable->NumSegments, WristCableSegments);
	const int32 NewSides = FMath::Max(Cable->NumSides, WristCableSides);
	const bool bCountsChanged = NewSegments != Cable->NumSegments || NewSides != Cable->NumSides;
	Cable->NumSegments = NewSegments;
	Cable->NumSides = NewSides;
	Cable->SolverIterations = FMath::Max(Cable->SolverIterations, WristCableSolverIterations);
	Cable->SubstepTime = FMath::Min(Cable->SubstepTime, WristCableSubstepTime);
	Cable->bEnableStiffness = true;
	if (bCountsChanged && Cable->IsRegistered())
	{
		// Deferred spawning already registered the component using the blueprint's counts.
		// Unregister/register so OnRegister rebuilds the particle array and the render proxy uses the new counts.
		Cable->UnregisterComponent();
		Cable->RegisterComponent();
	}
}

static void InitializeWristCableEnd(UCableComponent* Cable, USceneComponent* AttachComp)
{
	if (!Cable)
	{
		return;
	}
	Cable->SetAttachEndToComponent(AttachComp, NAME_None);
	Cable->UpdateComponentToWorld();
	if (AttachComp)
	{
		AttachComp->UpdateComponentToWorld();
	}
	const FVector Start = Cable->GetComponentLocation();
	const FVector End = AttachComp ? AttachComp->GetComponentLocation() : Start;
	Cable->CableLength = FMath::Max(10.f, FVector::Distance(Start, End));
	if (Cable->IsRegistered())
	{
		// Rebuild particles now that both ends and the true length are known (otherwise short shots keep collapsed particles).
		Cable->UnregisterComponent();
		Cable->RegisterComponent();
	}
}

#define BIND_ACTION(Controller, Action, TriggerEvent, FuncName) \
	{ \
		FFGRuntimeInputActionDelegate Delegate; \
		Delegate.BindUFunction(this, FuncName); \
		Controller->BindToAction(Action, ETriggerEvent::TriggerEvent, Delegate); \
	}

void UGrapplingHookRCO::ServerReportGrappleFired_Implementation(AGrapplingHookTool* Tool, const FVector& FireLocation, const FVector& FireVelocity)
{
	if (!Tool)
	{
		return;
	}
	Tool->GrappleFireLocation = FireLocation;
	Tool->GrappleFireVelocity = FireVelocity;
	Tool->bGrappleProjectileActive = true;
	Tool->bGrappleAttached = false;
	Tool->DesiredCableLength = 0.f;
	Tool->GrappleForcePointLocation = FVector::ZeroVector;
	Tool->GrappleForcePointRotation = FRotator::ZeroRotator;
	Tool->OnRep_ProjectileActive();
}

void UGrapplingHookRCO::ServerReportGrappleAttached_Implementation(AGrapplingHookTool* Tool, const FVector& AnchorLocation, const FRotator& AnchorRotation, float DesiredLength)
{
	if (!Tool)
	{
		return;
	}
	const float MaxLength = Tool->GetMaxCableLength();
	Tool->ReplicatedReelSpeedMax = Tool->UpgradesSpeed.GetMaximumValue(Tool);
	Tool->GrappleForcePointLocation = AnchorLocation;
	Tool->GrappleForcePointRotation = AnchorRotation;
	Tool->bGrappleAttached = true;
	Tool->bGrappleProjectileActive = true;
	Tool->DesiredCableLength = FMath::Clamp(DesiredLength, 0.f, MaxLength * 1.5f);
	Tool->SetClientAuthoritativeMovement(true);
	Tool->OnRep_ProjectileActive();
	Tool->OnRep_GrappleForcePointLocation();
	Tool->OnRep_GrappleAttached();
	Tool->OnRep_DesiredCableLength();
}

void UGrapplingHookRCO::ServerReportGrappleRetracted_Implementation(AGrapplingHookTool* Tool, const FVector& ReleaseVelocity)
{
	if (!Tool)
	{
		return;
	}
	Tool->ApplyReleaseVelocity(ReleaseVelocity);
	Tool->SetClientAuthoritativeMovement(false);
	Tool->bGrappleProjectileActive = false;
	Tool->bGrappleAttached = false;
	Tool->DesiredCableLength = 0.f;
	Tool->GrappleForcePointLocation = FVector::ZeroVector;
	Tool->OnRep_ProjectileActive();
	Tool->OnRep_GrappleAttached();
	Tool->OnRep_DesiredCableLength();
}

void UGrapplingHookRCO::ServerSetDesiredCableLength_Implementation(AGrapplingHookTool* Tool, float NewLength)
{
	if (!Tool)
	{
		return;
	}
	Tool->DesiredCableLength = FMath::Clamp(NewLength, 0.f, Tool->GetMaxCableLength() * 1.5f);
	Tool->OnRep_DesiredCableLength();
}

void UGrapplingHookRCO::ServerReportGrappleVelocity_Implementation(AGrapplingHookTool* Tool, const FVector& Velocity)
{
	if (!Tool || !Tool->bGrappleAttached)
	{
		return;
	}
	if (const AFGCharacterPlayer* Character = Tool->GetInstigatorCharacter())
	{
		if (UFGCharacterMovementComponent* Movement = Character->GetFGMovementComponent())
		{
			Movement->Velocity = Velocity;
		}
	}
}

void UGrapplingHookRCO::ServerSetGrappleConfig_Implementation(AGrapplingHookTool* Tool, float ReelSpeedRatio, float MaxCableLengthRatio, float EjectionSpeedRatio)
{
	if (!Tool)
	{
		return;
	}
	Tool->UpgradesSpeed.ConfigRatio = FMath::Clamp(ReelSpeedRatio, 0.f, 1.f);
	Tool->UpgradesLength.ConfigRatio = FMath::Clamp(MaxCableLengthRatio, 0.f, 1.f);
	Tool->UpgradesPower.ConfigRatio = FMath::Clamp(EjectionSpeedRatio, 0.f, 1.f);
}

void UGrapplingHookRCO::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UGrapplingHookRCO, bDummy);
}

float FGrapplingHookUpgradesChain::GetActiveValue(const UObject* Context) const
{
	return GetActiveValue(Context->GetWorld());
}

float FGrapplingHookUpgradesChain::GetActiveValue(UWorld* Context) const
{
	const float Maximum = GetMaximumValue(Context);
	return FMath::Lerp(BaseValue, Maximum, FMath::Clamp(ConfigRatio, 0.f, 1.f));
}

float FGrapplingHookUpgradesChain::GetMaximumValue(const UObject* Context) const
{
	return GetMaximumValue(Context->GetWorld());
}

float FGrapplingHookUpgradesChain::GetMaximumValue(UWorld* Context) const
{
	float ActiveValue = BaseValue;
	const AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(Context);
	if (!SchematicManager)
	{
		return BaseValue;
	}
	for (const TTuple<TSubclassOf<UFGSchematic>, float>& Upgrade : Upgrades)
	{
		if (Upgrade.Key && SchematicManager->IsSchematicPurchased(Upgrade.Key))
		{
			ActiveValue = FMath::Max(ActiveValue, Upgrade.Value);
		}
	}
	return ActiveValue;
}

AGrapplingHookTool::AGrapplingHookTool()
{
	// The BP's SoundCues for Shot/Retract are muted in content; C++ plays the waves directly on the
	// same frame as the fire/recoil and retract transitions so the audio stays in sync with the viewmodel.
	static ConstructorHelpers::FObjectFinder<USoundBase> FireFinder(TEXT("/AsgGrapplingHook/Sounds/S_GrapplingHook_Shot.S_GrapplingHook_Shot"));
	if (FireFinder.Succeeded())
	{
		WristFireSound = FireFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> FireAltFinder(TEXT("/AsgGrapplingHook/Sounds/S_GrapplingHook_ShotAlt.S_GrapplingHook_ShotAlt"));
	if (FireAltFinder.Succeeded())
	{
		WristFireSoundAlt = FireAltFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> RetractFinder(TEXT("/AsgGrapplingHook/Sounds/S_GrapplingHook_Retract.S_GrapplingHook_Retract"));
	if (RetractFinder.Succeeded())
	{
		WristRetractSound = RetractFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> ResetPingFinder(TEXT("/AsgGrapplingHook/Sounds/S_GrapplingHook_ResetPing.S_GrapplingHook_ResetPing"));
	if (ResetPingFinder.Succeeded())
	{
		WristResetPingSound = ResetPingFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UTexture2D> CrosshairNormalFinder(TEXT("/AsgGrapplingHook/Textures/T_GrappleCrosshairHighlight.T_GrappleCrosshairHighlight"));
	if (CrosshairNormalFinder.Succeeded())
	{
		CrosshairNormalTexture = CrosshairNormalFinder.Object;
	}
	static ConstructorHelpers::FObjectFinder<UTexture2D> CrosshairHitFinder(TEXT("/AsgGrapplingHook/Textures/T_GrappleCrosshairHit.T_GrappleCrosshairHit"));
	if (CrosshairHitFinder.Succeeded())
	{
		CrosshairHitTexture = CrosshairHitFinder.Object;
	}
}

void AGrapplingHookTool::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bOwner = IsLocalInstigator();

	UpdateDeathState();
	if (bOwnerDead)
	{
		return;
	}

	if (bOwner)
	{
		TickWristGrapple(DeltaSeconds);
		UpdateCableVisual(DeltaSeconds);
		UpdateWristVisual(DeltaSeconds);
	}
	else if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateCableVisual(DeltaSeconds);
	}
}

void AGrapplingHookTool::UpdateDeathState()
{
	bool bDead = false;
	if (const AFGCharacterPlayer* Character = GetInstigatorCharacter())
	{
		if (const UFGHealthComponent* Health = Character->GetHealthComponent())
		{
			bDead = Health->IsDead();
		}
	}

	if (bDead == bOwnerDead)
	{
		return;
	}
	bOwnerDead = bDead;

	if (bDead)
	{
		if (IsLocalInstigator())
		{
			RetractGrapple();
			if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetInstigatorController()))
			{
				SetInputContextRegistered(Controller, false);
			}
		}
		else if (HasAuthority())
		{
			SetClientAuthoritativeMovement(false);
		}
	}
	else
	{
		if (IsLocalInstigator())
		{
			if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetInstigatorController()))
			{
				SetInputContextRegistered(Controller, true);
			}
		}
	}
}

void AGrapplingHookTool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGrapplingHookTool, bGrappleProjectileActive);
	DOREPLIFETIME(AGrapplingHookTool, GrappleFireLocation);
	DOREPLIFETIME(AGrapplingHookTool, GrappleFireVelocity);
	DOREPLIFETIME(AGrapplingHookTool, DesiredCableLength);
	DOREPLIFETIME(AGrapplingHookTool, bGrappleAttached);
	DOREPLIFETIME(AGrapplingHookTool, GrappleForcePointLocation);
	DOREPLIFETIME(AGrapplingHookTool, GrappleForcePointRotation);
	DOREPLIFETIME(AGrapplingHookTool, ReplicatedReelSpeedMax);
}

void AGrapplingHookTool::ServerTickGrapple_Implementation(const float DeltaSeconds)
{
	if (IsLocalInstigator())
	{
		return;
	}
	if (!bGrappleAttached)
	{
		return;
	}
	SetClientAuthoritativeMovement(true);
}

void AGrapplingHookTool::LoadFromItemState_Implementation(const FFGDynamicStruct& itemState)
{
	Super::LoadFromItemState_Implementation(itemState);
}

FFGDynamicStruct AGrapplingHookTool::SaveToItemState_Implementation() const
{
	return Super::SaveToItemState_Implementation();
}

bool AGrapplingHookTool::ShouldSave_Implementation() const
{
	return false;
}

void AGrapplingHookTool::Equip(AFGCharacterPlayer* Character)
{
	// Wrist gadget: dedicated one-handed equipment animation set (idle/jump/fall) instead of empty-hand locomotion.
	mArmAnimation = EArmEquipment::AE_OneHandEquipment;
	Super::Equip(Character);

	// Hide the original grappling-gun mesh (ToolMesh etc.) owned by the equipment blueprint.
	if (IsLocalInstigator())
	{
		HideOriginalEquipmentComponents();
	}

	BuildWristVisual(Character);
	if (IsLocalInstigator())
	{
		HideOriginalEquipmentComponents();
	}

	if (HasAuthority())
	{
		ReplicatedReelSpeedMax = UpgradesSpeed.GetMaximumValue(this);
	}

	AFGPlayerController* Controller = Character->GetFGPlayerController();
	SetInputContextRegistered(Controller, true);

	if (Controller && Controller->IsLocalController())
	{
		RefreshGrappleConfig();
		ReconcileControlsHintMemory();

		CrosshairHighlightWidget = CreateWidget(Controller, CrosshairHighlightWidgetClass);
		CrosshairHighlightWidget->AddToPlayerScreen(10);
		CrosshairHighlightWidget->SetVisibility(ESlateVisibility::Hidden);
		CrosshairImage = CrosshairHighlightWidget ? Cast<UImage>(CrosshairHighlightWidget->GetWidgetFromName(TEXT("Highlight"))) : nullptr;
		bCrosshairVisualValid = false;
		bCrosshairHitVisual = false;
		if (!CrosshairNormalTexture)
		{
			CrosshairNormalTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AsgGrapplingHook/Textures/T_GrappleCrosshairHighlight.T_GrappleCrosshairHighlight"));
		}
		if (!CrosshairHitTexture)
		{
			CrosshairHitTexture = LoadObject<UTexture2D>(nullptr, TEXT("/AsgGrapplingHook/Textures/T_GrappleCrosshairHit.T_GrappleCrosshairHit"));
		}
		if (CrosshairImage)
		{
			if (!CrosshairNormalTexture)
			{
				CrosshairNormalTexture = Cast<UTexture2D>(CrosshairImage->GetBrush().GetResourceObject());
			}
			if (CrosshairNormalTexture)
			{
				CrosshairImage->SetBrushFromTexture(CrosshairNormalTexture, false);
			}
		}
		EnsureVanillaCrosshairHidden();

		if (ControlsHintWidgetClass)
		{
			ControlsHintWidget = CreateWidget<UGrappleControlsHintWidget>(Controller, ControlsHintWidgetClass);
			if (ControlsHintWidget)
			{
				ControlsHintWidget->AddToPlayerScreen(9);
				ControlsHintWidget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
}

void AGrapplingHookTool::UnEquip()
{
	DestroyWristVisual();
	for (const TPair<TObjectPtr<UPrimitiveComponent>, bool>& Pair : HiddenEquipmentComponents)
	{
		if (UPrimitiveComponent* Comp = Pair.Key)
		{
			Comp->SetVisibility(Pair.Value, false);
			Comp->SetHiddenInGame(!Pair.Value, false);
		}
	}
	HiddenEquipmentComponents.Reset();
	if (CrosshairHighlightWidget)
	{
		CrosshairHighlightWidget->RemoveFromParent();
		CrosshairHighlightWidget = nullptr;
	}
	CrosshairImage = nullptr;
	bCrosshairVisualValid = false;
	bCrosshairHitVisual = false;
	RestoreVanillaCrosshair();
	if (ControlsHintWidget)
	{
		ControlsHintWidget->RemoveFromParent();
		ControlsHintWidget = nullptr;
	}
	bWasAttachedForHint = false;
	bControlsHintVisible = false;

	AbortActiveGrapple();
	bWristPrimaryHeld = false;
	bWristGripHeld = false;

	if (const AFGCharacterPlayer* Character = GetInstigatorCharacter())
	{
		if (AFGPlayerController* Controller = Character->GetFGPlayerController())
		{
			SetInputContextRegistered(Controller, false);
			ClearEquipmentActionBindings();
			bInputsBound = false;
		}
	}

	Super::UnEquip();
}

void AGrapplingHookTool::HideOriginalEquipmentComponents()
{
	TArray<UPrimitiveComponent*> Primitives;
	GetComponents<UPrimitiveComponent>(Primitives);
	for (UPrimitiveComponent* Comp : Primitives)
	{
		if (!Comp)
		{
			continue;
		}
		// Own wrist viewmodel components must stay visible.
		if (Comp == WristArmMesh || Comp == WristArmorMesh || Comp == WristReelMesh || Comp == WristHandMesh || Comp == WristSpringMesh || Comp == WristSpringSeatMesh)
		{
			continue;
		}
		bool bIsWristPetal = false;
		for (const TObjectPtr<UStaticMeshComponent>& Petal : WristPetalMeshes)
		{
			if (Comp == Petal)
			{
				bIsWristPetal = true;
				break;
			}
		}
		if (bIsWristPetal)
		{
			continue;
		}
		if (!HiddenEquipmentComponents.Contains(Comp))
		{
			HiddenEquipmentComponents.Add(Comp, Comp->IsVisible());
		}
		if (Comp->IsVisible() || !Comp->bHiddenInGame)
		{
			Comp->SetVisibility(false, false);
			Comp->SetHiddenInGame(true, false);
		}
	}
}

void AGrapplingHookTool::BuildWristVisual(AFGCharacterPlayer* Character)
{
	DestroyWristVisual();
	if (!bEnableWristVisualPrototype || !IsLocalInstigator() || !Character)
	{
		return;
	}
	USkeletalMeshComponent* Arm = Character->GetMesh1P();
	if (!Arm || Arm->GetBoneIndex(TEXT("lowerarm_r")) == INDEX_NONE || Arm->GetBoneIndex(TEXT("hand_r")) == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("WristVisual skipped: missing lowerarm_r/hand_r on 1P mesh"));
		return;
	}

	UCameraComponent* ViewCamera = Character->FindComponentByClass<UCameraComponent>();
	if (!ViewCamera)
	{
		UE_LOG(LogTemp, Warning, TEXT("WristVisual skipped: missing camera component"));
		return;
	}

	// v5: camera-attached first-person viewmodel (same idea as vanilla weapons): duplicate the game's original 1P
	// arm/glove mesh under the camera, play our pose on the copy and hide the capsule-attached original mesh.
	// This makes the whole arm + wrist armor stay fixed in camera space, following camera pitch/yaw/roll.
	WristPoseAnim = LoadObject<UAnimSequenceBase>(nullptr, TEXT("/AsgGrapplingHook/Anim/ASG_WristPose.ASG_WristPose"));
	USkeletalMesh* SourceMesh = Arm->GetSkeletalMeshAsset();
	if (!SourceMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("WristVisual skipped: 1P arm has no skeletal mesh"));
		return;
	}

	WristSourceArm = Arm;
	// Keep the original 1P body mesh visible (legs/feet show when looking down); hide the right arm chain because
	// our camera-attached copy renders it, and hide the left arm chain entirely.
	bWristSourceArmBoneHidden = false;
	for (const TCHAR* HiddenBoneName : { TEXT("upperarm_r"), TEXT("upperarm_l") })
	{
		const FName HiddenBone(HiddenBoneName);
		if (!Arm->IsBoneHiddenByName(HiddenBone))
		{
			Arm->HideBoneByName(HiddenBone, PBO_None);
			bWristSourceArmBoneHidden = true;
		}
	}

	WristArmMesh = NewObject<UGrappleWristArmComponent>(this, TEXT("WristArmViewmodel"));
	WristArmMesh->SetMobility(EComponentMobility::Movable);
	WristArmMesh->SetSkeletalMeshAsset(SourceMesh);
	WristArmMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WristArmMesh->SetGenerateOverlapEvents(false);
	WristArmMesh->SetCastShadow(false);
	WristArmMesh->SetOwnerNoSee(Arm->bOwnerNoSee);
	WristArmMesh->SetOnlyOwnerSee(Arm->bOnlyOwnerSee);
	for (int32 MaterialIndex = 0; MaterialIndex < Arm->GetNumMaterials(); ++MaterialIndex)
	{
		if (UMaterialInterface* Mat = Arm->GetMaterial(MaterialIndex))
		{
			WristArmMesh->SetMaterial(MaterialIndex, Mat);
		}
	}
	WristArmMesh->SetupAttachment(ViewCamera);
	// Original capsule-attached 1P mesh sits at char rel loc (0,0,-96.528) rot yaw -90; camera at char rel (29,0,64).
	// In camera space at zero pitch that is loc (-29,0,-160.528), rot yaw -90. v5 pose points forearm/hand
	// straight along camera forward and offsets the viewmodel by pose.json wrist_view_offset so only hand + a bit of
	// wrist shows bottom-right (matches the grapple launch direction, which is camera forward).
	WristArmMesh->SetRelativeLocationAndRotation(WristViewmodelBaseLoc, WristViewmodelBaseRot);
	WristArmMesh->RegisterComponent();
	if (AFGPlayerController* PC = Character->GetFGPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			RecoilCameraModifier = Cast<UGrappleRecoilCameraModifier>(PC->PlayerCameraManager->AddNewCameraModifier(UGrappleRecoilCameraModifier::StaticClass()));
		}
	}
	if (WristPoseAnim)
	{
		WristArmMesh->PlayAnimation(WristPoseAnim, true);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("WristVisual: missing ASG_WristPose animation"));
	}
	UE_LOG(LogTemp, Display, TEXT("WristVisual v5 camera viewmodel started (poseAnim=%s singleNode=%d sourceArmVisible=%d hiddenArmBone=%d)"), WristPoseAnim ? *WristPoseAnim->GetName() : TEXT("none"), WristArmMesh->GetSingleNodeInstance() != nullptr, Arm->IsVisible() ? 1 : 0, bWristSourceArmBoneHidden ? 1 : 0);

	auto CreateMesh = [this](const TCHAR* Name, const TCHAR* Path, USceneComponent* Parent, const FVector& Loc, const FQuat& Rot) -> UStaticMeshComponent*
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("WristVisual: missing mesh %s"), Path);
			return nullptr;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, FName(Name));
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetupAttachment(Parent);
		Comp->SetRelativeLocationAndRotation(Loc, Rot);
		Comp->RegisterComponent();
		return Comp;
	};

	// Forearm root: authoring +X toward fingers, +Y left/thumb, +Z dorsal. lowerarm_r local -X points to the wrist.
	WristVisualRoot = NewObject<USceneComponent>(this, TEXT("WristVisualRoot"));
	WristVisualRoot->SetMobility(EComponentMobility::Movable);
	WristVisualRoot->SetupAttachment(WristArmMesh, TEXT("lowerarm_r"));
	WristVisualRoot->SetRelativeLocation(FVector(-27.6f, 0.f, 0.f));
	// Authoring +X = toward fingers (bone -X), +Y = pinky side (bone +Y), +Z = dorsal/back of hand (bone -Z; bone +Z is palm side).
	WristVisualRoot->SetRelativeRotation(FQuat(FVector(0.f, 1.f, 0.f), PI));
	WristVisualRoot->RegisterComponent();

	// Hand root follows hand_r bone (exo frame + dual grip rods; original glove renders underneath).
	WristHandRoot = NewObject<USceneComponent>(this, TEXT("WristHandRoot"));
	WristHandRoot->SetMobility(EComponentMobility::Movable);
	WristHandRoot->SetupAttachment(WristArmMesh, TEXT("hand_r"));
	WristHandRoot->SetRelativeLocation(FVector::ZeroVector);
	WristHandRoot->SetRelativeRotation(FQuat(FVector(0.f, 1.f, 0.f), PI));
	WristHandRoot->RegisterComponent();

	WristArmorMesh = CreateMesh(TEXT("WristArmorV4"), TEXT("/AsgGrapplingHook/Meshes/WristV4/SM_WristForearmV4.SM_WristForearmV4"), WristVisualRoot, FVector::ZeroVector, FQuat::Identity);
	WristReelMesh = CreateMesh(TEXT("WristReelV4"), TEXT("/AsgGrapplingHook/Meshes/WristV4/SM_WristReelV4.SM_WristReelV4"), WristVisualRoot, FVector(-6.1f, 0.55f, 4.0f), FQuat::Identity);
	WristHandMesh = CreateMesh(TEXT("WristHandV4"), TEXT("/AsgGrapplingHook/Meshes/WristV4/SM_WristHandV4.SM_WristHandV4"), WristHandRoot, FVector::ZeroVector, FQuat::Identity);
	// Spring front (fist side) is fixed at x=8.55; geometry extends toward -X so scaling X moves the rear end backward.
	WristSpringMesh = CreateMesh(TEXT("WristSpringV4"), TEXT("/AsgGrapplingHook/Meshes/WristV4/SM_WristSpringV4.SM_WristSpringV4"), WristHandRoot, FVector(8.55f, 5.38f, 1.25f), FQuat::Identity);
	WristSpringSeatMesh = CreateMesh(TEXT("WristSpringSeatV4"), TEXT("/AsgGrapplingHook/Meshes/WristV4/SM_WristSpringSeatV4.SM_WristSpringSeatV4"), WristHandRoot, FVector::ZeroVector, FQuat::Identity);
	// Three-fold claw on the left/front side of the wrist; each petal has its own hinge pivot.
	static const FVector PetalPivots[3] = {
		FVector(4.55f, 5.15f, 1.37f),
		FVector(4.55f, 4.73f, 0.79f),
		FVector(4.55f, 5.57f, 0.79f)
	};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FString MeshPath = FString::Printf(TEXT("/AsgGrapplingHook/Meshes/WristV4/SM_WristPetal%d.SM_WristPetal%d"), Index + 1, Index + 1);
		const FString CompName = FString::Printf(TEXT("WristPetalV4_%d"), Index + 1);
		UStaticMeshComponent* Petal = CreateMesh(*CompName, *MeshPath, WristVisualRoot, PetalPivots[Index], FQuat::Identity);
		if (Petal)
		{
			WristPetalMeshes.Add(Petal);
		}
	}
	// Launch / rope anchor point at the visible claw emitter mouth.
	WristMuzzle = NewObject<USceneComponent>(this, TEXT("WristMuzzle"));
	WristMuzzle->SetMobility(EComponentMobility::Movable);
	WristMuzzle->SetupAttachment(WristVisualRoot);
	// Rope anchor lowered below the coil spring/socket (rope visual half-width is 1.0cm); at the old z=0.95
	// the rope ran straight through the coil spring on the +Y rail while firing/retracting.
	WristMuzzle->SetRelativeLocation(FVector(4.75f, 5.15f, -0.70f));
	WristMuzzle->RegisterComponent();

	WristClawOpenAlpha = 0.f;
	WristReelSpinDeg = 0.f;
	WristLastCableStraightLength = 0.f;
	bWristGripHeld = false;
	WristGripAlpha = 0.f;
	WristFireRecoilAge = -1.f;
	WristCatchRecoilAge = -1.f;
	WristFireRecoilYaw = 0.f;
	WristFireRecoilRoll = 0.f;
	WristCatchRecoilYaw = 0.f;
	WristCatchRecoilRoll = 0.f;
	bWristViewmodelOffsetsActive = false;
	bWristLocoInitialized = false;
	bWristLocoWasOnGround = true;
	WristRunPhase = 0.f;
	WristAirTime = 0.f;
	WristAirPoseWeight = 0.f;
	bWristJumpStartActive = false;
	WristJumpStartAge = 0.f;
	WristLandAge = -1.f;
	WristLastAirOffset = FGrappleViewmodelOffset();
	WristEquipAge = 0.f;
	UpdateWristVisual(0.f);
	UE_LOG(LogTemp, Display, TEXT("WristVisual v5 camera viewmodel built: armor=%d hand=%d reel=%d petals=%d muzzle=%d"), WristArmorMesh != nullptr, WristHandMesh != nullptr, WristReelMesh != nullptr, WristPetalMeshes.Num(), WristMuzzle != nullptr);
}

void AGrapplingHookTool::DestroyWristVisual()
{
	if (RecoilCameraModifier)
	{
		if (const AFGCharacterPlayer* Character = GetInstigatorCharacter())
		{
			if (AFGPlayerController* PC = Character->GetFGPlayerController())
			{
				if (PC->PlayerCameraManager)
				{
					PC->PlayerCameraManager->RemoveCameraModifier(RecoilCameraModifier);
				}
			}
		}
		RecoilCameraModifier = nullptr;
	}
	if (WristSourceArm)
	{
		if (bWristSourceArmBoneHidden)
		{
			WristSourceArm->UnHideBoneByName(FName(TEXT("upperarm_r")));
			WristSourceArm->UnHideBoneByName(FName(TEXT("upperarm_l")));
		}
		bWristSourceArmBoneHidden = false;
		WristSourceArm = nullptr;
	}
	if (WristSpringMesh)
	{
		WristSpringMesh->DestroyComponent();
		WristSpringMesh = nullptr;
	}
	if (WristSpringSeatMesh)
	{
		WristSpringSeatMesh->DestroyComponent();
		WristSpringSeatMesh = nullptr;
	}
	if (WristHandMesh)
	{
		WristHandMesh->DestroyComponent();
		WristHandMesh = nullptr;
	}
	if (WristHandRoot)
	{
		WristHandRoot->DestroyComponent();
		WristHandRoot = nullptr;
	}
	if (WristMuzzle)
	{
		WristMuzzle->DestroyComponent();
		WristMuzzle = nullptr;
	}
	if (WristArmorMesh)
	{
		WristArmorMesh->DestroyComponent();
		WristArmorMesh = nullptr;
	}
	if (WristReelMesh)
	{
		WristReelMesh->DestroyComponent();
		WristReelMesh = nullptr;
	}
	for (UStaticMeshComponent* Petal : WristPetalMeshes)
	{
		if (Petal)
		{
			Petal->DestroyComponent();
		}
	}
	WristPetalMeshes.Reset();
	if (WristVisualRoot)
	{
		WristVisualRoot->DestroyComponent();
		WristVisualRoot = nullptr;
	}
	if (WristArmMesh)
	{
		WristArmMesh->DestroyComponent();
		WristArmMesh = nullptr;
	}
	WristClawOpenAlpha = 0.f;
	WristReelSpinDeg = 0.f;
	WristLastCableStraightLength = 0.f;
	bWristGripHeld = false;
	WristGripAlpha = 0.f;
	WristFireRecoilAge = -1.f;
	WristCatchRecoilAge = -1.f;
	WristFireRecoilYaw = 0.f;
	WristFireRecoilRoll = 0.f;
	WristCatchRecoilYaw = 0.f;
	WristCatchRecoilRoll = 0.f;
	bWristViewmodelOffsetsActive = false;
	bWristLocoInitialized = false;
	bWristLocoWasOnGround = true;
	WristRunPhase = 0.f;
	WristWalkWeight = 0.f;
	WristAirTime = 0.f;
	WristAirPoseWeight = 0.f;
	bWristJumpStartActive = false;
	WristJumpStartAge = 0.f;
	WristLandAge = -1.f;
	WristLastAirOffset = FGrappleViewmodelOffset();
	WristEquipAge = -1.f;
}

void AGrapplingHookTool::TriggerWristRecoil(bool bCatchRecoil)
{
	if (bCatchRecoil)
	{
		// Hook returning to the dock only kicks the wrist viewmodel; the camera is left untouched on catch.
		WristCatchRecoilAge = 0.f;
		WristCatchRecoilYaw = FMath::FRandRange(-0.45f, 0.45f);
		WristCatchRecoilRoll = FMath::FRandRange(-0.70f, 0.70f);
	}
	else
	{
		WristFireRecoilAge = 0.f;
		WristFireRecoilYaw = FMath::FRandRange(-0.60f, 0.60f);
		WristFireRecoilRoll = FMath::FRandRange(-1.00f, 1.00f);
		if (RecoilCameraModifier)
		{
			RecoilCameraModifier->AddRecoilImpulse(1.35f, FMath::FRandRange(-0.32f, 0.32f), FMath::FRandRange(-0.45f, 0.45f), 0.028f, 0.085f);
		}
	}
}

void AGrapplingHookTool::ComputeWristLocomotion(float DeltaSeconds, FGrappleViewmodelOffset& OutOffset)
{
	OutOffset = FGrappleViewmodelOffset();
	AFGCharacterPlayer* Player = GetInstigatorCharacter();
	UFGCharacterMovementComponent* Movement = Player ? Player->GetFGMovementComponent() : nullptr;
	if (!Movement)
	{
		return;
	}
	const bool bOnGround = Movement->IsMovingOnGround();
	const bool bFalling = Movement->IsFalling();
	const float VelZ = Movement->Velocity.Z;
	if (!bWristLocoInitialized)
	{
		bWristLocoInitialized = true;
		bWristLocoWasOnGround = bOnGround;
		WristRunPhase = 0.f;
		WristWalkWeight = 0.f;
		WristAirTime = 0.f;
		WristAirPoseWeight = 0.f;
		bWristJumpStartActive = false;
		WristJumpStartAge = 0.f;
		WristLandAge = -1.f;
		WristLastAirOffset = FGrappleViewmodelOffset();
	}
	if (DeltaSeconds <= 0.f)
	{
		return;
	}

	if (bWristLocoWasOnGround && bFalling)
	{
		WristLandAge = -1.f;
		WristAirTime = 0.f;
		WristLastAirOffset = FGrappleViewmodelOffset();
		if (VelZ > 50.f)
		{
			// Normal jump takeoff; JumpStart ends exactly at the airborne hold pose.
			bWristJumpStartActive = true;
			WristJumpStartAge = 0.f;
			WristAirPoseWeight = 1.f;
		}
		else
		{
			// Walked off a ledge: fade the airborne hold pose in from the rest pose.
			bWristJumpStartActive = false;
			WristAirPoseWeight = 0.f;
		}
	}
	else if (!bWristLocoWasOnGround && bOnGround)
	{
		WristLandAge = 0.f;
	}
	bWristLocoWasOnGround = bOnGround;

	if (bOnGround)
	{
		// Walk/run micro sway synced to gait cadence.
		// Reference anim cycles at 30 fps: RunFwd 22f = 0.733s @ 500 cm/s => 366.7 cm per cycle (2 steps);
		// Sprint 18f = 0.600s @ 900 cm/s => 540 cm per cycle.
		const float GroundSpeed = Movement->Velocity.Size2D();
		static constexpr float SwayMinSpeed = 60.f;
		static constexpr float SwayFullSpeed = 500.f;
		const float TargetWeight = FMath::Clamp((GroundSpeed - SwayMinSpeed) / (SwayFullSpeed - SwayMinSpeed), 0.f, 1.f);
		WristWalkWeight = FMath::FInterpTo(WristWalkWeight, TargetWeight, DeltaSeconds, 10.f);
		if (TargetWeight > 0.f)
		{
			const bool bSprinting = GroundSpeed > 650.f;
			const float StrideCm = bSprinting ? 540.f : 366.667f;
			WristRunPhase = FMath::Fmod(WristRunPhase + (GroundSpeed / StrideCm) * DeltaSeconds, 1.f);
			if (WristRunPhase < 0.f)
			{
				WristRunPhase += 1.f;
			}
			const FGrappleViewmodelOffset Sway = bSprinting
				? GrappleViewmodelMotion::SampleRun(WristRunPhase, true)
				: GrappleViewmodelMotion::SampleRun(WristRunPhase, false);
			static constexpr float SwayScale = 0.16f;
			OutOffset += Sway * (SwayScale * WristWalkWeight);
		}
		else
		{
			WristRunPhase = 0.f;
		}

		if (WristLandAge >= 0.f)
		{
			WristLandAge += DeltaSeconds;
			const float LandT = FMath::Clamp(WristLandAge / 0.16f, 0.f, 1.f);
			const float AirResidual = 1.f - (LandT * LandT * (3.f - 2.f * LandT));
			OutOffset += WristLastAirOffset * AirResidual;
			// Small landing settle dip after impact.
			const float LandDip = EvalRecoilEnvelope(WristLandAge, 0.035f, 0.11f);
			OutOffset.Up -= 1.6f * LandDip;
			OutOffset.Forward -= 0.30f * LandDip;
			OutOffset.Pitch -= 4.0f * LandDip;
			OutOffset.Roll += 0.8f * LandDip;
			if (WristLandAge > 0.45f)
			{
				WristLandAge = -1.f;
				WristLastAirOffset = FGrappleViewmodelOffset();
			}
		}
		else
		{
			WristLastAirOffset = FGrappleViewmodelOffset();
		}
		return;
	}

	if (bFalling)
	{
		WristWalkWeight = FMath::FInterpTo(WristWalkWeight, 0.f, DeltaSeconds, 10.f);
		WristAirTime += DeltaSeconds;
		FGrappleViewmodelOffset AirOffset;
		if (bWristJumpStartActive)
		{
			WristJumpStartAge += DeltaSeconds;
			if (WristJumpStartAge < GrappleViewmodelMotion::JumpStartDuration)
			{
				AirOffset = GrappleViewmodelMotion::SampleJumpStart(WristJumpStartAge);
			}
			else
			{
				bWristJumpStartActive = false;
				WristAirPoseWeight = 1.f;
				WristAirTime = WristJumpStartAge - GrappleViewmodelMotion::JumpStartDuration;
				AirOffset = GrappleViewmodelMotion::SampleAirLoop(WristAirTime / GrappleViewmodelMotion::AirLoopDuration);
			}
		}
		else
		{
			WristAirPoseWeight = FMath::Min(1.f, WristAirPoseWeight + DeltaSeconds / 0.16f);
			AirOffset = GrappleViewmodelMotion::SampleAirLoop(WristAirTime / GrappleViewmodelMotion::AirLoopDuration);
		}
		static constexpr float AirScale = 0.80f;
		const float SmoothedAirWeight = WristAirPoseWeight * WristAirPoseWeight * (3.f - 2.f * WristAirPoseWeight);
		const float AirWeight = AirScale * (bWristJumpStartActive ? 1.f : SmoothedAirWeight);
		AirOffset = AirOffset * AirWeight;
		// Natural falling lag: the hand floats slightly up/forward relative to the camera as downward speed builds.
		const float FallLag = FMath::Clamp((-VelZ - 150.f) / 850.f, 0.f, 1.f) * AirWeight;
		AirOffset.Up += 0.8f * FallLag;
		AirOffset.Forward += 0.25f * FallLag;
		OutOffset = AirOffset;
		WristLastAirOffset = AirOffset;
		return;
	}
}

void AGrapplingHookTool::UpdateWristVisual(float DeltaSeconds)
{
	HideOriginalEquipmentComponents();
	if (!WristVisualRoot)
	{
		return;
	}

	// Re-assert the pose animation on our camera-attached viewmodel copy, keep the original right/left arm chains
	// hidden (legs/feet/body on the original 1P mesh stay visible), and hide the unused left arm on the copy too.
	if (WristArmMesh && WristPoseAnim)
	{
		if (WristSourceArm)
		{
			for (const TCHAR* HiddenBoneName : { TEXT("upperarm_r"), TEXT("upperarm_l") })
			{
				const FName HiddenBone(HiddenBoneName);
				if (!WristSourceArm->IsBoneHiddenByName(HiddenBone))
				{
					WristSourceArm->HideBoneByName(HiddenBone, PBO_None);
					bWristSourceArmBoneHidden = true;
				}
			}
		}
		const FName LeftArmBone(TEXT("upperarm_l"));
		if (!WristArmMesh->IsBoneHiddenByName(LeftArmBone))
		{
			WristArmMesh->HideBoneByName(LeftArmBone, PBO_None);
		}
		UAnimSingleNodeInstance* SNI = WristArmMesh->GetSingleNodeInstance();
		if (WristArmMesh->GetAnimationMode() != EAnimationMode::AnimationSingleNode || !SNI)
		{
			WristArmMesh->PlayAnimation(WristPoseAnim, true);
			SNI = WristArmMesh->GetSingleNodeInstance();
		}
	}

	// Three-petal claw is the actual launched hook: hide the wrist petals while the projectile is out, and show
	// them folded back in the wrist dock when idle.
	const bool bClawDeployed = WristState != EWristGrappleState::Idle;
	WristClawOpenAlpha = 0.f;
	static const float PetalRollDeg[3] = { 0.f, -22.f, 22.f };
	for (int32 Index = 0; Index < WristPetalMeshes.Num() && Index < 3; ++Index)
	{
		if (UStaticMeshComponent* Petal = WristPetalMeshes[Index])
		{
			Petal->SetVisibility(!bClawDeployed, true);
			const FQuat RollQ(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(PetalRollDeg[Index]));
			const FQuat PitchQ(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(3.f));
			Petal->SetRelativeRotation(RollQ * PitchQ);
		}
	}

	// Reel spins with cable payout / retraction; cap angular speed so the spin stays readable.
	if (WristReelMesh)
	{
		if (GrappleProjectile)
		{
			const float Len = FVector::Distance(GrappleProjectile->GetActorLocation(), GetHandLocation());
			if (WristLastCableStraightLength > 0.f && DeltaSeconds > 0.f)
			{
				const float DeltaLen = FMath::Clamp(Len - WristLastCableStraightLength, -1200.f, 1200.f);
				const float LinSpeed = FMath::Abs(DeltaLen) / DeltaSeconds;
				const float RateDegPerSec = FMath::Clamp(LinSpeed * 0.2f, 0.f, 720.f);
				if (DeltaLen > 0.02f)
				{
					WristReelSpinDeg = FMath::Fmod(WristReelSpinDeg + RateDegPerSec * DeltaSeconds, 360.f);
				}
				else if (DeltaLen < -0.02f)
				{
					WristReelSpinDeg = FMath::Fmod(WristReelSpinDeg - RateDegPerSec * DeltaSeconds, 360.f);
				}
			}
			WristLastCableStraightLength = Len;
		}
		else
		{
			WristLastCableStraightLength = 0.f;
		}
		// Reel disc lies on the dorsal panel (+Z axis), so spin around local Z.
		WristReelMesh->SetRelativeRotation(FQuat(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(WristReelSpinDeg)));
	}

	// Hand grip + spring stretch are one bound action: left click clenches the four fingers and stretches the coil
	// spring from its fixed front (fist-side) socket; the rear end and its yellow slider seat slide backward.
	// Releasing left click opens the four fingers and lets the spring/seat return.
	{
		const float GripTarget = bWristGripHeld ? 1.f : 0.f;
		if (DeltaSeconds > 0.f)
		{
			const float GripRate = bWristGripHeld ? (1.f / 0.11f) : (1.f / 0.16f);
			WristGripAlpha = FMath::FInterpConstantTo(WristGripAlpha, GripTarget, DeltaSeconds, GripRate);
		}
		const float SmoothGrip = WristGripAlpha * WristGripAlpha * (3.f - 2.f * WristGripAlpha);
		if (WristArmMesh)
		{
			WristArmMesh->SetGripAlpha(SmoothGrip);
		}
		static constexpr float SpringStretch = 0.17f;
		static constexpr float SpringRestLength = 5.6f;
		if (WristSpringMesh)
		{
			const FVector SpringScale(1.f + SpringStretch * SmoothGrip, 1.f, 1.f);
			if (!WristSpringMesh->GetRelativeScale3D().Equals(SpringScale, 1e-4f))
			{
				WristSpringMesh->SetRelativeScale3D(SpringScale);
			}
		}
		if (WristSpringSeatMesh)
		{
			// Rear spring end moves by -RestLength * (ScaleX - 1); keep the yellow seat/screw/collar attached to it.
			const float SeatX = -SpringRestLength * SpringStretch * SmoothGrip;
			const FVector SeatLoc(SeatX, 0.f, 0.f);
			if (!WristSpringSeatMesh->GetRelativeLocation().Equals(SeatLoc, 1e-3f))
			{
				WristSpringSeatMesh->SetRelativeLocation(SeatLoc);
			}
		}
	}

	// Locomotion (ShockShank/Rebargun reference): run/sprint bob, jump takeoff, airborne/falling hold and landing settle.
	FGrappleViewmodelOffset LocoOffset;
	ComputeWristLocomotion(DeltaSeconds, LocoOffset);

	// Equip gesture (reference: OneHandEquipmentEquip_01): purely cosmetic raise/wrist-twist/settle when switching
	// into the wrist hook from another item or empty hand. Never gates firing; recoil/grip layer on top normally.
	FGrappleViewmodelOffset EquipOffset;
	if (WristEquipAge >= 0.f)
	{
		if (DeltaSeconds > 0.f)
		{
			WristEquipAge += DeltaSeconds;
			if (WristEquipAge >= GrappleViewmodelMotion::EquipDuration)
			{
				WristEquipAge = -1.f;
			}
		}
		if (WristEquipAge >= 0.f)
		{
			EquipOffset = GrappleViewmodelMotion::SampleEquip(WristEquipAge);
		}
	}

	// Recoil (rebar-gun style): firing kicks the wrist viewmodel back/up and punches the camera up with a little
	// random yaw/roll; the hook slamming back into the dock triggers a lighter catch recoil. Both decay smoothly.
	if (DeltaSeconds > 0.f)
	{
		if (WristFireRecoilAge >= 0.f)
		{
			WristFireRecoilAge += DeltaSeconds;
			if (WristFireRecoilAge > 0.035f + 0.085f * 5.5f)
			{
				WristFireRecoilAge = -1.f;
			}
		}
		if (WristCatchRecoilAge >= 0.f)
		{
			WristCatchRecoilAge += DeltaSeconds;
			if (WristCatchRecoilAge > 0.025f + 0.060f * 5.5f)
			{
				WristCatchRecoilAge = -1.f;
			}
		}
	}
	const float FireRecoilK = EvalRecoilEnvelope(WristFireRecoilAge, 0.035f, 0.085f);
	const float CatchRecoilK = EvalRecoilEnvelope(WristCatchRecoilAge, 0.025f, 0.060f);
	const bool bRecoilActive = FireRecoilK > 0.001f || CatchRecoilK > 0.001f;
	const bool bLocoActive = !LocoOffset.IsNearlyZero(0.003f);
	const bool bEquipActive = WristEquipAge >= 0.f;
	const bool bOffsetsActive = WristArmMesh != nullptr && (bRecoilActive || bLocoActive || bEquipActive);
	if (bOffsetsActive || bWristViewmodelOffsetsActive)
	{
		if (WristArmMesh)
		{
			if (bOffsetsActive)
			{
				FQuat TotalRot = FQuat::Identity;
				FVector TotalTrans = FVector::ZeroVector;
				if (bRecoilActive)
				{
					const float BackCm = 2.4f * FireRecoilK + 1.6f * CatchRecoilK;
					const float RightCm = 0.18f * FireRecoilK + 0.10f * CatchRecoilK;
					const float UpCm = 0.35f * FireRecoilK + 0.12f * CatchRecoilK;
					const float PitchUpDeg = 3.2f * FireRecoilK + 1.8f * CatchRecoilK;
					const float YawDeg = WristFireRecoilYaw * FireRecoilK + WristCatchRecoilYaw * CatchRecoilK;
					const float RollDeg = WristFireRecoilRoll * FireRecoilK + WristCatchRecoilRoll * CatchRecoilK;
					TotalRot = FRotator(PitchUpDeg, YawDeg, RollDeg).Quaternion();
					TotalTrans = FVector(-BackCm, RightCm, UpCm);
				}
				if (bLocoActive)
				{
					const FQuat LocoRot = FRotator(LocoOffset.Pitch, LocoOffset.Yaw, LocoOffset.Roll).Quaternion();
					const FVector LocoTrans(LocoOffset.Forward, LocoOffset.Right, LocoOffset.Up);
					TotalTrans = TotalRot.RotateVector(LocoTrans) + TotalTrans;
					TotalRot = TotalRot * LocoRot;
				}
				if (bEquipActive)
				{
					const FQuat EquipRot = FRotator(EquipOffset.Pitch, EquipOffset.Yaw, EquipOffset.Roll).Quaternion();
					const FVector EquipTrans(EquipOffset.Forward, EquipOffset.Right, EquipOffset.Up);
					TotalTrans = TotalRot.RotateVector(EquipTrans) + TotalTrans;
					TotalRot = TotalRot * EquipRot;
				}
				const FQuat NewRot = TotalRot * WristViewmodelBaseRot.Quaternion();
				const FVector NewLoc = TotalRot.RotateVector(WristViewmodelBaseLoc - WristViewmodelWristCamRel) + WristViewmodelWristCamRel + TotalTrans;
				WristArmMesh->SetRelativeLocationAndRotation(NewLoc, NewRot);
			}
			else
			{
				WristArmMesh->SetRelativeLocationAndRotation(WristViewmodelBaseLoc, WristViewmodelBaseRot);
			}
		}
		bWristViewmodelOffsetsActive = bOffsetsActive;
	}
}

void AGrapplingHookTool::AddEquipmentActionBindings()
{
	Super::AddEquipmentActionBindings();

	if (!bInputsBound)
	{
		if (const AFGCharacterPlayer* Player = GetInstigatorCharacter())
		{
			if (AFGPlayerController* Controller = Player->GetFGPlayerController())
			{
				auto BindAction = [this, Controller](UInputAction* Action, ETriggerEvent Event, FName FuncName)
				{
					if (!Action)
					{
						return;
					}
					FFGRuntimeInputActionDelegate Delegate;
					Delegate.BindUFunction(this, FuncName);
					Controller->BindToAction(Action, Event, Delegate);
				};
				BindAction(PrimaryFireAction, ETriggerEvent::Started, TEXT("HandleInput_PrimaryFire"));
				BindAction(PrimaryFireAction, ETriggerEvent::Completed, TEXT("HandleInput_PrimaryFireReleased"));
				BindAction(PrimaryFireAction, ETriggerEvent::Canceled, TEXT("HandleInput_PrimaryFireReleased"));
				bInputsBound = true;
			}
		}
	}
}

void AGrapplingHookTool::RetractGrapple()
{
	FVector ReleaseVelocity = FVector::ZeroVector;
	if (const AFGCharacterPlayer* Player = GetInstigatorCharacter())
	{
		if (const UFGCharacterMovementComponent* Movement = Player->GetFGMovementComponent())
		{
			ReleaseVelocity = Movement->Velocity;
		}
	}

	const bool bWasActive = bLocalProjectileActive || GrappleProjectile != nullptr;

	DestroyProjectile();
	SetClientAuthoritativeMovement(false);

	bLocalProjectileActive = false;
	bLocalAttached = false;
	bAnchorIsDynamic = false;
	LocalDesiredCableLength = 0.f;
	LocalAnchorLocation = FVector::ZeroVector;
	LocalAnchorRotation = FRotator::ZeroRotator;
	LocalFlightTime = 0.f;
	ReassertOwnerState();

	if (bWasActive)
	{
		OnDesiredCableLengthChanged(0.f);
	}

	if (!HasAuthority())
	{
		if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetInstigatorController()))
		{
			if (UGrapplingHookRCO* RCO = Controller->GetRemoteCallObjectOfClass<UGrapplingHookRCO>())
			{
				RCO->ServerReportGrappleRetracted(this, ReleaseVelocity);
			}
		}
	}

	if (!bRetracted)
	{
		bRetracted = true;
		StopWristRetractSound();
		OnGrappleStartedRetracting();
		OnGrappleFinishedRetracting();
	}
}

void AGrapplingHookTool::ClientTickGrapple(const float DeltaSeconds)
{
	ReassertOwnerState();

	ConfigSnapCheckAccumulator += DeltaSeconds;
	if (ConfigSnapCheckAccumulator >= 5.0f)
	{
		ConfigSnapCheckAccumulator = 0.f;
		if (ReconcileResearchSnap())
		{
			PushConfigToServer();
		}
	}

	if (bReelInputThisFrame)
	{
		ReelHoldSeconds += DeltaSeconds;
		if (!bReelHoldCounted && ReelHoldSeconds > 0.7f)
		{
			bReelHoldCounted = true;
			RegisterReelSuccess();
		}
	}
	else
	{
		ReelHoldSeconds = 0.f;
		bReelHoldCounted = false;
	}
	bReelInputThisFrame = false;

	if (bExtendInputThisFrame)
	{
		ExtendHoldSeconds += DeltaSeconds;
		if (!bExtendHoldCounted && ExtendHoldSeconds > 0.7f)
		{
			bExtendHoldCounted = true;
			RegisterReelOutSuccess();
		}
	}
	else
	{
		ExtendHoldSeconds = 0.f;
		bExtendHoldCounted = false;
	}
	bExtendInputThisFrame = false;

	if (bGrappleAttached && !bWasAttachedForHint)
	{
		if (ControlsHintWidget && ShouldShowControlsHint())
		{
			bControlsHintVisible = true;
			ControlsHintWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			ControlsHintWidget->PlayShow();
		}
	}
	else if (!bGrappleAttached && bWasAttachedForHint && bControlsHintVisible && ControlsHintWidget)
	{
		bControlsHintVisible = false;
		ControlsHintWidget->PlayHide();
	}
	bWasAttachedForHint = bGrappleAttached;

	if (GrappleProjectile && !bLocalAttached)
	{
		LocalFlightTime += DeltaSeconds;
		const float FlightDistance = GetDistanceToGrappleForcePoint();
		if (FlightDistance > GetMaxCableLength() || LocalFlightTime > 6.f)
		{
			RetractGrapple();
		}
	}

	if (bLocalAttached)
	{
		if (bAnchorIsDynamic && GrappleProjectile)
		{
			LocalAnchorLocation = GrappleProjectile->GetActorLocation();
			GrappleForcePointLocation = LocalAnchorLocation;
		}

		if (GetDistanceToGrappleForcePoint() - LocalDesiredCableLength >= GetTearingDistance())
		{
			RetractGrapple();
		}
		else
		{
			TickTensionForce(DeltaSeconds);

			if (!HasAuthority())
			{
				const AFGCharacterPlayer* VelocityChar = GetInstigatorCharacter();
				const UFGCharacterMovementComponent* VelocityMove = VelocityChar ? VelocityChar->GetFGMovementComponent() : nullptr;
				AFGPlayerController* VelocityController = Cast<AFGPlayerController>(GetInstigatorController());
				UGrapplingHookRCO* VelocityRCO = VelocityController ? VelocityController->GetRemoteCallObjectOfClass<UGrapplingHookRCO>() : nullptr;
				if (VelocityMove && VelocityRCO)
				{
					VelocityRCO->ServerReportGrappleVelocity(this, VelocityMove->Velocity);
				}
			}

			if (!FMath::IsNearlyZero(DesiredCableLengthControlQuery))
			{
				float TargetLength = LocalDesiredCableLength + DesiredCableLengthControlQuery * DeltaSeconds;
				if (DesiredCableLengthControlQuery < 0)
				{
					TargetLength = FMath::Min(LocalDesiredCableLength,
						FMath::Max(GetDistanceToGrappleForcePoint() - 600.f, TargetLength));
				}
				else
				{
					TargetLength = FMath::Min(GetMaxCableLength(), TargetLength);
				}
				LocalDesiredCableLength = TargetLength;
				DesiredCableLength = TargetLength;
				DesiredCableLengthControlQuery = 0;
				OnDesiredCableLengthChanged(GetMaxCableLength() > 0 ? LocalDesiredCableLength / GetMaxCableLength() : 0.f);

				if (!HasAuthority())
				{
					if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetInstigatorController()))
					{
						if (UGrapplingHookRCO* RCO = Controller->GetRemoteCallObjectOfClass<UGrapplingHookRCO>())
						{
							RCO->ServerSetDesiredCableLength(this, LocalDesiredCableLength);
						}
					}
				}
			}
		}
	}

	UpdateCableVisual();
}

void AGrapplingHookTool::SetClientAuthoritativeMovement(const bool bEnable)
{
	if (!HasAuthority() || IsLocalInstigator())
	{
		return;
	}
	if (const AFGCharacterPlayer* Player = GetInstigatorCharacter())
	{
		if (UFGCharacterMovementComponent* Movement = Player->GetFGMovementComponent())
		{
			Movement->bIgnoreClientMovementErrorChecksAndCorrection = bEnable;
			Movement->bServerAcceptClientAuthoritativePosition = bEnable;
		}
	}
}

void AGrapplingHookTool::ApplyReleaseVelocity(const FVector& ReleaseVelocity)
{
	if (!HasAuthority() || IsLocalInstigator())
	{
		return;
	}
	if (const AFGCharacterPlayer* Player = GetInstigatorCharacter())
	{
		if (UFGCharacterMovementComponent* Movement = Player->GetFGMovementComponent())
		{
			Movement->Velocity = ReleaseVelocity;
		}
	}
}

bool AGrapplingHookTool::CanUseGrapple() const
{
	const AFGCharacterPlayer* Player = GetInstigatorCharacter();
	if (!Player || bOwnerDead)
	{
		return false;
	}
	if (Player->IsBuildGunEquipped() || Player->IsDrivingVehicle())
	{
		return false;
	}
	const UFGCharacterMovementComponent* Movement = Player->GetFGMovementComponent();
	if (!Movement || Movement->IsInHyperPipe() || Movement->IsOnZipline())
	{
		return false;
	}
	return true;
}

FVector AGrapplingHookTool::GetAimOrigin() const
{
	if (const AFGCharacterPlayer* Player = GetInstigatorCharacter())
	{
		const FVector ViewLoc = Player->GetPawnViewLocation();
		const FVector ShootSrc = GetShootingSourceLocation();
		if (!ShootSrc.IsNearlyZero() && FVector::DistSquared(ShootSrc, ViewLoc) < 300.f * 300.f)
		{
			return ShootSrc;
		}
		return ViewLoc;
	}
	return GetActorLocation();
}

FVector AGrapplingHookTool::GetHandLocation() const
{
	if (const USceneComponent* AttachComp = GetLocalCableAttachComponent())
	{
		return AttachComp->GetComponentLocation();
	}
	if (const AFGCharacterPlayer* Player = GetInstigatorCharacter())
	{
		return Player->GetActorLocation();
	}
	return GetActorLocation();
}

FVector AGrapplingHookTool::GetAnchorWorldLocation() const
{
	if (WristAnchorComponent.IsValid())
	{
		return WristAnchorComponent->GetComponentTransform().TransformPosition(WristAnchorLocalLocation);
	}
	return LocalAnchorLocation;
}

void AGrapplingHookTool::StopPull(bool bZeroVelocity)
{
	AFGCharacterPlayer* Player = GetInstigatorCharacter();
	UFGCharacterMovementComponent* Movement = Player ? Player->GetFGMovementComponent() : nullptr;
	if (Movement)
	{
		if (bWristPullOverrides)
		{
			Movement->AirControl = WristSavedAirControl;
			Movement->GravityScale = WristSavedGravityScale;
		}
		if (bZeroVelocity)
		{
			Movement->Velocity = FVector::ZeroVector;
		}
	}
	bWristPullOverrides = false;
	bLocalAttached = false;
	bGrappleAttached = false;
	WristAnchorComponent = nullptr;
}

void AGrapplingHookTool::BeginRetract(bool bFromAnchor)
{
	if (WristState == EWristGrappleState::Pulling || WristState == EWristGrappleState::Arrived)
	{
		StopPull(false);
	}
	if (GrappleProjectile)
	{
		if (GrappleProjectile->ProjectileMovement)
		{
			GrappleProjectile->ProjectileMovement->StopMovementImmediately();
			GrappleProjectile->ProjectileMovement->Deactivate();
		}
		if (GrappleProjectile->CollisionComponent)
		{
			GrappleProjectile->CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		// Compute retract speed once from the current hook-to-hand distance:
		// <= 50 m stays 100 m/s (actual length), > 50 m scales up so the trip takes at most 0.5 s.
		const float RetractDistance = FVector::Distance(GrappleProjectile->GetActorLocation(), GetHandLocation());
		WristRetractSpeedCurrent = RetractDistance > WristRetractDistanceCap
			? RetractDistance * (WristRetractSpeed / WristRetractDistanceCap)
			: WristRetractSpeed;
	}
	else
	{
		WristRetractSpeedCurrent = WristRetractSpeed;
	}
	WristState = EWristGrappleState::Retracting;
	bLocalAttached = false;
	bGrappleAttached = false;
	StartWristRetractSound();
	OnGrappleStartedRetracting();
}

void AGrapplingHookTool::StartWristRetractSound()
{
	if (!WristRetractSound || !IsLocalInstigator())
	{
		return;
	}
	if (WristRetractAudio && WristRetractAudio->IsPlaying())
	{
		return;
	}
	StopWristRetractSound();
	// Long varied looping reel wave (bLooping=true on S_GrapplingHook_Retract, 8 slightly different cycles);
	// randomize pitch a little per pull so separate pulls do not sound identical either.
	const float RetractPitch = FMath::FRandRange(0.97f, 1.03f);
	WristRetractAudio = UGameplayStatics::SpawnSound2D(this, WristRetractSound, 0.38f * GetGrappleAudioMasterScale(), RetractPitch, 0.f, nullptr, false, true);
}

void AGrapplingHookTool::StopWristRetractSound()
{
	if (WristRetractAudio)
	{
		WristRetractAudio->Stop();
		WristRetractAudio = nullptr;
	}
}

void AGrapplingHookTool::AbortActiveGrapple()
{
	if (WristState == EWristGrappleState::Pulling || WristState == EWristGrappleState::Arrived)
	{
		StopPull(false);
	}
	const bool bHadProjectile = GrappleProjectile != nullptr;
	StopWristRetractSound();
	DestroyProjectile();
	WristState = EWristGrappleState::Idle;
	bWristGripHeld = false;
	bWristPullOverrides = false;
	WristAnchorComponent = nullptr;
	bLocalProjectileActive = false;
	bLocalAttached = false;
	LocalAnchorLocation = FVector::ZeroVector;
	LocalDesiredCableLength = 0.f;
	ReassertOwnerState();
	if (bHadProjectile)
	{
		OnGrappleFinishedRetracting();
	}
}

void AGrapplingHookTool::HandleInput_PrimaryFire()
{
	bWristPrimaryHeld = true;
	if (WristState != EWristGrappleState::Idle || !CanUseGrapple())
	{
		return;
	}
	const AFGCharacterPlayer* Player = GetInstigatorCharacter();
	if (!Player)
	{
		return;
	}

	const FVector AimDirection = Player->GetBaseAimRotation().Vector();
	// Do not inherit character velocity: straight, fixed initial speed.
	const FVector FireVelocity = AimDirection * WristFireSpeed;
	const FVector FireLocation = (IsLocalInstigator() && WristMuzzle)
		? (WristMuzzle->GetComponentLocation() + AimDirection * 2.f)
		: (GetAimOrigin() + AimDirection * 30.f);

	WristState = EWristGrappleState::Flying;
	WristFireOrigin = FireLocation;
	WristFlightTime = 0.f;
	WristCableSwayPhase = 0.f;
	bWristOutboundBoosted = false;
	WristAnchorComponent = nullptr;

	bRetracted = false;
	bLocalProjectileActive = true;
	bLocalAttached = false;
	LocalAnchorLocation = FVector::ZeroVector;
	LocalAnchorRotation = FRotator::ZeroRotator;
	LocalDesiredCableLength = 0.f;
	LocalFireLocation = FireLocation;
	LocalFireVelocity = FireVelocity;
	LocalFlightTime = 0.f;
	ReassertOwnerState();

	SpawnSimulatedProjectile(FireLocation, FireVelocity);
	if (!GrappleProjectile)
	{
		WristState = EWristGrappleState::Idle;
		bWristGripHeld = false;
		return;
	}
	bWristGripHeld = true;
	TriggerWristRecoil(false);
	if (IsLocalInstigator())
	{
		// Raw Wwise event Play_T_RebarGun_Fire is -5 dB (random container) -4 dB (actor-mixer) -0.48 dB (RTPC) = -9.48 dB.
		// Raw wem peak 1.0 vs our 0.99 wav => 10^(-9.48/20) / 0.99 ~= 0.34; use 0.336 and fold in master volume.
		USoundBase* FireToPlay = (WristFireSoundAlt && (!WristFireSound || FMath::RandBool())) ? WristFireSoundAlt.Get() : WristFireSound.Get();
		if (FireToPlay)
		{
			UGameplayStatics::PlaySound2D(this, FireToPlay, 0.336f * GetGrappleAudioMasterScale(), 1.f, 0.f, nullptr, nullptr, false);
		}
	}
	OnGrappleFired();
}

void AGrapplingHookTool::HandleInput_PrimaryFireReleased()
{
	bWristPrimaryHeld = false;
	bWristGripHeld = false;
	if (WristState == EWristGrappleState::Flying)
	{
		BeginRetract(false);
	}
	else if (WristState == EWristGrappleState::Pulling || WristState == EWristGrappleState::Arrived)
	{
		// Release: detach immediately, keep current velocity.
		BeginRetract(true);
	}
}

void AGrapplingHookTool::EnsureVanillaCrosshairHidden()
{
	if (!IsLocalInstigator())
	{
		return;
	}
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetInstigatorController());
	AFGHUD* HUD = Controller ? Cast<AFGHUD>(Controller->GetHUD()) : nullptr;
	if (!HUD)
	{
		return;
	}
	if (AFGHUD* OldHUD = HiddenVanillaCrosshairHUD.Get())
	{
		if (OldHUD == HUD)
		{
			return;
		}
		OldHUD->SetForceHideCrossHair(false);
	}
	HiddenVanillaCrosshairHUD = HUD;
	HUD->SetForceHideCrossHair(true);
}

void AGrapplingHookTool::RestoreVanillaCrosshair()
{
	if (AFGHUD* HUD = HiddenVanillaCrosshairHUD.Get())
	{
		HUD->SetForceHideCrossHair(false);
	}
	HiddenVanillaCrosshairHUD.Reset();
}

void AGrapplingHookTool::ApplyCrosshairVisual(const bool bCanHit)
{
	if (!CrosshairHighlightWidget)
	{
		return;
	}
	// Crosshair stays on screen the whole time the grapple is equipped.
	CrosshairHighlightWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (CrosshairImage)
	{
		UTexture2D* DesiredTexture = bCanHit ? CrosshairHitTexture : CrosshairNormalTexture;
		if (!DesiredTexture)
		{
			DesiredTexture = CrosshairNormalTexture;
		}
		// Compare against the brush's actual resource every frame so the widget can never get stuck on the hit texture.
		if (DesiredTexture && CrosshairImage->GetBrush().GetResourceObject() != DesiredTexture)
		{
			CrosshairImage->SetBrushFromTexture(DesiredTexture, false);
		}
		// The stock WBP has a blue brush tint; force pure white so texture colors stay accurate.
		CrosshairImage->SetBrushTintColor(FSlateColor(FLinearColor::White));
		CrosshairImage->SetColorAndOpacity(FLinearColor::White);
	}
}

void AGrapplingHookTool::TickCrosshair()
{
	if (!CrosshairHighlightWidget)
	{
		return;
	}
	EnsureVanillaCrosshairHidden();
	bool bCanHit = false;
	const AFGCharacterPlayer* Player = GetInstigatorCharacter();
	const UWorld* World = GetWorld();
	if (Player && World && GrappleProjectileClass)
	{
		// Same detection as the original mod (Projectile profile trace from the shooting source along aim,
		// length = GetMaxCableLength()), evaluated every frame; only the detection result drives the orange state.
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(Player);
		QueryParams.AddIgnoredActor(this);
		if (GrappleProjectile)
		{
			QueryParams.AddIgnoredActor(GrappleProjectile);
		}
		const FVector Start = GetShootingSourceLocation();
		const FVector End = Start + Player->GetBaseAimRotation().Vector() * GetMaxCableLength();
		FHitResult Hit;
		if (World->LineTraceSingleByProfile(Hit, Start, End, "Projectile", QueryParams))
		{
			const AActor* HitActor = Hit.GetActor();
			bCanHit = HitActor != nullptr && !HitActor->IsA(APawn::StaticClass());
		}
	}
	ApplyCrosshairVisual(bCanHit);
}

void AGrapplingHookTool::TickWristGrapple(float DeltaSeconds)
{
	AFGCharacterPlayer* Player = GetInstigatorCharacter();
	if (!Player)
	{
		return;
	}
	UFGCharacterMovementComponent* Movement = Player->GetFGMovementComponent();

	switch (WristState)
	{
	case EWristGrappleState::Idle:
		break;

	case EWristGrappleState::Flying:
	{
		if (!GrappleProjectile)
		{
			WristState = EWristGrappleState::Idle;
			break;
		}
		WristFlightTime += DeltaSeconds;
		const float Traveled = FVector::Dist(GrappleProjectile->GetActorLocation(), WristFireOrigin);
		if (!bWristOutboundBoosted && Traveled >= WristFireBoostDistance && GrappleProjectile->ProjectileMovement)
		{
			// First 50 m at 100 m/s, then speed up to 200 m/s so a 100 m shot does not take too long.
			bWristOutboundBoosted = true;
			const FVector FireDir = LocalFireVelocity.GetSafeNormal();
			if (!FireDir.IsNearlyZero())
			{
				GrappleProjectile->ProjectileMovement->Velocity = FireDir * WristFireBoostSpeed;
			}
		}
		// 100 m with 50 m at 100 m/s + 50 m at 200 m/s = 0.75 s.
		const float MaxFlightTime = (WristFireBoostDistance / WristFireSpeed)
			+ ((WristMaxRange - WristFireBoostDistance) / WristFireBoostSpeed) + 0.15f;
		if (Traveled >= WristMaxRange || WristFlightTime > MaxFlightTime)
		{
			BeginRetract(false);
		}
		break;
	}

	case EWristGrappleState::Pulling:
	{
		if (!GrappleProjectile || !Movement || !CanUseGrapple())
		{
			BeginRetract(false);
			break;
		}
		const FVector AnchorLoc = GetAnchorWorldLocation();
		LocalAnchorLocation = AnchorLoc;
		GrappleForcePointLocation = AnchorLoc;
		GrappleProjectile->SetActorLocation(AnchorLoc);

		const FVector PlayerLoc = Player->GetActorLocation();
		const FVector ToAnchor = AnchorLoc - PlayerLoc;
		const float Dist = ToAnchor.Size();
		if (Dist <= WristArriveDistance)
		{
			// Arrived: stay hanging at the anchor while fire is held (no gravity, zero velocity).
			// Restoring gravity and retracting happen only when the fire button is released.
			Movement->AirControl = 0.f;
			Movement->GravityScale = 0.f;
			if (Movement->MovementMode != MOVE_Falling)
			{
				Movement->SetMovementMode(MOVE_Falling);
			}
			Movement->Velocity = FVector::ZeroVector;
			WristState = EWristGrappleState::Arrived;
			// Reached the anchor while still holding fire: the rope is no longer reeling in.
			StopWristRetractSound();
			break;
		}
		const FVector Dir = ToAnchor / FMath::Max(Dist, KINDA_SMALL_NUMBER);
		if (Movement->MovementMode != MOVE_Falling)
		{
			Movement->SetMovementMode(MOVE_Falling);
		}
		Movement->Velocity = Dir * WristPullSpeed;
		break;
	}

	case EWristGrappleState::Arrived:
	{
		if (!GrappleProjectile || !CanUseGrapple())
		{
			BeginRetract(false);
			break;
		}
		const FVector AnchorLoc = GetAnchorWorldLocation();
		LocalAnchorLocation = AnchorLoc;
		GrappleForcePointLocation = AnchorLoc;
		GrappleProjectile->SetActorLocation(AnchorLoc);
		if (Movement)
		{
			Movement->AirControl = 0.f;
			Movement->GravityScale = 0.f;
			if (Movement->MovementMode != MOVE_Falling)
			{
				Movement->SetMovementMode(MOVE_Falling);
			}
			Movement->Velocity = FVector::ZeroVector;
		}
		break;
	}

	case EWristGrappleState::Retracting:
	{
		if (!GrappleProjectile)
		{
			WristState = EWristGrappleState::Idle;
			break;
		}
		const FVector Cur = GrappleProjectile->GetActorLocation();
		const FVector HandLoc = GetHandLocation();
		const FVector ToHand = HandLoc - Cur;
		const float Dist = ToHand.Size();
		const float Step = WristRetractSpeedCurrent * DeltaSeconds;
		if (Dist <= Step || Dist <= WristRetractDoneDistance)
		{
			DestroyProjectile();
			WristState = EWristGrappleState::Idle;
			bLocalProjectileActive = false;
			bLocalAttached = false;
			LocalAnchorLocation = FVector::ZeroVector;
			LocalDesiredCableLength = 0.f;
			ReassertOwnerState();
			TriggerWristRecoil(true);
			StopWristRetractSound();
			if (WristResetPingSound)
			{
				UGameplayStatics::PlaySound2D(this, WristResetPingSound, 0.274f * GetGrappleAudioMasterScale(), 1.f, 0.f, nullptr, nullptr, false);
			}
			OnGrappleFinishedRetracting();
			break;
		}
		GrappleProjectile->SetActorLocationAndRotation(Cur + (ToHand / Dist) * Step, ToHand.Rotation());
		break;
	}
	}

	TickCrosshair();
}

void AGrapplingHookTool::HandleInput_RetractCable()
{
	if (!bGrappleAttached)
	{
		return;
	}

	bReelInputThisFrame = true;
	DesiredCableLengthControlQuery -= GetCableLengthControlStep();
}

void AGrapplingHookTool::HandleInput_ExtendCable()
{
	if (!bGrappleAttached)
	{
		return;
	}

	bExtendInputThisFrame = true;
	DesiredCableLengthControlQuery += GetCableLengthControlStep();
}

void AGrapplingHookTool::TickTensionForce(const float DeltaSeconds)
{
	if (!bGrappleAttached)
	{
		return;
	}
	if (DesiredCableLength <= KINDA_SMALL_NUMBER || GrappleForcePointLocation.IsNearlyZero())
	{
		return;
	}

	const AFGCharacterPlayer* ToolOwner = GetInstigatorCharacter();
	if (!ToolOwner)
	{
		return;
	}
	UFGCharacterMovementComponent* Movement = ToolOwner->GetFGMovementComponent();
	if (!Movement)
	{
		return;
	}

	const float ActualCurrentCableLength = GetDistanceToGrappleForcePoint();
	const FVector TensionForceDirection = (GetGrappleForcePoint() - ToolOwner->GetActorLocation()).GetSafeNormal();

	if (ActualCurrentCableLength >= DesiredCableLength)
	{
		const FVector TensionForce = (-Movement->GetVelocity()).ProjectOnTo(TensionForceDirection);

		FVector TensionDelta = FVector::ZeroVector;

		if (FMath::IsNearlyEqual(FVector::DotProduct(TensionForceDirection, TensionForce.GetSafeNormal()), 1.0f, 1e-06))
		{
			const float TimeMultiplier = Movement->MovementMode == MOVE_Walking ? 1 : DeltaSeconds*3;
			TensionDelta += TensionForce * TimeMultiplier;
		}

		if (ActualCurrentCableLength > DesiredCableLength)
		{
			const float ExcessDistance = FMath::Min(ActualCurrentCableLength - DesiredCableLength, GetTearingDistance());
			TensionDelta += TensionForceDirection * ExcessDistance * DeltaSeconds * 10;
		}

		const float NetworkCompensation = HasAuthority() ? 1.f : ClientTensionCompensation;
		Movement->Velocity += TensionDelta * NetworkCompensation;

		if (Movement->MovementMode == MOVE_Walking)
		{
			const float Dot = FMath::Clamp(FVector::DotProduct(Movement->CurrentFloor.HitResult.Normal, TensionForceDirection), -1.0f, 1.0f);
			if (FMath::Acos(Dot) < (PI/4 - PI/64))
			{
				Movement->MovementMode = MOVE_Falling;
				Movement->CurrentFloor.Clear();
			}
		}
	}
}

void AGrapplingHookTool::OnGrappleHitSurface(const FHitResult& HitResult)
{
	if (WristState != EWristGrappleState::Flying || !GrappleProjectile)
	{
		return;
	}

	const AActor* HitActor = HitResult.GetActor();
	if (!HitActor || HitActor->IsA(APawn::StaticClass()) || HitActor == GetInstigatorCharacter())
	{
		return;
	}

	UPrimitiveComponent* HitComponent = HitResult.GetComponent();
	const FVector AnchorLoc = HitResult.Location;
	LocalAnchorLocation = AnchorLoc;
	GrappleForcePointLocation = AnchorLoc;
	LocalAnchorRotation = GrappleProjectile->GetActorRotation();
	GrappleForcePointRotation = LocalAnchorRotation;
	WristAnchorComponent = HitComponent;
	WristAnchorLocalLocation = HitComponent
		? HitComponent->GetComponentTransform().InverseTransformPosition(AnchorLoc)
		: AnchorLoc;
	bLocalAttached = true;
	bGrappleAttached = true;
	LocalDesiredCableLength = 0.f;
	LocalFlightTime = 0.f;

	// Freeze the projectile at the anchor. If the anchor component moves, we follow it in Tick.
	GrappleProjectile->AttachToAnchor(AnchorLoc, LocalAnchorRotation, nullptr, NAME_None);
	bLocalProjectileActive = true;
	WristState = EWristGrappleState::Pulling;
	// Hook latched and the cable is reeling the player in: run the looping retract/reel sound.
	StartWristRetractSound();

	if (AFGCharacterPlayer* Player = GetInstigatorCharacter())
	{
		if (UFGCharacterMovementComponent* Movement = Player->GetFGMovementComponent())
		{
			WristSavedAirControl = Movement->AirControl;
			WristSavedGravityScale = Movement->GravityScale;
			bWristPullOverrides = true;
			Movement->AirControl = 0.f;
			Movement->GravityScale = 0.f;
			Movement->SetMovementMode(MOVE_Falling);
			Movement->Velocity = (AnchorLoc - Player->GetActorLocation()).GetSafeNormal() * WristPullSpeed;
		}
	}

	ReassertOwnerState();
	OnGrappleAttached();
}

float AGrapplingHookTool::GetDistanceToGrappleForcePoint() const
{
	const AFGCharacterPlayer* ToolOwner = GetInstigatorCharacter();
	if (!ToolOwner)
	{
		return 0;
	}
	if (!bGrappleAttached && !GrappleProjectile)
	{
		return 0;
	}

	// TODO: Implement support for cable turns
	return FVector::Distance(ToolOwner->GetActorLocation(), GetGrappleForcePoint());
}

FVector AGrapplingHookTool::GetGrappleForcePoint() const
{
	if (bGrappleAttached && !GrappleForcePointLocation.IsNearlyZero())
	{
		return GrappleForcePointLocation;
	}

	// TODO: Implement support for cable turns
	if (GrappleProjectile)
	{
		return GrappleProjectile->GetActorLocation();
	}

	if (RootComponent)
	{
		return RootComponent->GetComponentLocation();
	}
	return GetActorLocation();
}

float AGrapplingHookTool::GetDesiredCableLengthQueries() const
{
	return DesiredCableLengthControlQuery;
}

float AGrapplingHookTool::GetCableLengthControlStep() const
{
	const float Maximum = (!HasAuthority() && ReplicatedReelSpeedMax > 0.f)
		? ReplicatedReelSpeedMax
		: UpgradesSpeed.GetMaximumValue(this);
	return FMath::Lerp(UpgradesSpeed.BaseValue, Maximum, FMath::Clamp(UpgradesSpeed.ConfigRatio, 0.f, 1.f));
}

float AGrapplingHookTool::GetMaxCableLength() const
{
	return WristMaxRange;
}

float AGrapplingHookTool::GetTearingDistance() const
{
	return UpgradesDurability.GetActiveValue(this);
}

float AGrapplingHookTool::GetInitialHookVelocity() const
{
	return WristFireSpeed;
}

void AGrapplingHookTool::SetGrappleConfig(float NewReelSpeedRatio, float NewMaxCableLengthRatio, float NewEjectionSpeedRatio)
{
	UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();

	Config->ReelSpeedRatio = FMath::Clamp(NewReelSpeedRatio, 0.f, 1.f);
	Config->MaxCableLengthRatio = FMath::Clamp(NewMaxCableLengthRatio, 0.f, 1.f);
	Config->EjectionSpeedRatio = FMath::Clamp(NewEjectionSpeedRatio, 0.f, 1.f);

	Config->ReelSpeedMaxSeen = UpgradesSpeed.GetMaximumValue(this);
	Config->MaxCableLengthMaxSeen = UpgradesLength.GetMaximumValue(this);
	Config->EjectionSpeedMaxSeen = UpgradesPower.GetMaximumValue(this);

	Config->Persist();
	ApplyConfigRatios();
	PushConfigToServer();
}

void AGrapplingHookTool::RefreshGrappleConfig()
{
	ReconcileResearchSnap();
	ApplyConfigRatios();
	PushConfigToServer();
}

void AGrapplingHookTool::PushConfigToServer()
{
	if (HasAuthority())
	{
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetInstigatorController()))
	{
		if (UGrapplingHookRCO* RCO = Controller->GetRemoteCallObjectOfClass<UGrapplingHookRCO>())
		{
			RCO->ServerSetGrappleConfig(this, UpgradesSpeed.ConfigRatio, UpgradesLength.ConfigRatio, UpgradesPower.ConfigRatio);
		}
	}
}

bool AGrapplingHookTool::ReconcileResearchSnap()
{
	UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();
	bool bChanged = false;

	auto Snap = [this, &bChanged](const FGrapplingHookUpgradesChain& Chain, float& Ratio, float& MaxSeen)
	{
		const float CurrentMax = Chain.GetMaximumValue(this);
		if (CurrentMax > MaxSeen + KINDA_SMALL_NUMBER)
		{
			Ratio = 1.f;
			MaxSeen = CurrentMax;
			bChanged = true;
		}
	};

	Snap(UpgradesSpeed, Config->ReelSpeedRatio, Config->ReelSpeedMaxSeen);
	Snap(UpgradesLength, Config->MaxCableLengthRatio, Config->MaxCableLengthMaxSeen);
	Snap(UpgradesPower, Config->EjectionSpeedRatio, Config->EjectionSpeedMaxSeen);

	if (bChanged)
	{
		Config->Persist();
		ApplyConfigRatios();
	}

	return bChanged;
}

void AGrapplingHookTool::ApplyConfigRatios()
{
	const UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();
	UpgradesSpeed.ConfigRatio = FMath::Clamp(Config->ReelSpeedRatio, 0.f, 1.f);
	UpgradesLength.ConfigRatio = FMath::Clamp(Config->MaxCableLengthRatio, 0.f, 1.f);
	UpgradesPower.ConfigRatio = FMath::Clamp(Config->EjectionSpeedRatio, 0.f, 1.f);
}

bool AGrapplingHookTool::ShouldShowControlsHint() const
{
	const UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();
	return Config->ControlsHintReelSuccesses < UGrappleLocalConfig::ControlsHintReelInTarget
		|| Config->ControlsHintReelOutSuccesses < UGrappleLocalConfig::ControlsHintReelOutTarget;
}

void AGrapplingHookTool::RegisterReelSuccess()
{
	UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();
	if (Config->ControlsHintReelSuccesses < UGrappleLocalConfig::ControlsHintReelInTarget)
	{
		Config->ControlsHintReelSuccesses++;
		Config->Persist();
		if (ControlsHintWidget)
		{
			ControlsHintWidget->NotifyTutorialProgress();
		}
	}
}

void AGrapplingHookTool::RegisterReelOutSuccess()
{
	UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();
	if (Config->ControlsHintReelOutSuccesses < UGrappleLocalConfig::ControlsHintReelOutTarget)
	{
		Config->ControlsHintReelOutSuccesses++;
		Config->Persist();
		if (ControlsHintWidget)
		{
			ControlsHintWidget->NotifyTutorialProgress();
		}
	}
}

void AGrapplingHookTool::ReconcileControlsHintMemory()
{
	UGrappleLocalConfig* Config = UGrappleLocalConfig::Get();
	const FDateTime Now = FDateTime::UtcNow();
	if (Config->ControlsHintLastPlayUtcTicks > 0)
	{
		const FDateTime LastPlay = FDateTime(Config->ControlsHintLastPlayUtcTicks);
		if (Now - LastPlay > FTimespan::FromDays(30.0))
		{
			Config->ControlsHintReelSuccesses = 0;
			Config->ControlsHintReelOutSuccesses = 0;
		}
	}
	Config->ControlsHintLastPlayUtcTicks = Now.GetTicks();
	Config->Persist();
}

USceneComponent* AGrapplingHookTool::GetLocalCableAttachComponent() const
{
	// Bypass the BlueprintNativeEvent: the equipment BP overrides GetCableAttachComponent and returns its hidden
	// ToolMesh, which would attach the rope to the old gun instead of our camera-viewmodel wrist claw mouth.
	if (IsLocalInstigator() && WristMuzzle)
	{
		return WristMuzzle;
	}
	return RootComponent;
}

USceneComponent* AGrapplingHookTool::GetCableAttachComponent_Implementation() const
{
	return GetLocalCableAttachComponent();
}

void AGrapplingHookTool::SetInputContextRegistered(AFGPlayerController* Controller, const bool bRegistered)
{
	if (!Controller)
	{
		return;
	}
	Controller->SetMappingContextBoundWithHandle(GrappleInputContextHandle, GrappleInputContext, bRegistered);
}

void AGrapplingHookTool::SpawnSimulatedProjectile(const FVector& FireLocation, const FVector& FireVelocity)
{
	UWorld* World = GetWorld();
	if (!World || !GrappleProjectileClass)
	{
		UE_LOG(LogAsgGrapple, Warning, TEXT("[%s] SpawnSimulatedProjectile aborted (world=%d class=%d)"),
			*GrappleNetContext(), World != nullptr, GrappleProjectileClass != nullptr);
		return;
	}

	AFGCharacterPlayer* Player = GetInstigatorCharacter();

	const FTransform SpawnTransform(FireVelocity.Rotation(), FireLocation);
	AGrappleProjectile* Spawned = World->SpawnActorDeferred<AGrappleProjectile>(
		GrappleProjectileClass, SpawnTransform, this, Player, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spawned)
	{
		UE_LOG(LogAsgGrapple, Warning, TEXT("[%s] SpawnSimulatedProjectile failed to spawn"), *GrappleNetContext());
		return;
	}
	// Configure cable mesh before registration so particle/vertex arrays match the new segment and side counts.
	ConfigureWristCableVisual(Spawned->CableComponent);
	UGameplayStatics::FinishSpawningActor(Spawned, SpawnTransform);
	GrappleProjectile = Spawned;

	GrappleProjectile->ConfigureAsSimulated(Player);
	if (Player)
	{
		if (UCapsuleComponent* Capsule = Player->GetCapsuleComponent())
		{
			Capsule->IgnoreActorWhenMoving(GrappleProjectile, true);
		}
	}
	GrappleProjectile->SetInitialVelocity(FireVelocity);
	GrappleProjectile->OnProjectileImpactEvent.AddDynamic(this, &AGrapplingHookTool::OnGrappleHitSurface);
	if (IsLocalInstigator())
	{
		GrappleProjectile->SetFirstPersonCableMaterial();
	}
	if (GrappleProjectile->CableComponent)
	{
		USceneComponent* AttachComp = GetLocalCableAttachComponent();
		InitializeWristCableEnd(GrappleProjectile->CableComponent, AttachComp);
		GrappleProjectile->CableComponent->CableGravityScale = 0.f;
		CachedCableTeleportDistance = GrappleProjectile->CableComponent->TeleportDistanceThreshold;
		bCachedCableResetAfterTeleport = GrappleProjectile->CableComponent->bResetAfterTeleport;
	}
}

void AGrapplingHookTool::SpawnCosmeticProjectile(const FVector& FireLocation, const FVector& FireVelocity)
{
	UWorld* World = GetWorld();
	if (!World || !GrappleProjectileClass)
	{
		return;
	}

	const FTransform SpawnTransform(FireVelocity.Rotation(), FireLocation);
	AGrappleProjectile* Spawned = World->SpawnActorDeferred<AGrappleProjectile>(
		GrappleProjectileClass, SpawnTransform, this, GetInstigatorCharacter(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Spawned)
	{
		return;
	}
	ConfigureWristCableVisual(Spawned->CableComponent);
	UGameplayStatics::FinishSpawningActor(Spawned, SpawnTransform);
	GrappleProjectile = Spawned;

	GrappleProjectile->ConfigureAsCosmetic();
	GrappleProjectile->SetInitialVelocity(FireVelocity);
	if (GrappleProjectile->CableComponent)
	{
		InitializeWristCableEnd(GrappleProjectile->CableComponent, GetLocalCableAttachComponent());
		GrappleProjectile->CableComponent->CableGravityScale = bGrappleAttached ? CableGravityScaleAfterHit : CableGravityScaleBeforeHit;
		CachedCableTeleportDistance = GrappleProjectile->CableComponent->TeleportDistanceThreshold;
		bCachedCableResetAfterTeleport = GrappleProjectile->CableComponent->bResetAfterTeleport;
	}
}

void AGrapplingHookTool::DestroyProjectile()
{
	if (GrappleProjectile)
	{
		if (AFGCharacterPlayer* Player = GetInstigatorCharacter())
		{
			if (UCapsuleComponent* Capsule = Player->GetCapsuleComponent())
			{
				Capsule->IgnoreActorWhenMoving(GrappleProjectile, false);
			}
		}
		GrappleProjectile->OnProjectileImpactEvent.RemoveDynamic(this, &AGrapplingHookTool::OnGrappleHitSurface);
		GrappleProjectile->Destroy();
		GrappleProjectile = nullptr;
	}
}

void AGrapplingHookTool::ReassertOwnerState()
{
	bGrappleProjectileActive = bLocalProjectileActive;
	bGrappleAttached = bLocalAttached;
	GrappleForcePointLocation = LocalAnchorLocation;
	GrappleForcePointRotation = LocalAnchorRotation;
	DesiredCableLength = LocalDesiredCableLength;
	GrappleFireLocation = LocalFireLocation;
	GrappleFireVelocity = LocalFireVelocity;
}

void AGrapplingHookTool::UpdateCableVisual(float DeltaSeconds)
{
	if (!GrappleProjectile || !GrappleProjectile->CableComponent)
	{
		return;
	}

	UCableComponent* Cable = GrappleProjectile->CableComponent;
	// Use the actual rope start (hook origin) and attached end (wrist muzzle).
	const USceneComponent* AttachComp = GetLocalCableAttachComponent();
	const FVector CableStart = Cable->GetComponentLocation();
	const FVector CableEnd = AttachComp ? AttachComp->GetComponentLocation() : CableStart;
	const float StraightDist = FVector::Distance(CableStart, CableEnd);

	// While pulling / anchored / retracting the rope must stay taut instead of swinging.
	// Reinitializing cable particles along the straight line when the endpoint moves makes it snap straight.
	const bool bTaut = WristState == EWristGrappleState::Pulling
		|| WristState == EWristGrappleState::Arrived
		|| WristState == EWristGrappleState::Retracting;
	// Flying: keep a tiny slack so the physics rope bends smoothly (no taut straight line, no hard kinks).
	const float FlightSlack = bTaut ? 0.f : (StraightDist * 0.003f + 0.5f);
	Cable->CableLength = FMath::Max(10.f, StraightDist + FlightSlack);
	Cable->TeleportDistanceThreshold = bTaut ? 1.f : CachedCableTeleportDistance;
	Cable->bResetAfterTeleport = bTaut ? true : bCachedCableResetAfterTeleport;

	// Use the game's physics cable for all states; hide the old procedural flight rope.
	GrappleProjectile->UpdateSmoothCable(CableStart, CableEnd, 0.f, false);
}

FString AGrapplingHookTool::GrappleNetContext() const
{
	const TCHAR* Who = IsLocalInstigator() ? TEXT("OWNER") : (HasAuthority() ? TEXT("SERVER") : TEXT("SIM"));
	const TCHAR* Mode;
	switch (GetNetMode())
	{
	case NM_Standalone: Mode = TEXT("SP"); break;
	case NM_DedicatedServer: Mode = TEXT("DS"); break;
	case NM_ListenServer: Mode = TEXT("LS"); break;
	case NM_Client: Mode = TEXT("CL"); break;
	default: Mode = TEXT("?"); break;
	}
	return FString::Printf(TEXT("%s/%s"), Who, Mode);
}

void AGrapplingHookTool::OnRep_ProjectileActive()
{
	if (IsLocalInstigator())
	{
		return;
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (bGrappleProjectileActive)
	{
		if (!GrappleProjectile)
		{
			SpawnCosmeticProjectile(GrappleFireLocation, GrappleFireVelocity);
			bRetracted = false;
		}
	}
	else
	{
		DestroyProjectile();
		if (!bRetracted)
		{
			bRetracted = true;
			OnGrappleStartedRetracting();
			OnGrappleFinishedRetracting();
		}
	}
}

void AGrapplingHookTool::OnRep_GrappleAttached()
{
	if (IsLocalInstigator())
	{
		return;
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (bGrappleAttached && GrappleProjectile)
	{
		if (GrappleProjectile->CableComponent)
		{
			GrappleProjectile->CableComponent->CableGravityScale = CableGravityScaleAfterHit;
		}
		if (!GrappleForcePointLocation.IsNearlyZero())
		{
			GrappleProjectile->AttachToAnchor(GrappleForcePointLocation, GrappleForcePointRotation);
		}
		OnGrappleAttached();
	}
}

void AGrapplingHookTool::OnRep_DesiredCableLength()
{
	if (IsLocalInstigator())
	{
		return;
	}
	OnDesiredCableLengthChanged(GetMaxCableLength() > 0 ? DesiredCableLength / GetMaxCableLength() : 0.f);
}

void AGrapplingHookTool::OnRep_GrappleForcePointLocation()
{
	if (IsLocalInstigator())
	{
		return;
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (bGrappleAttached && GrappleProjectile && !GrappleForcePointLocation.IsNearlyZero())
	{
		GrappleProjectile->AttachToAnchor(GrappleForcePointLocation, GrappleForcePointRotation);
	}
}
