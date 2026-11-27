// Copyright Epic Games, Inc. All Rights Reserved.


#include "ProjectJumpPlayerController.h"
#include "JumpAudio.h"
#include "JumpHUD.h"
#include "PJMenu.h"
#include "PJSettings.h"
#include "UnrealClient.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "ProjectJump.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Camera/CameraActor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/App.h"
#include "TimerManager.h"
#include "ProjectJumpCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerInput.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#include "EngineUtils.h"
#include "Checkpoint.h"
#endif

void AProjectJumpPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		ClientSetHUD(AJumpHUD::StaticClass());
		PJSettings::Load();
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
		SetPause(false);
		JumpAudio::PlayMusic(this, TEXT("music_course"), 0.32f);
	}

	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("PJWaterTest")))
	{
		WaterT0 = FPlatformTime::Seconds();
		GetWorldTimerManager().SetTimer(WaterTimer, this, &AProjectJumpPlayerController::WaterTestTick, 0.1f, true);
	}
	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("PJMenuTest")))
	{
		CourseMenuT0 = FPlatformTime::Seconds();
		GetWorldTimerManager().SetTimer(CourseMenuTimer, this, &AProjectJumpPlayerController::CourseMenuTestTick, 0.2f, true);
	}

	FString ShotArg;
	if (IsLocalPlayerController() && FParse::Value(FCommandLine::Get(), TEXT("PJShots="), ShotArg, false))
	{
		ShotArg.ParseIntoArray(ShotSpecs, TEXT(";"));
		FParse::Value(FCommandLine::Get(), TEXT("PJShotPath="), ShotPath, false);
		if (ShotPath.IsEmpty())
		{
			ShotPath = TEXT("C:/Temp/pjshot");
		}
		ShotStartTime = FPlatformTime::Seconds();
		ConsoleCommand(TEXT("DisableAllScreenMessages"));
		GetWorldTimerManager().SetTimer(ShotTimer, this, &AProjectJumpPlayerController::ShotTick, 1.0f, true);
	}

	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("PJCharShots")))
	{
		FParse::Value(FCommandLine::Get(), TEXT("PJShotPath="), ShotPath, false);
		if (ShotPath.IsEmpty())
		{
			ShotPath = TEXT("C:/Temp/pjchar");
		}
		ShotStartTime = FPlatformTime::Seconds();
		ConsoleCommand(TEXT("DisableAllScreenMessages"));
		GetWorldTimerManager().SetTimer(CharShotTimer, this, &AProjectJumpPlayerController::CharShotTick, 0.1f, true);
	}

	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("PJHealthTest")))
	{
		HealthT0 = FPlatformTime::Seconds();
		GetWorldTimerManager().SetTimer(HealthTestTimer, this, &AProjectJumpPlayerController::HealthTestTick, 0.001f, true);
	}

	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("PJInputTest")))
	{
		InputT0 = FPlatformTime::Seconds();
		GetWorldTimerManager().SetTimer(InputTestTimer, this, &AProjectJumpPlayerController::InputTestTick, 0.1f, true);
	}

	// only spawn touch controls on local player controllers
	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogProjectJump, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AProjectJumpPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (IsLocalPlayerController() && InputComponent)
	{
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AProjectJumpPlayerController::TogglePauseMenu);
		InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AProjectJumpPlayerController::TogglePauseMenu);
	}

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool AProjectJumpPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AProjectJumpPlayerController::ShotTick()
{
	const double Elapsed = FPlatformTime::Seconds() - ShotStartTime;
	if (Elapsed > 240.0)
	{
		ConsoleCommand(TEXT("quit"));
		return;
	}
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		return;
	}
