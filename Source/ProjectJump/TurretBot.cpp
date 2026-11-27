#include "TurretBot.h"
#include "TurretProjectile.h"
#include "ProjectJumpCharacter.h"
#include "JumpAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "ProjectJump.h"

ATurretBot::ATurretBot()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	Base->SetupAttachment(Root);
	if (CylMesh.Succeeded()) { Base->SetStaticMesh(CylMesh.Object); }
	Base->SetRelativeScale3D(FVector(0.9, 0.9, 0.7));
	Base->SetRelativeLocation(FVector(0, 0, 35));

	HeadPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadPivot"));
	HeadPivot->SetupAttachment(Root);
	HeadPivot->SetRelativeLocation(FVector(0, 0, 105));

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(HeadPivot);
	if (SphereMesh.Succeeded()) { Head->SetStaticMesh(SphereMesh.Object); }
	Head->SetRelativeScale3D(FVector(0.8, 0.8, 0.7));

	Barrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
	Barrel->SetupAttachment(HeadPivot);
	if (CylMesh.Succeeded()) { Barrel->SetStaticMesh(CylMesh.Object); }
	Barrel->SetRelativeRotation(FRotator(90, 0, 0));
	Barrel->SetRelativeScale3D(FVector(0.2, 0.2, 0.8));
	Barrel->SetRelativeLocation(FVector(70, 0, 0));

	Eye = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Eye"));
	Eye->SetupAttachment(HeadPivot);
	if (SphereMesh.Succeeded()) { Eye->SetStaticMesh(SphereMesh.Object); }
	Eye->SetRelativeScale3D(FVector(0.2, 0.2, 0.2));
	Eye->SetRelativeLocation(FVector(34, 0, 22));
	Eye->SetCastShadow(false);

	EyeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeLight"));
	EyeLight->SetupAttachment(HeadPivot);
	EyeLight->SetRelativeLocation(FVector(60, 0, 10));
	EyeLight->SetIntensity(800.0f);
	EyeLight->SetAttenuationRadius(350.0f);
	EyeLight->SetCastShadows(false);

	for (UStaticMeshComponent* C : { Base.Get(), Head.Get(), Barrel.Get(), Eye.Get() })
	{
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

void ATurretBot::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMaterial)
	{
		Base->SetMaterial(0, BodyMaterial);
		Head->SetMaterial(0, BodyMaterial);
		Barrel->SetMaterial(0, BodyMaterial);
	}
	if (GlowMaterial)
	{
		EyeMID = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		Eye->SetMaterial(0, EyeMID);
	}
	SetEyeColor(FLinearColor(1.0f, 0.65f, 0.1f), 0.35f);
}

void ATurretBot::SetEyeColor(const FLinearColor& C, float Intensity)
{
	if (EyeMID) { EyeMID->SetVectorParameterValue(TEXT("Color"), C * FMath::Max(0.2f, Intensity * 3.0f)); }
	EyeLight->SetLightColor(C);
	EyeLight->SetIntensity(300.0f + 3000.0f * Intensity);
}

void ATurretBot::BeginPlay()
{
	Super::BeginPlay();
	OnConstruction(GetActorTransform());
	if (GlowMaterial && !EyeMID)
	{
		EyeMID = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		Eye->SetMaterial(0, EyeMID);
	}
	// start looking along the actor's forward direction
	const FRotator R = GetActorRotation();
	YawNow = R.Yaw; PitchNow = 0.0f;
	ApplyAltitudeCurve();
	CooldownLeft = FirstShotDelay + FMath::FRand() * 0.8f;
	SetEyeColor(FLinearColor(1.0f, 0.65f, 0.1f), 0.3f);
}

void ATurretBot::ApplyAltitudeCurve()
{
	if (!bAltitudeScaling) { return; }
	const float Z = GetActorLocation().Z;
	const float A = FMath::Pow(FMath::Clamp((Z - AltLowZ) / FMath::Max(1.0f, AltHighZ - AltLowZ), 0.0f, 1.0f), FMath::Max(0.1f, CurveExponent));
	FireInterval = FMath::Lerp(IntervalLow, IntervalHigh, A);
	ProjectileSpeed = FMath::Lerp(SpeedLow, SpeedHigh, A);
	TelegraphTime = FMath::Lerp(TelegraphLow, TelegraphHigh, A);
	LockTime = FMath::Lerp(0.3f, 0.2f, A);
	BurstGap = FMath::Lerp(0.28f, 0.2f, A);
	Damage = FMath::Lerp(DamageLow, DamageHigh, A);
	const int32 CurveBursts = (A >= BurstAlpha2) ? 2 : ((A >= BurstAlpha1) ? 1 : 0);
	ExtraBurstShots = FMath::Max(ExtraBurstShots, CurveBursts);
	FireInterval = FMath::Max(FireInterval, TelegraphTime + 0.3f);
	UE_LOG(LogProjectJump, Log, TEXT("PJTURRET %s curve: z=%.0f alpha=%.2f interval=%.2fs speed=%.0f telegraph=%.2fs damage=%.1f bursts=+%d"),
		*GetName(), Z, A, FireInterval, ProjectileSpeed, TelegraphTime, Damage, ExtraBurstShots);
}

bool ATurretBot::HasLineOfSight(const FVector& From, AActor* Target) const
{
	if (!bRequireLineOfSight) { return true; }
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TurretLOS), false, this);
	Params.AddIgnoredActor(Target);
	const FVector To = Target->GetActorLocation();
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
}

