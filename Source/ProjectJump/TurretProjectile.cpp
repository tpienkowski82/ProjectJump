#include "TurretProjectile.h"
#include "ProjectJumpCharacter.h"
#include "JumpAudio.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ATurretProjectile::ATurretProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	SetRootComponent(Sphere);
	Sphere->SetSphereRadius(Radius);
	// destructible channel = "projectile": blocks the world and pawns, ignores other projectiles and triggers
	Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Sphere->SetCollisionObjectType(ECC_Destructible);
	Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	Sphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Sphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Sphere->SetGenerateOverlapEvents(false);
	Sphere->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	Orb->SetupAttachment(Sphere);
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetCastShadow(false);
	if (SphereMesh.Succeeded()) { Orb->SetStaticMesh(SphereMesh.Object); }
	Orb->SetRelativeScale3D(FVector(0.42));

	Tail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tail"));
	Tail->SetupAttachment(Sphere);
	Tail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tail->SetCastShadow(false);
	if (CylMesh.Succeeded()) { Tail->SetStaticMesh(CylMesh.Object); }
	Tail->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
	Tail->SetRelativeLocation(FVector(-60.0, 0.0, 0.0));
	Tail->SetRelativeScale3D(FVector(0.12, 0.12, 1.1));

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Sphere);
	Glow->SetIntensity(3500.0f);
	Glow->SetAttenuationRadius(500.0f);
	Glow->SetCastShadows(false);
	Glow->SetLightColor(FLinearColor(1.0f, 0.3f, 0.05f));

	InitialLifeSpan = 10.0f;
}

void ATurretProjectile::Launch(const FVector& Direction, float InSpeed, float InDamage, float InLifetime, const FLinearColor& Color, UMaterialInterface* GlowMaterial, AActor* InShooter)
{
	Velocity = Direction.GetSafeNormal() * InSpeed;
	Damage = InDamage;
	LifeLeft = InLifetime;
	Shooter = InShooter;
	SetActorRotation(Velocity.Rotation());
	if (InShooter) { Sphere->IgnoreActorWhenMoving(InShooter, true); }
	Glow->SetLightColor(Color);
	if (GlowMaterial)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		Orb->SetMaterial(0, MID);
		Tail->SetMaterial(0, MID);
	}
}

void ATurretProjectile::Burst(const FVector& At)
{
	JumpAudio::PlayAt(this, TEXT("proj_impact"), At, 0.8f, FMath::FRandRange(0.9f, 1.1f), 400.0f, 2500.0f);
	Destroy();
}

void ATurretProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LifeLeft -= DeltaSeconds;
	if (LifeLeft <= 0.0f) { Destroy(); return; }

	// direct test against the player's capsule (independent of collision channel setup)
	if (AProjectJumpCharacter* P = Cast<AProjectJumpCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		const UCapsuleComponent* Cap = P->GetCapsuleComponent();
		const float HH = Cap->GetScaledCapsuleHalfHeight(), R = Cap->GetScaledCapsuleRadius();
		const FVector C = P->GetActorLocation();
		const FVector A0 = GetActorLocation();
		const FVector Step = Velocity * DeltaSeconds;
		const int32 N = FMath::Clamp(FMath::CeilToInt(Step.Size() / 20.0f), 1, 40);
		for (int32 i = 0; i <= N; ++i)
		{
			// sampled along this frame's path so fast bolts cannot tunnel through the player
			const FVector A = A0 + Step * (float(i) / float(N));
			const FVector Closest(C.X, C.Y, FMath::Clamp(A.Z, C.Z - (HH - R), C.Z + (HH - R)));
			if (FVector::DistSquared(A, Closest) < FMath::Square(Radius + R))
			{
				P->ApplyHazardDamage(Damage, A - Velocity.GetSafeNormal() * 50.0f, KnockbackHorizontal, KnockbackUp);
				Burst(A);
				return;
			}
		}
	}

	FHitResult Hit;
	AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);
	if (Hit.bBlockingHit)
	{
		Burst(Hit.ImpactPoint);
	}
}
