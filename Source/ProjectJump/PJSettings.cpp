#include "PJSettings.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "Misc/ConfigCacheIni.h"
#include "GameFramework/GameUserSettings.h"
#include "JumpAudio.h"

namespace PJSettings
{
	static bool bLoaded = false;
	static float MasterVolume = 1.0f;
	static float MouseSens = 1.0f;
	static float MusicVolume = 0.8f;

	static void ApplyVolume()
	{
		if (GEngine)
		{
			if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
			{
				Device->SetTransientPrimaryVolume(MasterVolume);
			}
		}
	}

	void Load()
	{
		if (!bLoaded)
		{
			bLoaded = true;
			if (GConfig)
			{
				float V = 1.0f;
				if (GConfig->GetFloat(TEXT("ProjectJump"), TEXT("MasterVolume"), V, GGameUserSettingsIni)) { MasterVolume = FMath::Clamp(V, 0.0f, 1.0f); }
				if (GConfig->GetFloat(TEXT("ProjectJump"), TEXT("MouseSensitivity"), V, GGameUserSettingsIni)) { MouseSens = FMath::Clamp(V, 0.25f, 3.0f); }
				if (GConfig->GetFloat(TEXT("ProjectJump"), TEXT("MusicVolume"), V, GGameUserSettingsIni)) { MusicVolume = FMath::Clamp(V, 0.0f, 1.0f); }
			}
			UE_LOG(LogTemp, Log, TEXT("PJMENU settings loaded: volume %.2f, mouse sensitivity %.2f"), MasterVolume, MouseSens);
		}
		ApplyVolume();
	}

	void Save()
	{
		if (GConfig)
		{
			GConfig->SetFloat(TEXT("ProjectJump"), TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
			GConfig->SetFloat(TEXT("ProjectJump"), TEXT("MouseSensitivity"), MouseSens, GGameUserSettingsIni);
			GConfig->SetFloat(TEXT("ProjectJump"), TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		UE_LOG(LogTemp, Log, TEXT("PJMENU settings saved: volume %.2f, mouse sensitivity %.2f"), MasterVolume, MouseSens);
	}

	float GetMasterVolume() { Load(); return MasterVolume; }
	void SetMasterVolume(float Value) { Load(); MasterVolume = FMath::Clamp(Value, 0.0f, 1.0f); ApplyVolume(); }
	float GetMusicVolume() { Load(); return MusicVolume; }
	void SetMusicVolume(float Value) { Load(); MusicVolume = FMath::Clamp(Value, 0.0f, 1.0f); JumpAudio::RefreshMusicVolume(); }
	float GetMouseSensitivity() { Load(); return MouseSens; }
	void SetMouseSensitivity(float Value) { Load(); MouseSens = FMath::Clamp(Value, 0.25f, 3.0f); }
}
