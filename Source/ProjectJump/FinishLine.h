#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FinishLine.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class USceneComponent;

/** Goal trigger. Touching it prints "Course complete" with the elapsed time on screen. */
UCLASS()
class PROJECTJUMP_API AFinishLine : public AActor
{
	GENERATED_BODY()

public:
	AFinishLine();
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Trigger half-size (cm). The box sits on top of the actor's location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Finish")
	FVector TriggerExtent = FVector(300.0, 300.0, 200.0);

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