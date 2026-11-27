// Looping ambience emitter (waterfall roar, wind, birds). Place in the level; sound = /Game/Audio/S_<SoundName>.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AmbientLoop.generated.h"

class UAudioComponent;

UCLASS()
class PROJECTJUMP_API AAmbientLoop : public AActor
{
	GENERATED_BODY()

public:
	AAmbientLoop();

	/** Sound asset name without the S_ prefix, e.g. amb_waterfall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ambient")
	FString SoundName = TEXT("amb_waterfall");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ambient", meta = (ClampMin = "0.0"))
	float Volume = 1.0f;

	/** true = plays everywhere at constant volume (wind, birds). false = 3D: full volume inside InnerRadius, fading over Falloff. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ambient")
	bool bGlobal = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ambient")
	float InnerRadius = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ambient")
	float Falloff = 6000.0f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UAudioComponent> Audio;
};
