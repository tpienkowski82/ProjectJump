#include "JumpAudio.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Components/AudioComponent.h"
#include "PJSettings.h"

DEFINE_LOG_CATEGORY(LogPJAudio);

namespace
{
	TMap<FString, USoundBase*> GSounds;
	TMap<uint64, USoundAttenuation*> GAtten;

	bool LogPlays()
	{
		static const bool b = FParse::Param(FCommandLine::Get(), TEXT("PJAudioLog"));
		return b;
	}

	USoundAttenuation* GetAtten(float Inner, float Falloff)
	{
		const uint64 Key = (uint64(FMath::RoundToInt(Inner)) << 32) | uint64(FMath::RoundToInt(Falloff));
		if (USoundAttenuation** Found = GAtten.Find(Key)) { return *Found; }
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
		A->AddToRoot();
		JumpAudio::MakeAttenuation(A->Attenuation, Inner, Falloff);
		GAtten.Add(Key, A);
		return A;
	}
}

void JumpAudio::MakeAttenuation(FSoundAttenuationSettings& Out, float InnerRadius, float Falloff)
{
	Out.bAttenuate = true;
	Out.bSpatialize = true;
	Out.AttenuationShape = EAttenuationShape::Sphere;
	Out.AttenuationShapeExtents = FVector(InnerRadius, 0.0, 0.0);
	Out.FalloffDistance = Falloff;
	Out.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
}

USoundBase* JumpAudio::Get(const FString& Name)
{
	if (USoundBase** Found = GSounds.Find(Name)) { return *Found; }
	const FString Path = FString::Printf(TEXT("/Game/Audio/S_%s.S_%s"), *Name, *Name);
	USoundBase* S = LoadObject<USoundBase>(nullptr, *Path);
	if (S)
	{
		S->AddToRoot();
		if (USoundWave* W = Cast<USoundWave>(S))
		{
			if (Name.StartsWith(TEXT("amb_")) || Name.StartsWith(TEXT("music_"))) { W->bLooping = true; }
		}
		UE_LOG(LogPJAudio, Log, TEXT("PJAUDIO loaded %s"), *Path);
	}
	else
	{
		UE_LOG(LogPJAudio, Warning, TEXT("PJAUDIO missing sound %s"), *Path);
	}
	GSounds.Add(Name, S);
	return S;
}

void JumpAudio::Play2D(const UObject* Ctx, const TCHAR* Name, float Volume, float Pitch)
{
	USoundBase* S = Get(Name);
	if (!S || !Ctx) { return; }
	if (LogPlays()) { UE_LOG(LogPJAudio, Log, TEXT("PJAUDIO play2D %s vol=%.2f"), Name, Volume); }
	UGameplayStatics::PlaySound2D(Ctx, S, Volume, Pitch);
}

void JumpAudio::PlayAt(const UObject* Ctx, const TCHAR* Name, const FVector& Location, float Volume, float Pitch, float InnerRadius, float Falloff)
{
	USoundBase* S = Get(Name);
	if (!S || !Ctx) { return; }
	if (LogPlays()) { UE_LOG(LogPJAudio, Log, TEXT("PJAUDIO play3D %s vol=%.2f at %s"), Name, Volume, *Location.ToCompactString()); }
	UGameplayStatics::PlaySoundAtLocation(Ctx, S, Location, Volume, Pitch, 0.0f, GetAtten(InnerRadius, Falloff));
}

namespace
{
	TWeakObjectPtr<UAudioComponent> GMusic;
	FString GMusicName;
	float GMusicBase = 1.0f;
}

void JumpAudio::PlayMusic(const UObject* Ctx, const TCHAR* Name, float BaseVolume)
{
	GMusicBase = BaseVolume;
	if (UAudioComponent* Cur = GMusic.Get())
	{
		if (GMusicName == Name && Cur->IsPlaying() && Cur->GetWorld() == (Ctx ? Ctx->GetWorld() : nullptr)) { RefreshMusicVolume(); return; }
		Cur->Stop();
	}
	USoundBase* S = Get(Name);
	if (!S || !Ctx) { return; }
	UAudioComponent* C = UGameplayStatics::SpawnSound2D(Ctx, S, GMusicBase * PJSettings::GetMusicVolume(), 1.0f, 0.0f, nullptr, false, false);
	if (C)
	{
		C->bIsUISound = true; // keeps playing while the game is paused
		C->bAllowSpatialization = false;
		GMusic = C;
		GMusicName = Name;
		UE_LOG(LogPJAudio, Log, TEXT("PJMUSIC playing %s (base %.2f, music setting %.2f, loop %d)"), Name, GMusicBase, PJSettings::GetMusicVolume(), Cast<USoundWave>(S) ? (int32)Cast<USoundWave>(S)->bLooping : -1);
	}
}

void JumpAudio::RefreshMusicVolume()
{
	if (UAudioComponent* C = GMusic.Get())
	{
		C->SetVolumeMultiplier(GMusicBase * PJSettings::GetMusicVolume());
	}
}

bool JumpAudio::IsMusicPlaying() { UAudioComponent* C = GMusic.Get(); return C && C->IsPlaying(); }