#endif
	if (Elapsed < 40.0)
	{
		return;
	}
	if (ShotIndex >= ShotSpecs.Num())
	{
		ConsoleCommand(TEXT("quit"));
		return;
	}
	if (ShotPhase == 0)
	{
		TArray<FString> V;
		ShotSpecs[ShotIndex].ParseIntoArray(V, TEXT(","));
		if (V.Num() >= 6)
		{
			const FVector Loc(FCString::Atod(*V[0]), FCString::Atod(*V[1]), FCString::Atod(*V[2]));
			const FRotator Rot(FCString::Atod(*V[3]), FCString::Atod(*V[4]), FCString::Atod(*V[5]));
			if (!ShotCamera)
			{
				ShotCamera = GetWorld()->SpawnActor<ACameraActor>(Loc, Rot);
			}
			else
			{
				ShotCamera->SetActorLocationAndRotation(Loc, Rot);
			}
			SetViewTarget(ShotCamera);
		}
		ShotPhase = 1;
		return;
	}
	if (ShotPhase == 1)
	{
		ShotPhase = 2;
		return;
	}
	ConsoleCommand(FString::Printf(TEXT("HighResShot 1600x900 filename=\"%s_%d.png\""), *ShotPath, ShotIndex + 1));
	++ShotIndex;
	ShotPhase = 0;
}
void AProjectJumpPlayerController::CharShotTick()
{
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - ShotStartTime;
	if (Elapsed > 240.0)
	{
		ConsoleCommand(TEXT("quit"));
		return;
	}
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		return;
	}
#endif
	AProjectJumpCharacter* Char = Cast<AProjectJumpCharacter>(GetPawn());
	if (Elapsed < 40.0 || !Char)
	{
		return;
	}
	if (CharT0 < 0.0)
	{
		CharT0 = Now;
		CharYaw0 = GetControlRotation().Yaw;
		Char->GetCameraBoom()->TargetArmLength = 230.f;
		SetControlRotation(FRotator(-8.f, CharYaw0, 0.f));
	}
	const double T = Now - CharT0;
	auto Shoot = [this, Char](int32 Idx)
	{
		{ USkeletalMeshComponent* M = Char->GetMesh(); UE_LOG(LogTemp, Warning, TEXT("PJDIAG shot %d pawn=%s mesh=%s vis=%d hidden=%d bounds=%s ext=%s head=%s hips=%s scale=%s"), Idx, *Char->GetActorLocation().ToString(), *M->GetComponentLocation().ToString(), (int32)M->IsVisible(), (int32)Char->IsHidden(), *M->Bounds.Origin.ToString(), *M->Bounds.BoxExtent.ToString(), *M->GetSocketLocation(TEXT("Head")).ToString(), *M->GetSocketLocation(TEXT("Hips")).ToString(), *M->GetComponentScale().ToString()); }
		ConsoleCommand(FString::Printf(TEXT("HighResShot 1600x900 filename=\"%s_%d.png\""), *ShotPath, Idx));
	};
	auto Step = [this, T](int32 Idx, double At) { if (CharStep == Idx && T >= At) { ++CharStep; return true; } return false; };

	if (Step(0, 2.5)) { Shoot(1); }                                               // idle, behind
	else if (Step(1, 3.0)) { SetControlRotation(FRotator(-5.f, CharYaw0 + 145.f, 0.f)); }  // swing around to the front
	else if (Step(2, 5.0)) { Shoot(2); }                                          // idle, front three-quarter
	else if (Step(3, 5.5)) { SetControlRotation(FRotator(-8.f, CharYaw0, 0.f)); }
	else if (Step(4, 8.0)) { Shoot(3); }                                          // mid-run (movement below)
	else if (Step(5, 8.5)) { Shoot(5); }                                          // mid-run, a bit later
	else if (Step(6, 10.0)) { Char->Jump(); }
	else if (Step(7, 10.4)) { Shoot(4); }                                         // mid-jump
	else if (Step(8, 13.0)) { ConsoleCommand(TEXT("quit")); }

	// self-test of sprint + power-up boosts (logged as PJTEST, checked by the build scripts)
	{
		static bool bA = false, bB = false, bC = false, bD = false;
		UCharacterMovementComponent* CMC = Char->GetCharacterMovement();
		if (T >= 6.0 && !bA) { bA = true; UE_LOG(LogTemp, Warning, TEXT("PJTEST base speed %.0f jumpZ %.0f"), CMC->MaxWalkSpeed, CMC->JumpZVelocity); Char->SprintStart(); Char->ApplyBoost(EPowerUpType::SpeedBoost, 1.6f, 3.0f); Char->ApplyBoost(EPowerUpType::JumpBoost, 1.5f, 3.0f); }
		if (T >= 8.0 && !bB) { bB = true; UE_LOG(LogTemp, Warning, TEXT("PJTEST sprint+speed+jump boost: speed %.0f jumpZ %.0f"), CMC->MaxWalkSpeed, CMC->JumpZVelocity); }
		if (T >= 9.2 && !bC) { bC = true; Char->SprintEnd(); }
		if (T >= 11.5 && !bD) { bD = true; UE_LOG(LogTemp, Warning, TEXT("PJTEST after expiry + sprint release: speed %.0f jumpZ %.0f"), CMC->MaxWalkSpeed, CMC->JumpZVelocity); Char->ApplyBoost(EPowerUpType::SpeedBoost, 1.6f, 30.0f); Char->ClearBoosts(); UE_LOG(LogTemp, Warning, TEXT("PJTEST after ClearBoosts (respawn path): speed %.0f jumpZ %.0f"), CMC->MaxWalkSpeed, CMC->JumpZVelocity); }
	}
	if (T >= 5.5 && T < 9.5)
	{
		Char->AddMovementInput(FRotationMatrix(FRotator(0.f, CharYaw0, 0.f)).GetUnitAxis(EAxis::X), 1.0f);
	}
}



