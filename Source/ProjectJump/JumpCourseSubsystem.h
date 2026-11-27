#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "JumpCourseSubsystem.generated.h"

class ACheckpoint;
class ACharacter;

/** Why the player is being sent back to the checkpoint. */
enum class ERespawnReason : uint8
{
	Fall,   // fell off / below the course: costs a little health (never lethal)
	Death,  // health reached 0: full health on respawn
	Debug   // no penalty
};

/** Per-level game state: active checkpoint, run timer, deaths. Created automatically in game/PIE worlds. */
UCLASS()
class PROJECTJUMP_API UJumpCourseSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Returns true if this checkpoint became the active one. */
	bool SetCheckpoint(ACheckpoint* Checkpoint);

	/** Teleports the character to the last checkpoint (or the player start) and stops its movement. */
	void RespawnCharacter(ACharacter* Character, ERespawnReason Reason = ERespawnReason::Fall);

	void CompleteCourse();

	float GetElapsedSeconds() const;

	int32 GetFalls() const { return Falls; }
	int32 GetDeaths() const { return Deaths; }

	/** The course climbs, so the big KillZone under the lake is too far away at altitude: respawn when the player is this far (cm) below the active checkpoint. */
	UPROPERTY(EditAnywhere, Category="Course")
	float FallRespawnDepth = 1300.0f;

	/** Absolute safety net: if the player is ever below this world Z (the water kill volume failed to trigger) they die and respawn. The lake surface is at -520. */
	UPROPERTY(EditAnywhere, Category="Course")
	float SafetyKillZ = -900.0f;

private:
	void CheckFallDepth();
	void RunFoliageAudit();
	FTimerHandle AuditTimer;
	FTimerHandle FallTimer;
	TWeakObjectPtr<ACheckpoint> ActiveCheckpoint;
	int32 ActiveOrder = -1;
	FTransform PlayerStartTransform = FTransform::Identity;
	bool bHasPlayerStart = false;
	double StartTimeSeconds = 0.0;
	bool bCompleted = false;
	int32 Falls = 0;
	int32 Deaths = 0;
};
