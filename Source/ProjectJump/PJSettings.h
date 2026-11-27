#pragma once

#include "CoreMinimal.h"

/** Player-facing settings that are not part of UGameUserSettings (stored in GameUserSettings.ini, section [ProjectJump]). */
namespace PJSettings
{
	/** Loads from ini once and applies the master volume. Safe to call repeatedly. */
	PROJECTJUMP_API void Load();
	PROJECTJUMP_API void Save();

	PROJECTJUMP_API float GetMasterVolume();
	PROJECTJUMP_API void SetMasterVolume(float Value);

	/** Multiplier on mouse / stick look input (0.25 .. 3.0, default 1). */
	/** Music volume (0..1, default 0.8), multiplied on top of the master volume. */
	PROJECTJUMP_API float GetMusicVolume();
	PROJECTJUMP_API void SetMusicVolume(float Value);

	PROJECTJUMP_API float GetMouseSensitivity();
	PROJECTJUMP_API void SetMouseSensitivity(float Value);
}