void AProjectJumpPlayerController::InputTestTick()
{
	const double T = FPlatformTime::Seconds() - InputT0;
	AProjectJumpCharacter* Char = Cast<AProjectJumpCharacter>(GetPawn());
	if (!Char) { return; }
	UCharacterMovementComponent* CMC = Char->GetCharacterMovement();
	auto Log = [&](const TCHAR* Tag)
	{
		UE_LOG(LogTemp, Warning, TEXT("PJINPUT %s: t=%.1f MaxWalkSpeed=%.0f speed2D=%.0f sprintHeld=%d pos=(%.0f,%.0f,%.0f) pawn=%s"), Tag, T, CMC->MaxWalkSpeed, Char->GetVelocity().Size2D(), (int32)Char->IsSprinting(), Char->GetActorLocation().X, Char->GetActorLocation().Y, Char->GetActorLocation().Z, *GetNameSafe(Char->GetClass()));
	};
	auto Key = [&](const FKey& K, bool bDown) { InputKey(FInputKeyParams(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.0 : 0.0, false)); };
	if (InputStep == 0 && T >= 4.0) { ++InputStep; Log(TEXT("idle")); if (UEnhancedInputLocalPlayerSubsystem* S = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer())) { UE_LOG(LogTemp, Warning, TEXT("PJINPUT HasSprintContext=%d"), (int32)(Char->SprintContext && S->HasMappingContext(Char->SprintContext))); } Key(EKeys::W, true); }
	else if (InputStep == 1 && T >= 6.0) { ++InputStep; Log(TEXT("walking (W held)")); Key(EKeys::LeftShift, true); }
	else if (InputStep == 2 && T >= 6.4) { ++InputStep; Log(TEXT("shift just pressed")); }
	else if (InputStep == 3 && T >= 8.0) { ++InputStep; Log(TEXT("sprinting (W+Shift held)")); Key(EKeys::LeftShift, false); }
	else if (InputStep == 4 && T >= 10.0) { ++InputStep; Log(TEXT("shift released")); Key(EKeys::W, false); }
	else if (InputStep == 5 && T >= 11.0) { ++InputStep; Log(TEXT("stopped")); ConsoleCommand(TEXT("quit")); }
}

