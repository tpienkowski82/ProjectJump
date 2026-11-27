#include "Checkpoint.h"
#include "JumpCourseSubsystem.h"
#include "JumpAudio.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

ACheckpoint::ACheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Root);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetBoxExtent(TriggerExtent);
	Trigger->SetRelativeLocation(FVector(0.0, 0.0, TriggerExtent.Z));

	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(Root);
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		Marker->SetStaticMesh(CylinderFinder.Object);
	}
	Marker->SetRelativeScale3D(FVector(0.2, 0.2, 3.0));
	Marker->SetRelativeLocation(FVector(0.0, 0.0, 150.0));

	ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> MatFinder(TEXT("/Game/Course/Materials/MI_Checkpoint.MI_Checkpoint"));
	if (MatFinder.Get())
	{
		Marker->SetMaterial(0, MatFinder.Get());
	}
}

void ACheckpoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Trigger->SetBoxExtent(TriggerExtent);
	Trigger->SetRelativeLocation(FVector(0.0, 0.0, TriggerExtent.Z));
}

FVector ACheckpoint::GetRespawnLocation() const
{
	return GetActorTransform().TransformPosition(RespawnOffset);
}

void ACheckpoint::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ACheckpoint::OnTriggerOverlap);
}

void ACheckpoint::OnTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character || !Character->IsPlayerControlled())
	{
		return;
	}
	if (UJumpCourseSubsystem* Course = GetWorld()->GetSubsystem<UJumpCourseSubsystem>())
	{
		const bool bNewCp = Course->SetCheckpoint(this);
		if (bNewCp) { JumpAudio::Play2D(this, TEXT("checkpoint"), 0.8f); }
		if (bNewCp && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.5f, FColor::Cyan, FString::Printf(TEXT("Checkpoint reached (%d)"), Order));
		}
	}
}