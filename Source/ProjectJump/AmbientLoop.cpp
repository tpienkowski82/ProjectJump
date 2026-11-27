#include "AmbientLoop.h"
#include "JumpAudio.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"

AAmbientLoop::AAmbientLoop()
{
	PrimaryActorTick.bCanEverTick = false;
	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	SetRootComponent(Audio);
	Audio->bAutoActivate = false;
}

void AAmbientLoop::BeginPlay()
{
	Super::BeginPlay();
	USoundBase* S = JumpAudio::Get(SoundName);
	if (!S) { return; }
	Audio->SetSound(S);
	Audio->SetVolumeMultiplier(Volume);
	if (bGlobal)
	{
		Audio->bAllowSpatialization = false;
	}
	else
	{
		Audio->bAllowSpatialization = true;
		Audio->bOverrideAttenuation = true;
		JumpAudio::MakeAttenuation(Audio->AttenuationOverrides, InnerRadius, Falloff);
	}
	Audio->Play();
	UE_LOG(LogPJAudio, Log, TEXT("PJAUDIO ambient '%s' started (%s, vol %.2f)"), *SoundName, bGlobal ? TEXT("global") : TEXT("3D"), Volume);
}
