// Turret bot: tracks the player inside Range with line of sight, telegraphs with a red pulse + charge whine, then fires a slow, dodgeable bolt.
// Every number is editable per placed actor (category "Turret").
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TurretBot.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ATurretProjectile;

UCLASS()
class PROJECTJUMP_API ATurretBot : public AActor
{
	GENERATED_BODY()

public:
	ATurretBot();
	virtual void Tick(float DeltaSeconds) override;

	/** Seconds between shots (lower = harder). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret", meta = (ClampMin = "0.3"))
	float FireInterval = 3.5f;

	/** Red warning time between "locking on" and the shot. The aim freezes during the last LockTime of it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret", meta = (ClampMin = "0.1"))
	float TelegraphTime = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret", meta = (ClampMin = "0.0"))
	float LockTime = 0.3f;

	/** Detection range (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float Range = 2600.0f;

	/** Never shoots a target closer than this (cm), so it cannot point-blank you. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float MinRange = 250.0f;

	/** Bolt speed (cm/s). Slow bolts can be seen and jumped / side-stepped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float ProjectileSpeed = 650.0f;

	/** HP taken per hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float Damage = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float ProjectileLifetime = 6.0f;

	/** 0 = aim where you are now, 1 = lead your current velocity perfectly. Keep low so it stays fair. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AimLead = 0.0f;

	/** Head turn speed (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float TurnRate = 110.0f;

	/** Extra shots fired back-to-back each time (0 = single shot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret", meta = (ClampMin = "0"))
	int32 ExtraBurstShots = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float BurstGap = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	bool bRequireLineOfSight = true;

	/** Seconds before the very first shot after the player comes into view. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	float FirstShotDelay = 1.2f;

	/** If set, FireInterval / ProjectileSpeed / TelegraphTime / Damage / bursts are overridden at BeginPlay by a curve of this turret's height (Z): Low values at AltLowZ, High values at AltHighZ. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	bool bAltitudeScaling = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float AltLowZ = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float AltHighZ = 17500.0f;
	/** Shape of the curve: alpha = pow(clamp01((Z-AltLowZ)/(AltHighZ-AltLowZ)), Exponent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float CurveExponent = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float IntervalLow = 1.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float IntervalHigh = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float SpeedLow = 1050.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float SpeedHigh = 1600.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float TelegraphLow = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float TelegraphHigh = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float DamageLow = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float DamageHigh = 13.0f;
	/** alpha thresholds above which the turret fires 1 / 2 extra shots per volley. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float BurstAlpha1 = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Altitude")
	float BurstAlpha2 = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Visual")
	FLinearColor BoltColor = FLinearColor(1.0f, 0.28f, 0.04f);

	/** Emissive material with a "Color" vector parameter (M_PowerUp / crystal). Set by the build script. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Visual")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	/** Optional body material (dark metal / stone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Visual")
	TObjectPtr<UMaterialInterface> BodyMaterial;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	bool HasLineOfSight(const FVector& From, AActor* Target) const;
	void Fire();
	void ApplyAltitudeCurve();
	void SetEyeColor(const FLinearColor& C, float Intensity);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> HeadPivot;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Barrel;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Eye;
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> EyeLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EyeMID;

	enum class EState : uint8 { Idle, Tracking, Telegraph, Cooldown };
	EState State = EState::Idle;
	float StateTime = 0.0f;
	float CooldownLeft = 0.0f;
	int32 BurstLeft = 0;
	float BurstTimer = 0.0f;
	FVector LockedAim = FVector::ForwardVector;
	bool bAimLocked = false;
	float YawNow = 0.0f, PitchNow = 0.0f;
	float MuzzleFlash = 0.0f;
	int32 ShotsFired = 0;
};
