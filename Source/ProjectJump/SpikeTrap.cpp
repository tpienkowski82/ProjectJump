#include "SpikeTrap.h"
#include "ProjectJumpCharacter.h"
#include "JumpAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ASpikeTrap::ASpikeTrap()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Root);
	if (CubeMesh.Succeeded()) { Plate->SetStaticMesh(CubeMesh.Object); }
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WarnStrip = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarnStrip"));
	WarnStrip->SetupAttachment(Root);
	if (CubeMesh.Succeeded()) { WarnStrip->SetStaticMesh(CubeMesh.Object); }
	WarnStrip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarnStrip->SetCastShadow(false);

	SpikeRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SpikeRoot"));
	SpikeRoot->SetupAttachment(Root);

	Spikes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Spikes"));
	Spikes->SetupAttachment(SpikeRoot);
	if (ConeMesh.Succeeded()) { Spikes->SetStaticMesh(ConeMesh.Object); }
	Spikes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spikes->SetCastShadow(false);
}

void ASpikeTrap::Rebuild()
{
	// plate: 8 cm thick slab slightly larger than the strip; warning strip: thin emissive sheet on top
	Plate->SetRelativeScale3D(FVector((StripSize.X + 24.0) / 100.0, (StripSize.Y + 24.0) / 100.0, 0.08));
	Plate->SetRelativeLocation(FVector(0, 0, 4));
	WarnStrip->SetRelativeScale3D(FVector((StripSize.X + 6.0) / 100.0, (StripSize.Y + 6.0) / 100.0, 0.02));
	WarnStrip->SetRelativeLocation(FVector(0, 0, 8.5));
	SpikeRoot->SetRelativeLocation(FVector(0, 0, 9));

	Spikes->ClearInstances();
	const int32 NX = FMath::Max(1, FMath::FloorToInt(StripSize.X / SpikeSpacing));
	const int32 NY = FMath::Max(1, FMath::FloorToInt(StripSize.Y / SpikeSpacing));
	const float BaseW = SpikeSpacing * 0.62f;
	for (int32 ix = 0; ix < NX; ++ix)
	{
		for (int32 iy = 0; iy < NY; ++iy)
		{
			const float X = (ix + 0.5f) * (StripSize.X / NX) - StripSize.X * 0.5f;
			const float Y = (iy + 0.5f) * (StripSize.Y / NY) - StripSize.Y * 0.5f;
			// engine cone is 100 cm tall with its pivot at the centre: lift by half its height
			Spikes->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, Y, SpikeHeight * 0.5f), FVector(BaseW / 100.0f, BaseW / 100.0f, SpikeHeight / 100.0f)));
		}
	}
	if (PlateMaterial) { Plate->SetMaterial(0, PlateMaterial); }
	if (SpikeMaterial) { Spikes->SetMaterial(0, SpikeMaterial); }
	if (WarnMaterial)
	{
		WarnMID = UMaterialInstanceDynamic::Create(WarnMaterial, this);
		WarnMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.02f, 0.01f));
		WarnStrip->SetMaterial(0, WarnMID);
	}
	SetExtension(0.1f);
}

void ASpikeTrap::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void ASpikeTrap::BeginPlay()
{
	Super::BeginPlay();
	Rebuild();
}

void ASpikeTrap::SetExtension(float E)
{
	Extension = E;
	SpikeRoot->SetRelativeScale3D(FVector(1.0, 1.0, FMath::Max(0.05f, E)));
}

void ASpikeTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W) { return; }

	const float Cycle = DownTime + WarnTime + UpTime;
	float T = FMath::Fmod(float(W->GetTimeSeconds()) + StartOffset, Cycle);
	if (T < 0.0f) { T += Cycle; }

	uint8 Phase; // 0 down, 1 warn, 2 up
	float Ext;
	FLinearColor Warn(0.2f, 0.02f, 0.01f);
	if (T < DownTime) { Phase = 0; Ext = 0.1f; }
	else if (T < DownTime + WarnTime)
	{
		Phase = 1;
		const float P = (T - DownTime) / WarnTime;
		Ext = 0.1f + 0.22f * (0.5f + 0.5f * FMath::Sin(P * 60.0f));
		Warn = FLinearColor(1.0f, 0.35f, 0.02f) * (0.5f + 0.5f * FMath::Sin(P * 40.0f)) * 1.5f;
	}
	else
	{
		Phase = 2;
		const float U = T - DownTime - WarnTime;
		const float Rise = FMath::Clamp(U / 0.08f, 0.0f, 1.0f);
		const float Fall = FMath::Clamp((UpTime - U) / 0.25f, 0.0f, 1.0f);
		Ext = FMath::Lerp(0.1f, 1.0f, FMath::Min(Rise, Fall));
		Warn = FLinearColor(1.0f, 0.05f, 0.02f) * 1.2f;
	}
	SetExtension(Ext);
	if (WarnMID) { WarnMID->SetVectorParameterValue(TEXT("Color"), Warn); }

	if (Phase != LastPhase)
	{
		if (Phase == 2 || Phase == 1)
		{
			if (AActor* P = UGameplayStatics::GetPlayerCharacter(this, 0))
			{
				if (FVector::DistSquared(P->GetActorLocation(), GetActorLocation()) < FMath::Square(3000.0f))
				{
					JumpAudio::PlayAt(this, TEXT("spike"), GetActorLocation(), Phase == 2 ? 0.8f : 0.4f, Phase == 2 ? 1.0f : 0.8f, 300.0f, 2000.0f);
				}
			}
		}
		LastPhase = Phase;
	}

	// damage: player feet inside the strip footprint while the spikes are raised high enough to matter
	if (Ext > 0.55f)
	{
		if (AProjectJumpCharacter* P = Cast<AProjectJumpCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			const UCapsuleComponent* Cap = P->GetCapsuleComponent();
			const float R = Cap->GetScaledCapsuleRadius(), HH = Cap->GetScaledCapsuleHalfHeight();
			const FVector L = GetActorTransform().InverseTransformPosition(P->GetActorLocation());
			const float FeetZ = L.Z - HH;
			if (FMath::Abs(L.X) < StripSize.X * 0.5f + R * 0.5f && FMath::Abs(L.Y) < StripSize.Y * 0.5f + R * 0.5f && FeetZ < SpikeHeight * Ext * 0.8f && FeetZ > -80.0f)
			{
				P->ApplyHazardDamage(Damage, GetActorLocation(), KnockbackHorizontal, KnockbackUp);
			}
		}
	}
}
