// Power-up pickups: speed boost / jump boost / health regen. Tweak per placed actor in the Details panel (category "PowerUp").
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "PowerUpPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UStaticMesh;
class USoundBase;

UENUM(BlueprintType)
enum class EPowerUpType : uint8
{
	SpeedBoost UMETA(DisplayName = "Speed Boost"),
	JumpBoost UMETA(DisplayName = "Jump Boost"),
	HealthRegen UMETA(DisplayName = "Health Regen")
};

UCLASS()
class PROJECTJUMP_API APowerUpPickup : public AActor
{
	GENERATED_BODY()

public:
	APowerUpPickup();
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Which boost this pickup grants. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp")
	EPowerUpType Type = EPowerUpType::SpeedBoost;

	/** Multiplier applied while the boost is active. 0 = use the default (speed x1.6, jump x1.5). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp", meta = (ClampMin = "0.0"))
	float Multiplier = 0.0f;

	/** Seconds the boost lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp", meta = (ClampMin = "0.1"))
	float Duration = 6.0f;

	/** HealthRegen: total HP restored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Health")
	float HealAmount = 40.0f;

	/** HealthRegen: seconds the healing is spread over (0 = instant). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Health")
	float HealOverTime = 2.5f;

	/** HealthRegen: leave the pickup alone while the player is at full health, so it is not wasted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Health")
	bool bOnlyWhenHurt = true;

	/** Seconds until the pickup reappears after being collected. <= 0 = one-shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp")
	float RespawnTime = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	float BobHeight = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	float BobSpeed = 2.0f;

	/** Degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	float SpinSpeed = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	FLinearColor SpeedColor = FLinearColor(1.0f, 0.55f, 0.02f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	FLinearColor JumpColor = FLinearColor(0.75f, 0.12f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	FLinearColor HealthColor = FLinearColor(0.15f, 1.0f, 0.3f);

	/** Emissive material with a vector parameter named "Color" (M_PowerUp). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PowerUp|Visual")
	TObjectPtr<USoundBase> PickupSound;

	float GetResolvedMultiplier() const;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void ReappearNow();
	void SetActive(bool bActive);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Spinner;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Visual;

	/** Second bar of the health "+" sign. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Visual2;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SpeedMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> JumpMesh;

	FTimerHandle RespawnTimer;
	float Clock = 0.0f;
	bool bCollected = false;
};
