#include "FlameJet.h"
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

AFlameJet::AFlameJet()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	Nozzle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nozzle"));
	Nozzle->SetupAttachment(Root);
	if (CylMesh.Succeeded()) { Nozzle->SetStaticMesh(CylMesh.Object); }
	Nozzle->SetRelativeRotation(FRotator(-90, 0, 0)); // cylinder axis -> local X
	Nozzle->SetRelativeScale3D(FVector(0.5, 0.5, 0.45));
	Nozzle->SetRelativeLocation(FVector(0, 0, 40));
	Nozzle->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Nozzle->SetCollisionResponseToAllChannels(ECR_Block);

	Flame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
	Flame->SetupAttachment(Root);
	if (ConeMesh.Succeeded()) { Flame->SetStaticMesh(ConeMesh.Object); }
	Flame->SetRelativeRotation(FRotator(-90, 0, 0)); // cone apex -> local +X
	Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flame->SetCastShadow(false);

	FlameCore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameCore"));
	FlameCore->SetupAttachment(Root);
	if (ConeMesh.Succeeded()) { FlameCore->SetStaticMesh(ConeMesh.Object); }
	FlameCore->SetRelativeRotation(FRotator(-90, 0, 0));
	FlameCore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameCore->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetCastShadows(false);
	Light->SetLightColor(FLinearColor(1.0f, 0.4f, 0.08f));
	Light->SetAttenuationRadius(600.0f);
	Light->SetIntensity(0.0f);
	Light->SetRelativeLocation(FVector(120, 0, 40));
}

void AFlameJet::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMaterial) { Nozzle->SetMaterial(0, BodyMaterial); }
	if (FlameMaterial)
	{
		FlameMID = UMaterialInstanceDynamic::Create(FlameMaterial, this);
		FlameMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.28f, 0.03f) * 2.0f);
		Flame->SetMaterial(0, FlameMID);
		CoreMID = UMaterialInstanceDynamic::Create(FlameMaterial, this);
		CoreMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.85f, 0.35f) * 3.0f);
		FlameCore->SetMaterial(0, CoreMID);
	}
	SetFlameLength(0.0f, 0.0f);
}

void AFlameJet::BeginPlay()
{
	Super::BeginPlay();
	OnConstruction(GetActorTransform());
	SetFlameLength(0.0f, 0.0f);
}

void AFlameJet::SetFlameLength(float L, float Width)
{
	const bool bShow = L > 1.0f;
	Flame->SetVisibility(bShow);
	FlameCore->SetVisibility(bShow);
	if (!bShow) { return; }
	// cone: 100 x 100 x 100, pivot at centre, apex (after the -90 pitch) at local +X. Base at the nozzle.
	Flame->SetRelativeScale3D(FVector(Width * 2.0f / 100.0f, Width * 2.0f / 100.0f, L / 100.0f));
	Flame->SetRelativeLocation(FVector(35.0f + L * 0.5f, 0, 40));
	FlameCore->SetRelativeScale3D(FVector(Width * 1.0f / 100.0f, Width * 1.0f / 100.0f, L * 0.7f / 100.0f));
	FlameCore->SetRelativeLocation(FVector(35.0f + L * 0.35f, 0, 40));
}

void AFlameJet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W) { return; }

	const float Cycle = IdleTime + WarnTime + BurstTime;
	float T = FMath::Fmod(float(W->GetTimeSeconds()) + StartOffset, Cycle);
	if (T < 0.0f) { T += Cycle; }

	uint8 Phase; float Len = 0.0f, Wid = 0.0f; float Flicker = 0.85f + 0.3f * FMath::Sin(float(W->GetTimeSeconds()) * 47.0f) * FMath::Sin(float(W->GetTimeSeconds()) * 13.0f);
	if (T < IdleTime) { Phase = 0; Light->SetIntensity(0.0f); }
	else if (T < IdleTime + WarnTime)
	{
		Phase = 1;
		Len = FlameLength * 0.12f * Flicker; Wid = FlameRadius * 0.35f;
		Light->SetIntensity(1500.0f * Flicker);
	}
	else
	{
		Phase = 2;
		const float U = T - IdleTime - WarnTime;
		const float Env = FMath::Min(FMath::Clamp(U / 0.12f, 0.0f, 1.0f), FMath::Clamp((BurstTime - U) / 0.25f, 0.0f, 1.0f));
		Len = FMath::Lerp(FlameLength * 0.12f, FlameLength * Flicker, Env);
		Wid = FMath::Lerp(FlameRadius * 0.35f, FlameRadius, Env);
		Light->SetIntensity(14000.0f * Env * Flicker);
	}
	SetFlameLength(Len, Wid);

	if (Phase != LastPhase)
	{
		if (Phase == 2)
		{
			if (AActor* P = UGameplayStatics::GetPlayerCharacter(this, 0))
			{
				if (FVector::DistSquared(P->GetActorLocation(), GetActorLocation()) < FMath::Square(3500.0f))
				{
					JumpAudio::PlayAt(this, TEXT("flame"), GetActorLocation(), 0.8f, 1.0f, 300.0f, 2200.0f);
				}
			}
		}
		LastPhase = Phase;
	}

	if (Phase == 2 && Len > FlameLength * 0.4f)
	{
		if (AProjectJumpCharacter* P = Cast<AProjectJumpCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			const UCapsuleComponent* Cap = P->GetCapsuleComponent();
			const float R = Cap->GetScaledCapsuleRadius(), HH = Cap->GetScaledCapsuleHalfHeight();
			const FVector L = GetActorTransform().InverseTransformPosition(P->GetActorLocation()) - FVector(0, 0, 40);
			const float Along = L.X - 35.0f;
			if (Along > -R && Along < Len)
			{
				const float RadiusHere = FMath::Lerp(Wid, Wid * 0.3f, FMath::Clamp(Along / FMath::Max(1.0f, Len), 0.0f, 1.0f));
				const float Radial = FMath::Sqrt(FMath::Square(L.Y) + FMath::Square(FMath::Max(0.0f, FMath::Abs(L.Z) - (HH - R))));
				if (Radial < RadiusHere + R)
				{
					P->ApplyHazardDamage(Damage, GetActorLocation(), KnockbackHorizontal, KnockbackUp);
				}
			}
		}
	}
}
