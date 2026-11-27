#include "KillZone.h"
#include "JumpCourseSubsystem.h"
#include "ProjectJumpCharacter.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"

AKillZone::AKillZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	SetRootComponent(Zone);
	Zone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Zone->SetGenerateOverlapEvents(true);
	Zone->SetBoxExtent(ZoneExtent);
	Zone->ShapeColor = FColor::Red;
}

void AKillZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Zone->SetBoxExtent(ZoneExtent);
}

void AKillZone::BeginPlay()
{
	Super::BeginPlay();
	Zone->OnComponentBeginOverlap.AddDynamic(this, &AKillZone::OnZoneOverlap);
}

void AKillZone::OnZoneOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character || !Character->IsPlayerControlled())
	{
		return;
	}
	if (AProjectJumpCharacter* PJ = Cast<AProjectJumpCharacter>(Character))
	{
		PJ->KillInstantly();   // touching the water = instant death, respawn at the last checkpoint with full health
		return;
	}
	if (UJumpCourseSubsystem* Course = GetWorld()->GetSubsystem<UJumpCourseSubsystem>())
	{
		Course->RespawnCharacter(Character, ERespawnReason::Death);
	}
}