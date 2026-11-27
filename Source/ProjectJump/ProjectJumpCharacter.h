// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "PowerUpPickup.h"
#include "ProjectJumpCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UPrimitiveComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AProjectJumpCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AProjectJumpCharacter();

	/** Tron look: applied to every mesh material slot at BeginPlay (leave empty to keep the Blueprint's materials). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tron")
	TObjectPtr<class UMaterialInterface> TronMaterial;

	/** One-switch fallback: when true, ignore the Quaternius model and use the original Quinn mannequin (ABP_Unarmed) with the Tron glow material. Default false. Can also be flipped by launching with -PJMannequin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tron")
	bool bUseMannequinFallback = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** Spawns the MetaHuman (BP_MHC_Climber) driven by a hidden Manny running ABP_Unarmed. False = keep the current mesh. */
	bool SetupMetaHuman();
	UPROPERTY(Transient) TObjectPtr<AActor> MetaHumanActor;

public:	

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	// ---------------------------------------------------------------- sprint + power-ups
	/** Walk speed in cm/s. <= 0 = take MaxWalkSpeed from the movement component at BeginPlay (500 by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint")
	float WalkSpeed = 500.0f;

	/** Speed while Left Shift / gamepad left-stick click is held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint")
	float SprintSpeed = 850.0f;

	/** How fast MaxWalkSpeed eases toward its target (higher = snappier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint")
	float SpeedInterpRate = 5.0f;

	/** Hard cap on speed after sprint x speed-boost stacking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprint")
	float MaxCombinedSpeed = 1300.0f;

	/** Sprint input (created at runtime in SetupPlayerInputComponent: Left Shift + Gamepad left thumbstick click). */
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category="Input")
	TObjectPtr<UInputMappingContext> SprintContext;

	UFUNCTION(BlueprintPure, Category="Sprint")
	bool IsSprinting() const { return bSprinting; }

	UFUNCTION(BlueprintCallable, Category="Sprint")
	void SprintStart();

	UFUNCTION(BlueprintCallable, Category="Sprint")
	void SprintEnd();

	/** Grant a timed boost. Re-collecting the same type refreshes the timer and keeps the stronger multiplier. */
	UFUNCTION(BlueprintCallable, Category="PowerUp")
	void ApplyBoost(EPowerUpType Type, float Multiplier, float Duration);

	/** Remove every boost immediately (called on respawn / death). */
	UFUNCTION(BlueprintCallable, Category="PowerUp")
	void ClearBoosts();

	virtual void Tick(float DeltaSeconds) override;

	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnJumped_Implementation() override;

	// ---------------------------------------------------------------- health
	/** Starting / maximum hit points. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health", meta=(ClampMin="1"))
	float MaxHealth = 100.0f;

	/** Current hit points (0 = dead -> respawn at the last checkpoint with full health). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Health")
	float Health = 100.0f;

	/** HP lost when falling off the course and respawning. A fall can never kill you outright: it leaves at least 1 HP. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	float FallDamage = 10.0f;

	/** Seconds of damage immunity after being hit (stops spikes / flames from chain-hitting). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	float InvulnTime = 0.8f;

	/** Seconds of immunity after respawning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	float RespawnInvulnTime = 1.5f;

	/** Hurt the player. Returns the damage actually dealt (0 while invulnerable). Knockback pushes away from FromLocation (horizontal) and up. */
	UFUNCTION(BlueprintCallable, Category="Health")
	float ApplyHazardDamage(float Amount, FVector FromLocation, float KnockbackHorizontal = 0.0f, float KnockbackUp = 0.0f);

	/** Heal Amount HP, instantly (OverSeconds <= 0) or spread over OverSeconds. */
	UFUNCTION(BlueprintCallable, Category="Health")
	void Heal(float Amount, float OverSeconds = 0.0f);

	/** Back to full health with a short spawn protection. */
	UFUNCTION(BlueprintCallable, Category="Health")
	void ResetHealth();

	/** Called by the course when you fall off: costs FallDamage (never lethal). */
	void ApplyFallPenalty();

	/** Water / lethal volumes: dies right now regardless of health or spawn protection, then respawns at the last checkpoint with full health. */
	void KillInstantly();

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealthFraction() const { return MaxHealth > 0.0f ? FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f) : 0.0f; }

	UFUNCTION(BlueprintPure, Category="Health")
	bool IsDead() const { return Health <= 0.0f; }

	/** HUD helpers (0..1 flashes, seconds left). */
	float GetDamageFlash() const { return DamageFlash; }
	float GetHealFlash() const { return HealFlash; }
	float GetDeathMessageTime() const { return DeathMessageTime; }
	float GetPendingHeal() const { return HealPool; }
	float GetSpeedBoostLeft() const { return SpeedTimeLeft; }
	float GetJumpBoostLeft() const { return JumpTimeLeft; }
	float GetSpeedMult() const { return SpeedMult; }
	float GetJumpMult() const { return JumpMult; }
	void ShowDeathMessage() { DeathMessageTime = 2.2f; }
	void TriggerDamageFlash(float Strength) { DamageFlash = FMath::Max(DamageFlash, Strength); }

	// ---------------------------------------------------------------- ledge grab + mantle
	/** Master switch for grabbing ledges after a missed jump. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	bool bLedgeGrabEnabled = true;

	/** How far (cm, measured from the capsule edge) in the travel direction the wall probe reaches. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge", meta=(ClampMin="10"))
	float LedgeReach = 60.0f;

	/** Lowest ledge top (cm above the feet) that can be grabbed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeMinHeightAboveFeet = 90.0f;

	/** Highest ledge top (cm above the feet) that can be grabbed (a bit more than the capsule height = arms stretched up). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeMaxHeightAboveFeet = 235.0f;

	/** Grabbing is only allowed while the vertical speed is at most this (falling, or close to the jump apex). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeMaxRiseSpeed = 120.0f;

	/** Without move input the character must still be drifting toward the wall at this horizontal speed (cm/s) to grab. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeMinApproachSpeed = 80.0f;

	/** While hanging, the top of the capsule sits this far below the ledge top (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeHangGap = 10.0f;

	/** Gap between the capsule and the wall face while hanging (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeWallGap = 4.0f;

	/** Seconds to snap from where you grabbed to the hanging pose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeSnapTime = 0.12f;

	/** true = climb up automatically after LedgeAutoPullUpDelay; false = wait for Jump or forward. Jump / forward always pull up; back / S / C / Ctrl / gamepad B always drops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	bool bLedgeAutoPullUp = true;

	/** Hang time before the automatic pull-up starts (seconds, after the snap). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeAutoPullUpDelay = 0.4f;

	/** Duration of the mantle (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge", meta=(ClampMin="0.1"))
	float LedgePullUpDuration = 0.5f;

	/** How far past the ledge edge the capsule centre ends up on top (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeStandInset = 52.0f;

	/** Seconds after letting go before the next grab is allowed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeRegrabCooldown = 0.5f;

	/** Seconds after (re)spawning during which grabbing is disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ledge")
	float LedgeSpawnLockout = 1.0f;

	UFUNCTION(BlueprintPure, Category="Ledge")
	bool IsLedgeHanging() const { return LedgeState == ELedgeState::Hanging; }

	UFUNCTION(BlueprintPure, Category="Ledge")
	bool IsLedgeBusy() const { return LedgeState != ELedgeState::None; }

	virtual void Jump() override;

	int32 LedgeGrabCount = 0;
	int32 LedgePullCount = 0;

protected:
	enum class ELedgeState : uint8 { None, Hanging, Pulling };
	ELedgeState LedgeState = ELedgeState::None;
	TWeakObjectPtr<UPrimitiveComponent> LedgeComp;
	FVector LedgeStartLocal = FVector::ZeroVector, LedgeHangLocal = FVector::ZeroVector, LedgeStandLocal = FVector::ZeroVector, LedgePullFromLocal = FVector::ZeroVector, LedgeFaceLocal = FVector::ForwardVector;
	float LedgeTime = 0.0f, LedgeCooldown = 0.0f, LedgeSavedGravity = 1.0f;
	bool bLedgePullRequested = false;
	FVector2D LedgeMoveInput = FVector2D::ZeroVector;
	bool TryLedgeGrab();
	void TickLedge(float DeltaSeconds);
	void ReleaseLedge(bool bDropped);
	FVector LedgeInputWorld() const;
	// scripted test (-PJLedgeTest)
	void LedgeTestTick(float DeltaSeconds);
	int32 LtStep = 0, LtGrabBase = 0, LtPullBase = 0;
	float LtTime = 0.0f, LtT0 = 0.0f, LtHangSeen = -1.0f;
	TWeakObjectPtr<AActor> LtBoxA, LtBoxB, LtBoxC;
	FVector LtAnchor = FVector::ZeroVector;
	float LtYaw = 0.0f;
	int32 LtD = 0;
	bool LtJumped = false;
	float LtJumpT = 0.0f;
	TWeakObjectPtr<AActor> LtBoxD1, LtBoxD2;
	bool LtLoggedHang = false, LtPulled = false;
protected:
	void Die();

	bool bSprinting = false;
	// hold-to-repeat jump (bunny hop)
	bool bJumpHeld = false;
	float GroundedTime = 0.0f;
	int32 JumpCount = 0;
	void JumpPressed();
	void JumpReleased();
	void AutoJumpTestTick(float DeltaSeconds);
	float BaseJumpZ = 500.0f;
	float SpeedMult = 1.0f, SpeedTimeLeft = 0.0f;
	float JumpMult = 1.0f, JumpTimeLeft = 0.0f;

	float InvulnLeft = 0.0f;
	float DamageFlash = 0.0f;
	float HealFlash = 0.0f;
	float DeathMessageTime = 0.0f;
	float HealPool = 0.0f, HealRate = 0.0f;
	float StepAccum = 0.0f;
	float PrevVelZ = 0.0f;
	bool bHealthInit = false;

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};
