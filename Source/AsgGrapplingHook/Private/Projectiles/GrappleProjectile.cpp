#include "Projectiles/GrappleProjectile.h"
#include "CableComponent.h"
#include "ProceduralMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"

DEFINE_LOG_CATEGORY(LogAsgGrapple);

AGrappleProjectile::AGrappleProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetReplicatingMovement(false);

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(8.f);
	CollisionComponent->SetCollisionProfileName(TEXT("Projectile"));
	// Wrist grapple: hook only collides with world surfaces, never players or creatures.
	CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	CollisionComponent->SetGenerateOverlapEvents(false);
	CollisionComponent->CanCharacterStepUpOn = ECB_No;
	RootComponent = CollisionComponent;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(RootComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CableComponent = CreateDefaultSubobject<UCableComponent>(TEXT("CableRender"));
	CableComponent->SetupAttachment(RootComponent);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionComponent;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bSweepCollision = true;
	ProjectileMovement->bAutoActivate = true;
	ProjectileMovement->ProjectileGravityScale = 0.f;
	ProjectileMovement->InitialSpeed = 0.f;
	ProjectileMovement->MaxSpeed = 0.f;
}

void AGrappleProjectile::BeginPlay()
{
	Super::BeginPlay();

	// Rope starts at the tail eye ring of the launched claw (claw tips at local X 0, ring back at X -22.2).
	CableComponent->SetRelativeLocation(FVector(-22.2f, 0.f, 0.f));
	CableComponent->EndLocation = FVector::ZeroVector;
	if (UMaterialInterface* DesiredCableMaterial = bWasMaterial1P ? CableMaterial1P : CableMaterial)
	{
		CableComponent->SetMaterial(0, DesiredCableMaterial);
	}
	if (USceneComponent* SmoothRoot = GetRootComponent())
	{
		SmoothCable = NewObject<UProceduralMeshComponent>(this, TEXT("SmoothCable"));
		SmoothCable->SetMobility(EComponentMobility::Movable);
		SmoothCable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SmoothCable->SetGenerateOverlapEvents(false);
		SmoothCable->SetCastShadow(false);
		SmoothCable->SetupAttachment(SmoothRoot);
		SmoothCable->RegisterComponent();
		SmoothCable->SetVisibility(false);
		if (CableComponent)
		{
			if (UMaterialInterface* CableMat = CableComponent->GetMaterial(0))
			{
				SmoothCable->SetMaterial(0, CableMat);
			}
		}
	}
	if (USceneComponent* Root = GetRootComponent())
	{
		if (UStaticMesh* ClawAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/AsgGrapplingHook/Meshes/GrappleClaw/SM_GrappleClaw.SM_GrappleClaw")))
		{
			ClawMesh = NewObject<UStaticMeshComponent>(this, TEXT("GrappleClawHead"));
			ClawMesh->SetMobility(EComponentMobility::Movable);
			ClawMesh->SetStaticMesh(ClawAsset);
			ClawMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ClawMesh->SetGenerateOverlapEvents(false);
			ClawMesh->SetCastShadow(false);
			ClawMesh->SetupAttachment(Root);
			ClawMesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FQuat::Identity);
			ClawMesh->RegisterComponent();
		}
	}
	// The old BP dart mesh is replaced by the launched claw head: hide every other mesh component
	// (including any extra BP-added mesh), without touching the collision root or propagating to children.
	{
		TArray<UStaticMeshComponent*> StaticMeshes;
		GetComponents<UStaticMeshComponent>(StaticMeshes);
		for (UStaticMeshComponent* StaticMesh : StaticMeshes)
		{
			if (StaticMesh && StaticMesh != ClawMesh)
			{
				StaticMesh->SetVisibility(false, false);
				StaticMesh->SetHiddenInGame(true, false);
			}
		}
		TArray<USkeletalMeshComponent*> SkeletalMeshes;
		GetComponents<USkeletalMeshComponent>(SkeletalMeshes);
		for (USkeletalMeshComponent* SkeletalMesh : SkeletalMeshes)
		{
			if (SkeletalMesh)
			{
				SkeletalMesh->SetVisibility(false, false);
				SkeletalMesh->SetHiddenInGame(true, false);
			}
		}
		if (ClawMesh)
		{
			ClawMesh->SetVisibility(true, false);
			ClawMesh->SetHiddenInGame(false, false);
		}
		if (CableComponent)
		{
			CableComponent->SetVisibility(true, false);
			CableComponent->SetHiddenInGame(false, false);
		}
	}
	ProjectileMovement->ProjectileGravityScale = 0.f;
	ProjectileMovement->OnProjectileStop.AddDynamic(this, &AGrappleProjectile::HandleProjectileStop);
}

