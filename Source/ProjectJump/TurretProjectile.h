// Slow, glowing bolt fired by TurretBot. Travels straight, hurts the player on contact, bursts on world geometry.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TurretProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;

UCLASS()
class PROJECTJUMP_API ATurretProjectile : public AActor
{
	GENERATED_BODY()

public:
	ATurretProjectile();
	virtual void Tick(float DeltaSeconds) override;

	/** Set by the turret right after spawning. */
	void Launch(const FVector& Direction, float InSpeed, float InDamage, float InLifetime, const FLinearColor& Color, UMaterialInterface* GlowMaterial, AActor* InShooter);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float Radius = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float KnockbackHorizontal = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Projectile")
	float KnockbackUp = 220.0f;

protected:
	void Burst(const FVector& At);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> Sphere;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Orb;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Tail;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Glow;

	FVector Velocity = FVector::ZeroVector;
	float Damage = 10.0f;
	float LifeLeft = 6.0f;
	TWeakObjectPtr<AActor> Shooter;
};
