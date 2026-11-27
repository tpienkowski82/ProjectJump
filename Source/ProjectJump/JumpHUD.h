// On-screen HUD: health bar (bottom-left), damage flash, boost chips, run timer + altitude.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "JumpHUD.generated.h"

UCLASS()
class PROJECTJUMP_API AJumpHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float W, float H, float Frac, const FLinearColor& Fill, const FLinearColor& Back) const;
	void Label(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bCenter = false);

	float TrailFrac = 1.0f;
};
