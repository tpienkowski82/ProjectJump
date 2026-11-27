// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Engine/TimerHandle.h"
#include "ProjectJumpPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class AProjectJumpPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	/** Dev tool: with -PJShots=x,y,z,pitch,yaw,roll;... -PJShotPath=C:/Temp/name the game takes HighResShots from those cameras, then quits. */
	void ShotTick();
	TArray<FString> ShotSpecs;
	FString ShotPath;
	int32 ShotIndex = 0;
	int32 ShotPhase = 0;
	double ShotStartTime = 0.0;
	FTimerHandle ShotTimer;
	AActor* ShotCamera = nullptr;

	/** Dev tool: -PJCharShots runs a scripted close-up sequence with the player camera (idle behind, turned, running, jumping). */
	void CharShotTick();
	FTimerHandle CharShotTimer;
	double CharT0 = -1.0;
	float CharYaw0 = 0.f;
	int32 CharStep = 0;

	/** Dev tool: -PJInputTest injects real key presses (W, then Left Shift) through the input stack and logs speed/velocity as PJINPUT. */
	void InputTestTick();
	FTimerHandle InputTestTimer;
	double InputT0 = -1.0;
	FTimerHandle HealthTestTimer;
	double HealthT0 = -1.0;
	int32 HealthStep = 0;
	double FrameAccum = 0.0; int32 FrameCount = 0; float WorstFrame = 0.f;
	/** Dev tool: -PJHealthTest drives damage/heal/death/turret/spike checks and logs PJHEALTHTEST + PJFPS. */
	void HealthTestTick();
	int32 InputStep = 0;

public:
	/** Esc / P: opens or closes the in-course pause menu (Resume, Settings, Main Menu, Quit). */
	void TogglePauseMenu();

protected:
	/** Dev tool: -PJWaterTest drops the player into the lake three times and logs the respawns. */
	void WaterTestTick();
	FTimerHandle WaterTimer;
	double WaterT0 = -1.0;
	int32 WaterStep = 0;

	/** Dev tool: -PJMenuTest opens the pause menu through the real Esc key, takes a screenshot, resumes, then quits. */
	void CourseMenuTestTick();
	FTimerHandle CourseMenuTimer;
	double CourseMenuT0 = -1.0;
	int32 CourseMenuStep = 0;

};

