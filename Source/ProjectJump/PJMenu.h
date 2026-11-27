#pragma once

#include "CoreMinimal.h"

class APlayerController;

/** Slate menu used by the main menu map (Play / Settings / Credits / Quit) and by the in-course pause menu (Resume / Settings / Main Menu / Quit). */
namespace PJMenu
{
	PROJECTJUMP_API void Show(APlayerController* PC, bool bPause);
	PROJECTJUMP_API void Hide(APlayerController* PC);
	PROJECTJUMP_API bool IsShown();

	/** Test hook: play, settings, credits, back, apply, resume, mainmenu, q0..q3, win, full. */
	PROJECTJUMP_API void DebugAction(const FString& Action);

	/** Maps used by the menu buttons. */
	extern PROJECTJUMP_API const TCHAR* const CourseMap;
	extern PROJECTJUMP_API const TCHAR* const MenuMap;
}
