#include "MainMenuGameMode.h"
#include "JumpAudio.h"
#include "PJMenu.h"
#include "PJSettings.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

AMainMenuGameMode::AMainMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AHUD::StaticClass();
	PlayerControllerClass = AMainMenuPlayerController::StaticClass();
}

AMainMenuPlayerController::AMainMenuPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalPlayerController()) { return; }

	PJSettings::Load();
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		Cam = *It;
		BaseLoc = It->GetActorLocation();
		BaseRot = It->GetActorRotation();
		break;
	}
	if (AActor* C = Cam.Get()) { SetViewTarget(C); }
	else { UE_LOG(LogTemp, Warning, TEXT("PJMENU no camera actor in the menu map")); }
	T0 = FPlatformTime::Seconds();

	PJMenu::Show(this, false);
	JumpAudio::PlayMusic(this, TEXT("music_menu"), 0.22f);

	if (FParse::Param(FCommandLine::Get(), TEXT("PJMenuTest")))
	{
		FParse::Value(FCommandLine::Get(), TEXT("PJShotPath="), ShotPath, false);
		if (ShotPath.IsEmpty()) { ShotPath = TEXT("C:/Temp/pjmenu"); }
		GetWorldTimerManager().SetTimer(TestTimer, this, &AMainMenuPlayerController::MenuTestTick, 0.2f, true);
	}
}

void AMainMenuPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AActor* C = Cam.Get())
	{
		const double T = FPlatformTime::Seconds() - T0;
		C->SetActorLocation(BaseLoc + FVector(70.0 * FMath::Sin(T * 0.11), 260.0 * FMath::Sin(T * 0.07), 60.0 * FMath::Sin(T * 0.13)));
		C->SetActorRotation(BaseRot + FRotator(1.2 * FMath::Sin(T * 0.09), 5.0 * FMath::Sin(T * 0.06), 0.0));
	}
}

void AMainMenuPlayerController::Snap(const FString& Name)
{
	const FString Path = FString::Printf(TEXT("%s_%s.png"), *ShotPath, *Name);
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogTemp, Log, TEXT("PJMENUTEST screenshot %s"), *Path);
}

void AMainMenuPlayerController::MenuTestTick()
{
	const double T = FPlatformTime::Seconds() - T0;
	auto At = [&](int32 Step, double Time) { return TestStep == Step && T >= Time; };
	if (At(0, 5.0)) { ++TestStep; Snap(TEXT("main")); }
	else if (At(1, 6.0)) { ++TestStep; PJMenu::DebugAction(TEXT("settings")); }
	else if (At(2, 8.0)) { ++TestStep; Snap(TEXT("settings")); }
	else if (At(3, 9.0)) { ++TestStep; PJMenu::DebugAction(TEXT("vol0")); PJMenu::DebugAction(TEXT("q1")); PJMenu::DebugAction(TEXT("apply")); }
	else if (At(4, 10.0)) { ++TestStep; Snap(TEXT("settings_applied")); }
	else if (At(5, 11.0)) { ++TestStep; PJMenu::DebugAction(TEXT("back")); PJMenu::DebugAction(TEXT("credits")); }
	else if (At(6, 13.0)) { ++TestStep; Snap(TEXT("credits")); }
	else if (At(7, 14.0)) { ++TestStep; PJMenu::DebugAction(TEXT("back")); }
	else if (At(8, 15.5)) { ++TestStep; PJMenu::DebugAction(TEXT("play")); }
}