void AGrappleProjectile::HandleProjectileStop(const FHitResult& ImpactResult)
{
	if (bCosmetic || bImpacted)
	{
		return;
	}
	bImpacted = true;
	OnProjectileImpactEvent.Broadcast(ImpactResult);
}

void AGrappleProjectile::SetInitialVelocity(const FVector& InVelocity)
{
	if (!ProjectileMovement)
	{
		return;
	}
	ProjectileMovement->ProjectileGravityScale = 0.f;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->Velocity = InVelocity;
	ProjectileMovement->InitialSpeed = InVelocity.Size();
	ProjectileMovement->MaxSpeed = 0.f;
	ProjectileMovement->Activate(true);
}

void AGrappleProjectile::SetFirstPersonCableMaterial()
{
	if (CableComponent)
	{
		CableComponent->SetMaterial(0, CableMaterial1P);
	}
	if (SmoothCable)
	{
		SmoothCable->SetMaterial(0, CableMaterial1P);
	}
	bWasMaterial1P = true;
}

void AGrappleProjectile::UpdateSmoothCable(const FVector& StartWorld, const FVector& EndWorld, float Phase, bool bSway)
{
	if (!SmoothCable)
	{
		return;
	}
	if (!bSway)
	{
		SmoothCable->SetVisibility(false);
		if (CableComponent)
		{
			CableComponent->SetVisibility(true);
		}
		return;
	}
	const FVector Delta = EndWorld - StartWorld;
	const float Len = Delta.Size();
	if (Len < 2.f)
	{
		SmoothCable->SetVisibility(false);
		if (CableComponent)
		{
			CableComponent->SetVisibility(true);
		}
		return;
	}
	if (CableComponent)
	{
		CableComponent->SetVisibility(false);
		if (UMaterialInterface* CableMat = CableComponent->GetMaterial(0))
		{
			if (SmoothCable->GetMaterial(0) != CableMat)
			{
				SmoothCable->SetMaterial(0, CableMat);
			}
		}
	}

	if (!bSmoothCableParamsInit)
	{
		bSmoothCableParamsInit = true;
		SmoothCableWaves = FMath::FRandRange(2.1f, 3.3f);
		SmoothCableAmpRatio = FMath::FRandRange(0.030f, 0.052f);
		SmoothCableAmpCap = FMath::FRandRange(85.f, 130.f);
		SmoothCablePhaseOffset = FMath::FRandRange(0.f, 2.f * PI);
		SmoothCableSpeedMul = FMath::FRandRange(0.75f, 1.35f) * (FMath::RandBool() ? 1.f : -1.f);
		SmoothCableHarmonicRatio = FMath::FRandRange(0.22f, 0.42f);
		SmoothCableHarmonicWaves = FMath::FRandRange(1.45f, 2.15f);
	}

	static constexpr int32 Segments = 64;
	static constexpr int32 Sides = 8;
	const int32 RingVerts = Sides + 1;
	const int32 NumPoints = Segments + 1;
	const float Radius = FMath::Max(0.5f * (CableComponent ? CableComponent->CableWidth : 10.f), 0.5f);
	const float Tile = CableComponent ? CableComponent->TileMaterial : 1.f;
	const FVector Dir = Delta / Len;
	// Sway only along screen/world vertical: world up projected perpendicular to the rope axis.
	FVector SwayDir = FVector::UpVector - Dir * FVector::DotProduct(Dir, FVector::UpVector);
	if (SwayDir.SizeSquared() < KINDA_SMALL_NUMBER)
	{
		SwayDir = FVector::RightVector - Dir * FVector::DotProduct(Dir, FVector::RightVector);
	}
	SwayDir.Normalize();
	const float Amp = FMath::Clamp(Len * SmoothCableAmpRatio, 3.f, SmoothCableAmpCap);
	const float ScaledPhase = Phase * SmoothCableSpeedMul;

	TArray<FVector> Points;
	Points.SetNumUninitialized(NumPoints);
	for (int32 i = 0; i < NumPoints; ++i)
	{
		const float S = (float)i / (float)Segments;
		const float Env = FMath::Pow(FMath::Max(FMath::Sin(PI * S), 0.f), 0.85f);
		const float Wave = 2.f * PI * SmoothCableWaves * S - ScaledPhase + SmoothCablePhaseOffset;
		const float HarmonicWave = 2.f * PI * SmoothCableHarmonicWaves * (SmoothCableWaves * 0.62f) * S - ScaledPhase * 0.63f + SmoothCablePhaseOffset * 1.7f;
		const float Offset = Amp * Env * (FMath::Sin(Wave) + SmoothCableHarmonicRatio * FMath::Sin(HarmonicWave));
		Points[i] = StartWorld + Dir * (Len * S) + SwayDir * Offset;
	}

	const FTransform Xf = SmoothCable->GetComponentTransform();
	const int32 NumVerts = NumPoints * RingVerts;
	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;
	Verts.SetNumUninitialized(NumVerts);
	Normals.SetNumUninitialized(NumVerts);
	UV0.SetNumUninitialized(NumVerts);
	Colors.Init(FLinearColor::White, NumVerts);
	Tangents.SetNumUninitialized(NumVerts);
	for (int32 i = 0; i < NumPoints; ++i)
	{
		const float Along = (float)i / (float)Segments;
		const int32 Prev = FMath::Max(0, i - 1);
		const int32 Next = FMath::Min(i + 1, NumPoints - 1);
		const FVector Fwd = (Points[Next] - Points[Prev]).GetSafeNormal();
		const FQuat DeltaQuat = FQuat::FindBetween(FVector(0.f, 0.f, -1.f), Fwd);
		const FVector RightDir = DeltaQuat.RotateVector(FVector(0.f, 1.f, 0.f));
		const FVector UpDir = DeltaQuat.RotateVector(FVector(1.f, 0.f, 0.f));
		for (int32 v = 0; v < RingVerts; ++v)
		{
			const float Around = (float)v / (float)Sides;
			const float Ang = 2.f * PI * Around;
			const FVector OutDir = FMath::Cos(Ang) * UpDir + FMath::Sin(Ang) * RightDir;
			const int32 Idx = i * RingVerts + v;
			Verts[Idx] = Xf.InverseTransformPosition(Points[i] + OutDir * Radius);
			Normals[Idx] = Xf.InverseTransformVectorNoScale(OutDir);
			UV0[Idx] = FVector2D(Along * Tile, Around);
			Tangents[Idx] = FProcMeshTangent(Xf.InverseTransformVectorNoScale(Fwd), false);
		}
	}

	TArray<FVector2D> Empty;
	if (SmoothCable->GetNumSections() == 0)
	{
		TArray<int32> Tris;
		Tris.Reserve(Segments * Sides * 6);
		for (int32 Seg = 0; Seg < Segments; ++Seg)
		{
			for (int32 SideIdx = 0; SideIdx < Sides; ++SideIdx)
			{
				const int32 TL = Seg * RingVerts + SideIdx;
				const int32 BL = Seg * RingVerts + SideIdx + 1;
				const int32 TR = (Seg + 1) * RingVerts + SideIdx;
				const int32 BR = (Seg + 1) * RingVerts + SideIdx + 1;
				Tris.Add(TL); Tris.Add(BL); Tris.Add(TR);
				Tris.Add(TR); Tris.Add(BL); Tris.Add(BR);
			}
		}
		SmoothCable->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UV0, Empty, Empty, Empty, Colors, Tangents, false, false);
	}
	else
	{
		SmoothCable->UpdateMeshSection_LinearColor(0, Verts, Normals, UV0, Empty, Empty, Empty, Colors, Tangents, false);
	}
	SmoothCable->SetVisibility(true);
}

void AGrappleProjectile::ConfigureAsSimulated(AActor* InInstigatorActor)
{
	bCosmetic = false;
	if (InInstigatorActor && CollisionComponent)
	{
		CollisionComponent->IgnoreActorWhenMoving(InInstigatorActor, true);
	}
}

void AGrappleProjectile::ConfigureAsCosmetic()
{
	bCosmetic = true;
	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AGrappleProjectile::AttachToAnchor(const FVector& Location, const FRotator& Rotation, USceneComponent* AttachTo, const FName BoneName)
{
	if (ProjectileMovement)
	{
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
	}
	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (USceneComponent* Root = GetRootComponent(); Root && Root->GetAttachParent())
	{
		Root->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	}
	SetActorLocationAndRotation(Location, Rotation);
	if (AttachTo)
	{
		GetRootComponent()->AttachToComponent(AttachTo, FAttachmentTransformRules::KeepWorldTransform, BoneName);
	}
}