void AProjectJumpPlayerController::HealthTestTick()
{
	AProjectJumpCharacter* C = Cast<AProjectJumpCharacter>(GetPawn());
	const double T = FPlatformTime::Seconds() - HealthT0;
	const float Dt = FApp::GetDeltaTime();
	static int32 SlowFrames = 0;
	if (T > 12.0) { FrameAccum += Dt; ++FrameCount; WorstFrame = FMath::Max(WorstFrame, Dt); if (Dt > 0.05f) { ++SlowFrames; } }
	if (!C) { return; }
	auto Log = [&](const TCHAR* Msg) { UE_LOG(LogTemp, Warning, TEXT("PJHEALTHTEST t=%.1f %s hp=%.0f/%.0f pos=(%.0f,%.0f,%.0f)"), T, Msg, C->Health, C->MaxHealth, C->GetActorLocation().X, C->GetActorLocation().Y, C->GetActorLocation().Z); };
	auto Tele = [&](const FVector& P) { C->TeleportTo(P, C->GetActorRotation()); C->GetCharacterMovement()->Velocity = FVector::ZeroVector; };
	struct FStep { double At; int32 Id; };
	static const FStep Steps[] = { {4,1},{6,2},{8,3},{9,4},{10.5,5},{12,6},{13,7},{26,8},{30,9},{40,10},{41,11} };
	if (HealthStep < UE_ARRAY_COUNT(Steps) && T >= Steps[HealthStep].At)
	{
		switch (Steps[HealthStep].Id)
		{
		case 1: Log(TEXT("before damage")); C->ApplyHazardDamage(30.f, C->GetActorLocation() + FVector(100,0,0), 300.f, 200.f); break;
		case 2: Log(TEXT("after damage 30")); C->Heal(40.f, 2.5f); break;
		case 3: Log(TEXT("after regen (+40 over 2.5s)")); C->ApplyHazardDamage(80.f, C->GetActorLocation() + FVector(100,0,0), 0.f, 0.f); break;
		case 4: Log(TEXT("after 80 damage")); C->ApplyHazardDamage(80.f, C->GetActorLocation() + FVector(100,0,0), 0.f, 0.f); break;
		case 5: Log(TEXT("lethal hit applied (expect respawn full hp)")); break;
		case 6: Log(TEXT("post-respawn")); break;
		case 7: Tele(FVector(3210.f, -1500.f, 230.f)); Log(TEXT("teleported to CP1 pad, turret test (13s)")); break;
		case 8: Log(TEXT("after turret exposure")); Tele(FVector(5360.f, -1590.f, 290.f)); break;
		case 9: Log(TEXT("on spike strip pad")); break;
		case 10: Log(TEXT("after spike exposure")); break;
		case 11:
			UE_LOG(LogTemp, Warning, TEXT("PJFPS avg frame %.2f ms (%.0f fps), worst %.1f ms, %d frames >50ms, over %d frames (t>12s, includes teleports)"), FrameCount ? 1000.0 * FrameAccum / FrameCount : 0.0, FrameAccum > 0 ? FrameCount / FrameAccum : 0.0, WorstFrame * 1000.f, SlowFrames, FrameCount);
			FGenericPlatformMisc::RequestExit(false);
			break;
		}
		++HealthStep;
	}
}

void AProjectJumpPlayerController::TogglePauseMenu()
{
	if (PJMenu::IsShown()) { PJMenu::Hide(this); }
	else { PJMenu::Show(this, true); }
}

