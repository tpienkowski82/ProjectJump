#include "PendulumTrap.h"
#include "ProjectJumpCharacter.h"
#include "JumpAudio.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

APendulumTrap::APendulumTrap()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto Mk = [&](const TCHAR* Name, USceneComponent* Parent) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		if (CylMesh.Succeeded()) { C->SetStaticMesh(CylMesh.Object); }
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	Log = Mk(TEXT("Log"), Pivot);
	RopeA = Mk(TEXT("RopeA"), Pivot);
	RopeB = Mk(TEXT("RopeB"), Pivot);
	Beam = Mk(TEXT("Beam"), Root);
	PostA = Mk(TEXT("PostA"), Root);
	PostB = Mk(TEXT("PostB"), Root);
	// the frame is solid so you cannot walk through the posts
	for (UStaticMeshComponent* C : { PostA.Get(), PostB.Get() })
	{
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionResponseToAllChannels(ECR_Block);
	}
}

void APendulumTrap::Rebuild()
{
	const float Top = GroundClearance + LogRadius + ArmLength;          // pivot height above the pad
	const float Span = LogLength * 0.5f + 20.0f;                         // rope / post offset along local Y
	Pivot->SetRelativeLocation(FVector(0, 0, Top));

	// log hangs below the pivot, axis along local Y
	Log->SetRelativeRotation(FRotator(0, 0, 90));
	Log->SetRelativeScale3D(FVector(LogRadius * 2.0f / 100.0f, LogRadius * 2.0f / 100.0f, LogLength / 100.0f));
	Log->SetRelativeLocation(FVector(0, 0, -ArmLength));

	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* R = i == 0 ? RopeA.Get() : RopeB.Get();
		R->SetRelativeScale3D(FVector(0.05f, 0.05f, ArmLength / 100.0f));
		R->SetRelativeLocation(FVector(0, i == 0 ? -Span + 20.0f : Span - 20.0f, -ArmLength * 0.5f));
	}

	// timber frame: two posts + cross beam above the pivot
	const float PostSpan = Span + 60.0f;
	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* P = i == 0 ? PostA.Get() : PostB.Get();
		P->SetRelativeScale3D(FVector(0.28f, 0.28f, (Top + 40.0f) / 100.0f));
		P->SetRelativeLocation(FVector(0, i == 0 ? -PostSpan : PostSpan, (Top + 40.0f) * 0.5f));
	}
	Beam->SetRelativeRotation(FRotator(0, 0, 90));
	Beam->SetRelativeScale3D(FVector(0.24f, 0.24f, (PostSpan * 2.0f + 50.0f) / 100.0f));
	Beam->SetRelativeLocation(FVector(0, 0, Top + 10.0f));

	if (LogMaterial) { Log->SetMaterial(0, LogMaterial); }
	if (FrameMaterial)
	{
		for (UStaticMeshComponent* C : { RopeA.Get(), RopeB.Get(), Beam.Get(), PostA.Get(), PostB.Get() }) { C->SetMaterial(0, FrameMaterial); }
	}
}

void APendulumTrap::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Rebuild();
}

void APendulumTrap::BeginPlay()
{
	Super::BeginPlay();
	Rebuild();
}

void APendulumTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W || DeltaSeconds <= 0.0f) { return; }

	const float Phase = 2.0f * PI * (float(W->GetTimeSeconds()) + PhaseOffset) / Period;
	const float Angle = MaxAngle * FMath::Sin(Phase);
	Pivot->SetRelativeRotation(FRotator(Angle, 0.0f, 0.0f));   // pitch swings the log along local X

	const FVector LogPos = Log->GetComponentLocation();
	const FVector Vel = bHavePrev ? (LogPos - PrevLogPos) / DeltaSeconds : FVector::ZeroVector;

	// whoosh when crossing the bottom of the swing
	if (bHavePrev && (Angle > 0.0f) != (PrevAngle > 0.0f))
	{
		if (AActor* P = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			if (FVector::DistSquared(P->GetActorLocation(), GetActorLocation()) < FMath::Square(3500.0f))
			{
				JumpAudio::PlayAt(this, TEXT("pendulum"), LogPos, 0.55f, FMath::FRandRange(0.9f, 1.1f), 300.0f, 2200.0f);
			}
		}
	}
	PrevAngle = Angle;
	PrevLogPos = LogPos;
	bHavePrev = true;

	if (AProjectJumpCharacter* P = Cast<AProjectJumpCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		const UCapsuleComponent* Cap = P->GetCapsuleComponent();
		const float R = Cap->GetScaledCapsuleRadius(), HH = Cap->GetScaledCapsuleHalfHeight();
		const FVector C = P->GetActorLocation();
		if (FVector::DistSquared(C, LogPos) > FMath::Square(LogLength + HH + 200.0f)) { return; }

		const FVector Axis = Log->GetComponentTransform().TransformVectorNoScale(FVector(0, 0, 1)); // log long axis (cylinder Z)
		const FVector A1 = LogPos - Axis * LogLength * 0.5f, B1 = LogPos + Axis * LogLength * 0.5f;
		const FVector A2 = C - FVector(0, 0, HH - R), B2 = C + FVector(0, 0, HH - R);
		FVector P1, P2;
		FMath::SegmentDistToSegmentSafe(A1, B1, A2, B2, P1, P2);
		if (FVector::DistSquared(P1, P2) < FMath::Square(LogRadius + R))
		{
			FVector Dir = Vel; Dir.Z = 0.0;
			if (!Dir.Normalize()) { Dir = (C - GetActorLocation()).GetSafeNormal2D(); }
			P->ApplyHazardDamage(Damage, C - Dir * 100.0f, KnockbackHorizontal, KnockbackUp);
		}
	}
}
