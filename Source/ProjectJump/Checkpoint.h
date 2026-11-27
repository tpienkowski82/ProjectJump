#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Checkpoint.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USceneComponent;

/** Touch it and you will respawn here when you fall. Place the actor at the platform surface. */
UCLASS()
class PROJECTJUMP_API ACheckpoint : public AActor
{
	GENERATED_BODY()

public:
	ACheckpoint();
	virtual void OnConstruction(const FTransform& Transform) override;

	/** World location where the player's feet will be placed on respawn. */
	FVector GetRespawnLocation() const;

	/** Checkpoints only activate if their Order is >= the current one, so walking back does not undo progress. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	int32 Order = 0;

	/** Trigger volume half-size (cm). The box sits on top of the actor's location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FVector TriggerExtent = FVector(250.0, 250.0, 150.0);

	/** Offset from actor location where the player respawns (feet position). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FVector RespawnOffset = FVector(0.0, 0.0, 10.0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> Trigger;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Marker;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};