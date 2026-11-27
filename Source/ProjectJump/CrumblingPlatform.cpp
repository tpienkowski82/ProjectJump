#include "CrumblingPlatform.h"
#include "JumpAudio.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

ACrumblingPlatform::ACrumblingPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	PlatformSize = FVector(300.0, 300.0, 40.0);
	SetDefaultMaterial(TEXT("/Game/Course/Materials/MI_Platform_Crumbling.MI_Platform_Crumbling"));
}

void ACrumblingPlatform::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	State = ECrumbleState::Idle;
}

void ACrumblingPlatform::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	switch (State)
	{
	case ECrumbleState::Idle:
	{
		ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
		if (Player && Player->GetCharacterMovement()->IsMovingOnGround() && Player->GetMovementBase() == Mesh)
		{
			State = ECrumbleState::Crumbling; JumpAudio::PlayAt(this, TEXT("crumble"), GetActorLocation(), 0.8f, 1.0f, 300.0f, 2200.0f);
			StateTime = 0.0f;
		}
		break;
	}
	case ECrumbleState::Crumbling:
	{
		StateTime += DeltaSeconds;
		SetActorLocation(HomeLocation + FMath::VRand() * ShakeAmount);
		SetPulse(0.5f + 0.5f * FMath::Sin(StateTime * 40.0f));
		if (StateTime >= CrumbleDelay)
		{
			SetActorLocation(HomeLocation);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SetPulse(1.0f);
			State = ECrumbleState::Falling;
			StateTime = 0.0f;
			FallSpeed = 0.0f;
		}
		break;
	}
	case ECrumbleState::Falling:
	{
		StateTime += DeltaSeconds;
		FallSpeed += 980.0f * DeltaSeconds;
		AddActorWorldOffset(FVector(0.0, 0.0, -FallSpeed * DeltaSeconds));
		if (StateTime >= FallDuration)
		{
			Mesh->SetVisibility(false);
			State = ECrumbleState::Gone;
		}
		break;
	}
	case ECrumbleState::Gone:
	{
		StateTime += DeltaSeconds;
		if (StateTime >= RespawnDelay)
		{
			SetActorLocation(HomeLocation);
			Mesh->SetVisibility(true);
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			SetPulse(0.0f);
			State = ECrumbleState::Idle;
		}
		break;
	}
	}
}