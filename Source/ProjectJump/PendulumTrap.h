// Swinging log hung from a timber frame. The log swings along the actor's local X axis, the frame beam runs along local Y.
// Orient it so local X is ACROSS the path and local Y runs along it: the player times the crossing.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PendulumTrap.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

UCLASS()
class PROJECTJUMP_API APendulumTrap : public AActor
{
	GENERATED_BODY()

public:
	APendulumTrap();
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Rope length (pivot to log centre), cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float ArmLength = 380.0f;

	/** Swing amplitude in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float MaxAngle = 48.0f;

	/** Seconds for one full back-and-forth swing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum", meta = (ClampMin = "0.5"))
	float Period = 3.4f;

	/** Phase offset in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float PhaseOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float LogRadius = 34.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float LogLength = 240.0f;

	/** Height of the log's lowest point above the actor origin (pad surface). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float GroundClearance = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float Damage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float KnockbackHorizontal = 650.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum")
	float KnockbackUp = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum|Visual")
	TObjectPtr<UMaterialInterface> LogMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pendulum|Visual")
	TObjectPtr<UMaterialInterface> FrameMaterial;

protected:
	virtual void BeginPlay() override;
	void Rebuild();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Pivot;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Log;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> RopeA;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> RopeB;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PostA;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PostB;

	FVector PrevLogPos = FVector::ZeroVector;
	float PrevAngle = 0.0f;
	bool bHavePrev = false;
};
