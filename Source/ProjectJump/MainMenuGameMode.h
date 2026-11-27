#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MainMenuGameMode.generated.h"

/** Game mode of the MainMenu map: no pawn, menu player controller. */
UCLASS()
class PROJECTJUMP_API AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AMainMenuGameMode();
};

/** Shows the Slate main menu, views the scenic camera placed in the map (slow drift) and takes menu test screenshots with -PJMenuTest. */
UCLASS()
class PROJECTJUMP_API AMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AMainMenuPlayerController();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void MenuTestTick();
	void Snap(const FString& Name);

	TWeakObjectPtr<AActor> Cam;
	FVector BaseLoc = FVector::ZeroVector;
	FRotator BaseRot = FRotator::ZeroRotator;
	double T0 = 0.0;
	int32 TestStep = 0;
	FString ShotPath;
	FTimerHandle TestTimer;
};
