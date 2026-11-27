#pragma once

#include "CoreMinimal.h"
#include "JumpPlatformBase.h"
#include "MovingPlatform.generated.h"

/** A platform that ping-pongs between its start location and a target offset. The character rides it. */
UCLASS()
class PROJECTJUMP_API AMovingPlatform : public AJumpPlatformBase
{
	GENERATED_BODY()

public:
	AMovingPlatform();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** End point relative to the platform's placed transform (drag the diamond widget in the viewport). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (MakeEditWidget = true))
	FVector TargetOffset = FVector(0.0, 800.0, 0.0);

	/** Travel speed in cm/second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "1.0"))
	float Speed = 250.0f;

	/** Seconds to wait at each end before heading back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0.0"))
	float PauseAtEnds = 1.0f;

	/** Seconds to wait after the game starts before the first move. Use to stagger several platforms. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0.0"))
	float InitialDelay = 0.0f;

	/** Ease in/out at the ends instead of constant speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	bool bEaseInOut = false;

private:
	FVector StartLocation = FVector::ZeroVector;
	FVector EndLocation = FVector::ZeroVector;
	float TravelLength = 0.0f;
	float Alpha = 0.0f;
	float Direction = 1.0f;
	float PauseRemaining = 0.0f;
};