void ATurretBot::Fire()
{
	const FVector Muzzle = Barrel->GetComponentLocation() + HeadPivot->GetComponentRotation().Vector() * 55.0f;
	const FRotator Aim = bAimLocked ? LockedAim.Rotation() : HeadPivot->GetComponentRotation();
	if (UWorld* W = GetWorld())
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SP.Owner = this;
		if (ATurretProjectile* P = W->SpawnActor<ATurretProjectile>(ATurretProjectile::StaticClass(), Muzzle, Aim, SP))
		{
			P->Launch(Aim.Vector(), ProjectileSpeed, Damage, ProjectileLifetime, BoltColor, GlowMaterial, this);
		}
	}
	++ShotsFired;
	MuzzleFlash = 1.0f;
	JumpAudio::PlayAt(this, TEXT("turret_fire"), Muzzle, 0.85f, FMath::FRandRange(0.92f, 1.08f), 500.0f, 3200.0f);
	UE_LOG(LogProjectJump, Log, TEXT("PJTURRET %s fired shot %d (dmg %.0f speed %.0f)"), *GetName(), ShotsFired, Damage, ProjectileSpeed);
}

void ATurretBot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AActor* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (MuzzleFlash > 0.0f)
	{
		MuzzleFlash = FMath::Max(0.0f, MuzzleFlash - DeltaSeconds * 6.0f);
		EyeLight->SetIntensity(300.0f + 9000.0f * MuzzleFlash);
	}
	if (!Player) { return; }

	const FVector Pivot = HeadPivot->GetComponentLocation();
	const FVector Chest = Player->GetActorLocation();
	const float Dist = FVector::Dist(Pivot, Chest);
	const bool bSees = Dist < Range && Dist > MinRange && HasLineOfSight(Pivot + HeadPivot->GetForwardVector() * 40.0f, Player);

	// aim point (optionally leading the player a little)
	FVector Target = Chest;
	if (AimLead > 0.0f && ProjectileSpeed > 1.0f)
	{
		Target += Player->GetVelocity() * (Dist / ProjectileSpeed) * AimLead;
	}
	const FVector ToTarget = (Target - Pivot).GetSafeNormal();

	auto TurnToward = [&](float TurnScale)
	{
		const FRotator Want = ToTarget.Rotation();
		const float Step = TurnRate * TurnScale * DeltaSeconds;
		YawNow += FMath::Clamp(FMath::FindDeltaAngleDegrees(YawNow, Want.Yaw), -Step, Step);
		PitchNow += FMath::Clamp(FMath::FindDeltaAngleDegrees(PitchNow, FMath::Clamp(Want.Pitch, -55.0f, 55.0f)), -Step, Step);
		HeadPivot->SetWorldRotation(FRotator(PitchNow, YawNow, 0.0f));
	};

	// burst follow-up shots run in any state
	if (BurstLeft > 0)
	{
		BurstTimer -= DeltaSeconds;
		if (BurstTimer <= 0.0f) { bAimLocked = false; Fire(); --BurstLeft; BurstTimer = BurstGap; }
	}

	StateTime += DeltaSeconds;
	switch (State)
	{
	case EState::Idle:
		// slow idle sweep so the turret looks alive
		HeadPivot->SetWorldRotation(FRotator(0.0f, YawNow + FMath::Sin(GetWorld()->GetTimeSeconds() * 0.8) * 20.0, 0.0f));
		if (bSees)
		{
			State = EState::Tracking; StateTime = 0.0f;
			SetEyeColor(FLinearColor(1.0f, 0.5f, 0.05f), 0.5f);
		}
		break;

	case EState::Tracking:
		if (!bSees) { State = EState::Idle; StateTime = 0.0f; SetEyeColor(FLinearColor(1.0f, 0.65f, 0.1f), 0.3f); break; }
		TurnToward(1.0f);
		CooldownLeft -= DeltaSeconds;
		if (CooldownLeft <= 0.0f)
		{
			State = EState::Telegraph; StateTime = 0.0f; bAimLocked = false;
			JumpAudio::PlayAt(this, TEXT("turret_charge"), Pivot, 0.7f, 1.0f, 500.0f, 3000.0f);
		}
		break;

	case EState::Telegraph:
	{
		const float LockStart = TelegraphTime - LockTime;
		if (StateTime < LockStart) { TurnToward(0.5f); }
		else if (!bAimLocked) { bAimLocked = true; LockedAim = HeadPivot->GetComponentRotation().Vector(); }
		const float Pulse = 0.5f + 0.5f * FMath::Sin(StateTime * 30.0f);
		SetEyeColor(FLinearColor(1.0f, 0.05f, 0.02f), 0.5f + 0.5f * Pulse * (StateTime / TelegraphTime));
		if (StateTime >= TelegraphTime)
		{
			Fire();
			BurstLeft = ExtraBurstShots; BurstTimer = BurstGap;
			State = EState::Cooldown; StateTime = 0.0f;
			CooldownLeft = FMath::Max(0.1f, FireInterval - TelegraphTime) + BurstGap * ExtraBurstShots;
			SetEyeColor(FLinearColor(1.0f, 0.5f, 0.05f), 0.4f);
		}
		break;
	}

	case EState::Cooldown:
		TurnToward(0.7f);
		CooldownLeft -= DeltaSeconds;
		if (StateTime > 0.4f)
		{
			// back to tracking; the next telegraph starts when the shot timer is up
			State = EState::Tracking; StateTime = 0.0f;
		}
		break;
	}
}
