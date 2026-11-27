#include "FinishLine.h"
#include "JumpCourseSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"

AFinishLine::AFinishLine()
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
	Marker->SetRelativeScale3D(FVector(0.4, 0.4, 5.0));
	Marker->SetRelativeLocation(FVector(0.0, 0.0, 250.0));

	ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> MatFinder(TEXT("/Game/Course/Materials/MI_Finish.MI_Finish"));
	if (MatFinder.Get())
	{
		Marker->SetMaterial(0, MatFinder.Get());
	}
}

void AFinishLine::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Trigger->SetBoxExtent(TriggerExtent);
	Trigger->SetRelativeLocation(FVector(0.0, 0.0, TriggerExtent.Z));
}

void AFinishLine::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AFinishLine::OnTriggerOverlap);
}

void AFinishLine::OnTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character || !Character->IsPlayerControlled())
	{
		return;
	}
	if (UJumpCourseSubsystem* Course = GetWorld()->GetSubsystem<UJumpCourseSubsystem>())
	{
		Course->CompleteCourse();
	}
}