#include "Projectiles/GrappleProjectile.h"
#include "CableComponent.h"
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
	bWasMaterial1P = true;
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
