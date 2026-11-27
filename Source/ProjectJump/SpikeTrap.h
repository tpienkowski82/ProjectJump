// Spike strip: retracted -> warning (shaking stubs + flashing plate) -> spikes up -> retract. Place on part of a pad, never the whole width.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SpikeTrap.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class PROJECTJUMP_API ASpikeTrap : public AActor
{
	GENERATED_BODY()

public:
	ASpikeTrap();
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Strip size in cm (X = length, Y = width). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	FVector2D StripSize = FVector2D(300.0, 110.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float SpikeSpacing = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float SpikeHeight = 60.0f;

	/** Seconds the spikes stay hidden. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float DownTime = 2.0f;

	/** Warning time before they pop up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float WarnTime = 0.8f;

	/** Seconds the spikes stay up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float UpTime = 1.1f;

	/** Shifts this trap's cycle so neighbours are not in sync. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float StartOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float Damage = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float KnockbackHorizontal = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes")
	float KnockbackUp = 420.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes|Visual")
	TObjectPtr<UMaterialInterface> SpikeMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes|Visual")
	TObjectPtr<UMaterialInterface> PlateMaterial;

	/** Emissive material with a "Color" parameter for the warning strip. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spikes|Visual")
	TObjectPtr<UMaterialInterface> WarnMaterial;

protected:
	virtual void BeginPlay() override;
	void Rebuild();
	void SetExtension(float E);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Plate;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> WarnStrip;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> SpikeRoot;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Spikes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WarnMID;

	float Extension = 0.1f;
	uint8 LastPhase = 255;
};
