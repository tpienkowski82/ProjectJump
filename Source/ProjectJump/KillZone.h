#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KillZone.generated.h"

class UBoxComponent;

/** Invisible volume. Touching it (the lake surface / anything lethal) kills the player instantly; they respawn at the last checkpoint with full health. */
UCLASS()
class PROJECTJUMP_API AKillZone : public AActor
{
	GENERATED_BODY()

public:
	AKillZone();
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Half-size of the volume in cm. Make it big and place it under the whole course. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KillZone")
	FVector ZoneExtent = FVector(10000.0, 10000.0, 200.0);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> Zone;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnZoneOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};