void AProjectJumpPlayerController::WaterTestTick()
{
	const double T = FPlatformTime::Seconds() - WaterT0;
	AProjectJumpCharacter* Char = Cast<AProjectJumpCharacter>(GetPawn());
	if (!Char) { return; }
	static double GateT = 0.0; static int32 GateStep = -1; if (GateStep != WaterStep) { GateStep = WaterStep; GateT = FPlatformTime::Seconds(); return; } else if (FPlatformTime::Seconds() - GateT < 0.8) { return; } auto Say = [&](const TCHAR* What) { UE_LOG(LogTemp, Warning, TEXT("PJWATERTEST t=%.1f %s pos=(%.0f,%.0f,%.0f) health=%.0f%%"), T, What, Char->GetActorLocation().X, Char->GetActorLocation().Y, Char->GetActorLocation().Z, Char->GetHealthFraction() * 100.0f); };
	if (WaterStep == 0 && T >= 4.0) { WaterStep = 1; Say(TEXT("before drop 1")); Char->TeleportTo(FVector(9000.0, 0.0, -300.0), Char->GetActorRotation(), false, true); }
	else if (WaterStep == 1 && T >= 4.6) { WaterStep = 2; Say(TEXT("after drop 1 (expect respawn at checkpoint/start)")); }
	else if (WaterStep == 2 && T >= 5.0) { WaterStep = 3; Say(TEXT("drop 2 (spawn protected, far lake corner)")); Char->TeleportTo(FVector(30000.0, 9000.0, -400.0), Char->GetActorRotation(), false, true); }
	else if (WaterStep == 3 && T >= 5.7) { WaterStep = 4; Say(TEXT("after drop 2")); }
	else if (WaterStep == 4 && T >= 6.0)
	{
		WaterStep = 7;
		ACheckpoint* Best = nullptr;
		for (TActorIterator<ACheckpoint> It(GetWorld()); It; ++It) { if (!Best || It->Order > Best->Order) { Best = *It; } }
		if (Best) { const FVector Cp = Best->GetRespawnLocation(); UE_LOG(LogTemp, Warning, TEXT("PJWATERTEST touching checkpoint '%s' order %d at (%.0f,%.0f,%.0f)"), *Best->GetName(), Best->Order, Cp.X, Cp.Y, Cp.Z); Char->TeleportTo(Cp + FVector(0.0, 0.0, 120.0), Char->GetActorRotation(), false, true); }
	}
	else if (WaterStep == 7 && T >= 6.0) { WaterStep = 5; Say(TEXT("on checkpoint, now dropping into west lake edge (expect respawn at THIS checkpoint)")); Char->TeleportTo(FVector(-6000.0, -5000.0, -400.0), Char->GetActorRotation(), false, true); }
	else if (WaterStep == 5 && T >= 6.8) { WaterStep = 6; Say(TEXT("after drop 3")); ConsoleCommand(TEXT("quit")); }
}

void AProjectJumpPlayerController::CourseMenuTestTick()
{
	const double T = FPlatformTime::Seconds() - CourseMenuT0;
	if (CourseMenuStep == 0 && T >= 6.0)
	{
		CourseMenuStep = 1;
		UE_LOG(LogTemp, Warning, TEXT("PJMENUTEST course loaded; pressing Esc (cursor=%d)"), (int32)bShowMouseCursor);
		InputKey(FInputKeyParams(EKeys::Escape, IE_Pressed, 1.0, false));
		InputKey(FInputKeyParams(EKeys::Escape, IE_Released, 0.0, false));
	}
	else if (CourseMenuStep == 1 && T >= 7.0)
	{
		CourseMenuStep = 2;
		UE_LOG(LogTemp, Warning, TEXT("PJMENUTEST after Esc: menu shown=%d paused=%d cursor=%d"), (int32)PJMenu::IsShown(), (int32)IsPaused(), (int32)bShowMouseCursor);
		FScreenshotRequest::RequestScreenshot(TEXT("C:/Temp/pjmenu_pause.png"), true, false);
	}
	else if (CourseMenuStep == 2 && T >= 8.5)
	{
		CourseMenuStep = 3;
		PJMenu::DebugAction(TEXT("resume"));
		UE_LOG(LogTemp, Warning, TEXT("PJMENUTEST after Resume: menu shown=%d paused=%d cursor=%d"), (int32)PJMenu::IsShown(), (int32)IsPaused(), (int32)bShowMouseCursor);
	}
	else if (CourseMenuStep == 3 && T >= 9.5)
	{
		CourseMenuStep = 4;
		ConsoleCommand(TEXT("quit"));
	}
}
