#pragma once

#include "CoreMinimal.h"
#include "JumpPlatformBase.h"
#include "CrumblingPlatform.generated.h"

enum class ECrumbleState : uint8
{
	Idle,
	Crumbling,
	Falling,
	Gone
};

/** A platform that shakes, then falls away shortly after the player lands on it, and respawns later. */
UCLASS()
class PROJECTJUMP_API ACrumblingPlatform : public AJumpPlatformBase
{
	GENERATED_BODY()

public:
	ACrumblingPlatform();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Seconds between the player landing on it and it dropping (it shakes meanwhile). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crumble", meta = (ClampMin = "0.0"))
	float CrumbleDelay = 0.7f;

	/** Shake amount (cm) while crumbling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crumble", meta = (ClampMin = "0.0"))
	float ShakeAmount = 3.0f;

	/** How long (seconds) the platform visibly falls before it is hidden. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crumble", meta = (ClampMin = "0.0"))
	float FallDuration = 1.0f;

	/** Seconds after it started falling until it comes back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crumble", meta = (ClampMin = "0.1"))
	float RespawnDelay = 4.0f;

private:
	ECrumbleState State = ECrumbleState::Idle;
	float StateTime = 0.0f;
	float FallSpeed = 0.0f;
	FVector HomeLocation = FVector::ZeroVector;
};