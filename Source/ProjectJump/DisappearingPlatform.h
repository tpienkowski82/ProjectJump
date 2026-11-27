#pragma once

#include "CoreMinimal.h"
#include "JumpPlatformBase.h"
#include "DisappearingPlatform.generated.h"

/**
 * A platform that cycles between solid/visible and hidden/non-solid using world time.
 * Because it is driven by world time + StartOffset, several platforms with staggered StartOffsets
 * stay perfectly in sync and make a Mega Man style appearing-block sequence.
 */
UCLASS()
class PROJECTJUMP_API ADisappearingPlatform : public AJumpPlatformBase
{
	GENERATED_BODY()

public:
	ADisappearingPlatform();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Seconds the platform is visible and solid each cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Disappearing", meta = (ClampMin = "0.1"))
	float OnTime = 2.4f;

	/** Seconds the platform is hidden and non-solid each cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Disappearing", meta = (ClampMin = "0.1"))
	float OffTime = 1.6f;

	/** Phase shift in seconds. Cycle starts "StartOffset" seconds in. For a wave of blocks use 0, -0.8, -1.6, ... (or Cycle - n*0.8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Disappearing")
	float StartOffset = 0.0f;

	/** Flash the platform during the last WarningTime seconds before it vanishes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warning")
	bool bWarningFlash = true;

	/** How many seconds before vanishing the flashing starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warning", meta = (ClampMin = "0.0", EditCondition = "bWarningFlash"))
	float WarningTime = 0.6f;

	/** Flashes per second during the warning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Warning", meta = (ClampMin = "1.0", EditCondition = "bWarningFlash"))
	float FlashesPerSecond = 6.0f;

private:
	void UpdateState();

	bool bSolid = true;
	bool bShown = true;
	bool bStateInitialized = false;
};