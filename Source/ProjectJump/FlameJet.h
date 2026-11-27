// Flame jet: idle -> pilot flicker (warning) -> burst of fire along local +X -> idle. Place at the EDGE of a pad so only part of it is covered.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlameJet.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class PROJECTJUMP_API AFlameJet : public AActor
{
	GENERATED_BODY()

public:
	AFlameJet();
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float IdleTime = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float WarnTime = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float BurstTime = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float StartOffset = 0.0f;

	/** Reach of the flame in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float FlameLength = 300.0f;

	/** Radius at the nozzle in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float FlameRadius = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float Damage = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float KnockbackHorizontal = 280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame")
	float KnockbackUp = 260.0f;

	/** Emissive material with a "Color" parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame|Visual")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flame|Visual")
	TObjectPtr<UMaterialInterface> BodyMaterial;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Nozzle;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Flame;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FlameCore;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlameMID;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMID;

	void SetFlameLength(float L, float Width);
	uint8 LastPhase = 255;
};
