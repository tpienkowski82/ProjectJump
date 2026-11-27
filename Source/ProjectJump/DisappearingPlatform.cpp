#include "DisappearingPlatform.h"
#include "JumpAudio.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "Components/StaticMeshComponent.h"

ADisappearingPlatform::ADisappearingPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	PlatformSize = FVector(250.0, 250.0, 40.0);
	SetDefaultMaterial(TEXT("/Game/Course/Materials/MI_Platform_Disappearing.MI_Platform_Disappearing"));
}

void ADisappearingPlatform::BeginPlay()
{
	Super::BeginPlay();
	UpdateState();
}

void ADisappearingPlatform::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateState();
}

void ADisappearingPlatform::UpdateState()
{
	const float Cycle = OnTime + OffTime;
	if (Cycle <= KINDA_SMALL_NUMBER || !GetWorld())
	{
		return;
	}

	float T = FMath::Fmod(GetWorld()->GetTimeSeconds() + StartOffset, Cycle);
	if (T < 0.0f)
	{
		T += Cycle;
	}

	const bool bWantSolid = T < OnTime;
	const bool bWarning = bWantSolid && bWarningFlash && (OnTime - T) < WarningTime;

	bool bWantShown = bWantSolid;
	if (bWarning)
	{
		// Blink: alternates every half flash period, counting from the start of the warning window.
		const float WarnElapsed = T - (OnTime - WarningTime);
		bWantShown = (FMath::FloorToInt(WarnElapsed * FlashesPerSecond * 2.0f) % 2) != 0;
	}

	if (!bStateInitialized || bWantSolid != bSolid)
	{
		bSolid = bWantSolid; if (bStateInitialized) { if (APawn* PP = UGameplayStatics::GetPlayerPawn(this, 0)) { if (FVector::DistSquared(PP->GetActorLocation(), GetActorLocation()) < FMath::Square(2500.0f)) { JumpAudio::PlayAt(this, bSolid ? TEXT("appear") : TEXT("disappear"), GetActorLocation(), 0.5f, 1.0f, 300.0f, 2000.0f); } } }
		Mesh->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (!bStateInitialized || bWantShown != bShown)
	{
		bShown = bWantShown;
		Mesh->SetVisibility(bShown);
	}
	SetPulse(bWarning ? 1.0f : 0.0f);
	bStateInitialized = true;
}