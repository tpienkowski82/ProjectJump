// Tiny audio helper: sounds live in /Game/Audio/S_<Name>. Everything is looked up lazily, so a missing sound is silently skipped.
#pragma once

#include "CoreMinimal.h"

class USoundBase;
class UObject;
struct FSoundAttenuationSettings;

DECLARE_LOG_CATEGORY_EXTERN(LogPJAudio, Log, All);

namespace JumpAudio
{
	/** Load (and cache) /Game/Audio/S_<Name>. amb_* waves are forced to loop. Returns null if missing. */
	PROJECTJUMP_API USoundBase* Get(const FString& Name);

	/** Non-spatial sound (player's own footsteps, UI-like events). */
	PROJECTJUMP_API void Play2D(const UObject* Ctx, const TCHAR* Name, float Volume = 1.0f, float Pitch = 1.0f);

	/** 3D sound with distance attenuation: full volume inside InnerRadius cm, fading to silence over Falloff cm more. */
	PROJECTJUMP_API void PlayAt(const UObject* Ctx, const TCHAR* Name, const FVector& Location, float Volume = 1.0f, float Pitch = 1.0f, float InnerRadius = 400.0f, float Falloff = 2800.0f);

	/** Start a looping 2D music track (/Game/Audio/S_<Name>) at BaseVolume x music setting. Replaces any current track; same track keeps playing. */
	PROJECTJUMP_API void PlayMusic(const UObject* Ctx, const TCHAR* Name, float BaseVolume);
	/** Re-apply the music volume setting to the playing track. */
	PROJECTJUMP_API void RefreshMusicVolume();
	PROJECTJUMP_API bool IsMusicPlaying();

	/** Fill attenuation overrides (used by looping ambience actors). */
	PROJECTJUMP_API void MakeAttenuation(FSoundAttenuationSettings& Out, float InnerRadius, float Falloff);
}
