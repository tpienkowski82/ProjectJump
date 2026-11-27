#pragma once

#include "CoreMinimal.h"
#include "JumpPlatformBase.h"
#include "RotatingPlatform.generated.h"

/** A platform that spins around an axis at a constant speed. The character rides it (CharacterMovement bases on the mesh). */
UCLASS()
class PROJECTJUMP_API ARotatingPlatform : public AJumpPlatformBase
{
	GENERATED_BODY()

public:
	ARotatingPlatform();
	virtual void Tick(float DeltaSeconds) override;

	/** Axis to spin around (does not need to be normalized). Default is Z (a flat spinning plate). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	FVector RotationAxis = FVector(0.0, 0.0, 1.0);

	/** Spin speed in degrees per second. Negative spins the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	float DegreesPerSecond = 45.0f;

	/** If true the axis is relative to the platform, otherwise it is a world-space axis. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rotation")
	bool bAxisInLocalSpace = true;
};