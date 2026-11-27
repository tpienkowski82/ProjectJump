#include "JumpHUD.h"
#include "ProjectJumpCharacter.h"
#include "JumpCourseSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void AJumpHUD::DrawBar(float X, float Y, float W, float H, float Frac, const FLinearColor& Fill, const FLinearColor& Back) const
{
	// we are const only for convenience of the caller; drawing goes through the (non-const) Canvas pointer
	AJumpHUD* Self = const_cast<AJumpHUD*>(this);
	Self->DrawRect(Back, X, Y, W, H);
	Self->DrawRect(Fill, X, Y, W * FMath::Clamp(Frac, 0.0f, 1.0f), H);
}

void AJumpHUD::Label(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bCenter)
{
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	if (!Font) { return; }
	float W = 0.0f, H = 0.0f;
	GetTextSize(Text, W, H, Font, Scale);
	const float PX = bCenter ? X - W * 0.5f : X;
	DrawText(Text, FLinearColor(0.0f, 0.0f, 0.0f, Color.A * 0.8f), PX + 2.0f * Scale, Y + 2.0f * Scale, Font, Scale);
	DrawText(Text, Color, PX, Y, Font, Scale);
}

void AJumpHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) { return; }

	AProjectJumpCharacter* Char = Cast<AProjectJumpCharacter>(GetOwningPawn());
	if (!Char) { return; }

	const float SW = Canvas->ClipX, SH = Canvas->ClipY;
	const float Sc = FMath::Max(0.5f, SH / 1080.0f);
	const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	const double Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	const float Frac = Char->GetHealthFraction();
	// the ghost trail drains slowly after a hit
	TrailFrac = (TrailFrac > Frac) ? FMath::FInterpConstantTo(TrailFrac, Frac, Dt, 0.35f) : Frac;

	// ---- full-screen damage flash + low health vignette
	const float Flash = Char->GetDamageFlash();
	if (Flash > 0.01f)
	{
		DrawRect(FLinearColor(0.75f, 0.02f, 0.02f, Flash * 0.32f), 0, 0, SW, SH);
		const float B = 90.0f * Sc * (0.4f + Flash);
		const FLinearColor Edge(0.9f, 0.0f, 0.0f, Flash * 0.5f);
		DrawRect(Edge, 0, 0, SW, B); DrawRect(Edge, 0, SH - B, SW, B);
		DrawRect(Edge, 0, 0, B, SH); DrawRect(Edge, SW - B, 0, B, SH);
	}
	if (Frac < 0.3f && Frac > 0.0f)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 6.0);
		const float B = 60.0f * Sc;
		const FLinearColor Edge(0.8f, 0.0f, 0.0f, (0.10f + 0.16f * Pulse) * (1.0f - Frac / 0.3f + 0.3f));
		DrawRect(Edge, 0, 0, SW, B); DrawRect(Edge, 0, SH - B, SW, B);
		DrawRect(Edge, 0, 0, B, SH); DrawRect(Edge, SW - B, 0, B, SH);
	}
	const float Heal = Char->GetHealFlash();
	if (Heal > 0.01f)
	{
		const float B = 70.0f * Sc;
		const FLinearColor Edge(0.1f, 1.0f, 0.3f, Heal * 0.18f);
		DrawRect(Edge, 0, 0, SW, B); DrawRect(Edge, 0, SH - B, SW, B);
		DrawRect(Edge, 0, 0, B, SH); DrawRect(Edge, SW - B, 0, B, SH);
	}

	// ---- health bar, bottom-left
	const float BX = 70.0f * Sc, BH = 34.0f * Sc, BW = 440.0f * Sc;
	const float BY = SH - 80.0f * Sc;
	FLinearColor Fill;
	if (Frac > 0.6f)      { Fill = FMath::Lerp(FLinearColor(0.95f, 0.80f, 0.12f), FLinearColor(0.20f, 0.85f, 0.25f), (Frac - 0.6f) / 0.4f); }
	else if (Frac > 0.3f) { Fill = FMath::Lerp(FLinearColor(0.92f, 0.25f, 0.10f), FLinearColor(0.95f, 0.80f, 0.12f), (Frac - 0.3f) / 0.3f); }
	else                  { Fill = FLinearColor(0.90f, 0.10f, 0.08f); }
	if (Frac < 0.3f)      { Fill *= 0.75f + 0.25f * (0.5f + 0.5f * FMath::Sin(Time * 8.0)); Fill.A = 1.0f; }

	const float Pad = 4.0f * Sc;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), BX - Pad - 52.0f * Sc, BY - Pad - 26.0f * Sc, BW + 2 * Pad + 52.0f * Sc, BH + 2 * Pad + 26.0f * Sc);
	DrawRect(FLinearColor(0.85f, 0.85f, 0.80f, 0.9f), BX - Pad, BY - Pad, BW + 2 * Pad, BH + 2 * Pad);
	// dark fill behind the live bar, then the pale "damage trail", then the live fill
	DrawRect(FLinearColor(0.06f, 0.06f, 0.06f, 1.0f), BX, BY, BW, BH);
	DrawRect(FLinearColor(1.0f, 0.85f, 0.7f, 0.85f), BX, BY, BW * TrailFrac, BH);
	DrawRect(Fill, BX, BY, BW * Frac, BH);
	DrawRect(FLinearColor(1.0f, 1.0f, 1.0f, 0.18f), BX, BY, BW * Frac, BH * 0.35f);
	for (int32 i = 1; i < 4; ++i)
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), BX + BW * i / 4.0f - Sc, BY, 2.0f * Sc, BH);
	}
	// pending (heal over time) preview
	const float Pending = Char->GetPendingHeal();
	if (Pending > 0.5f)
	{
		const float P0 = Frac, P1 = FMath::Min(1.0f, Frac + Pending / FMath::Max(1.0f, Char->MaxHealth));
		DrawRect(FLinearColor(0.2f, 1.0f, 0.4f, 0.35f + 0.2f * FMath::Sin(Time * 8.0)), BX + BW * P0, BY, BW * (P1 - P0), BH);
	}
	// "+" icon
	const float IC = BX - Pad - 30.0f * Sc, IY = BY + BH * 0.5f;
	DrawRect(FLinearColor(0.95f, 0.15f, 0.15f, 1.0f), IC - 5.0f * Sc, IY - 16.0f * Sc, 10.0f * Sc, 32.0f * Sc);
	DrawRect(FLinearColor(0.95f, 0.15f, 0.15f, 1.0f), IC - 16.0f * Sc, IY - 5.0f * Sc, 32.0f * Sc, 10.0f * Sc);
	Label(FString::Printf(TEXT("HEALTH   %d / %d"), FMath::CeilToInt(Char->Health), FMath::RoundToInt(Char->MaxHealth)), BX, BY - 28.0f * Sc, FLinearColor(1, 1, 1, 0.95f), 0.9f * Sc);

	// ---- boost chips above the health bar
	float ChipY = BY - 70.0f * Sc;
	auto Chip = [&](const FString& Text, const FLinearColor& Color, float BarFrac)
	{
		DrawRect(FLinearColor(0, 0, 0, 0.55f), BX, ChipY, 260.0f * Sc, 30.0f * Sc);
		DrawRect(FLinearColor(Color.R, Color.G, Color.B, 0.9f), BX, ChipY, 260.0f * Sc * FMath::Clamp(BarFrac, 0.0f, 1.0f), 30.0f * Sc);
		Label(Text, BX + 8.0f * Sc, ChipY + 3.0f * Sc, FLinearColor::White, 0.75f * Sc);
		ChipY -= 36.0f * Sc;
	};
	if (Char->GetSpeedBoostLeft() > 0.0f) { Chip(FString::Printf(TEXT("SPEED x%.1f   %.1fs"), Char->GetSpeedMult(), Char->GetSpeedBoostLeft()), FLinearColor(1.0f, 0.5f, 0.05f), Char->GetSpeedBoostLeft() / 6.0f); }
	if (Char->GetJumpBoostLeft() > 0.0f)  { Chip(FString::Printf(TEXT("JUMP x%.1f   %.1fs"), Char->GetJumpMult(), Char->GetJumpBoostLeft()), FLinearColor(0.7f, 0.15f, 1.0f), Char->GetJumpBoostLeft() / 6.0f); }
	if (Char->IsSprinting())              { Chip(TEXT("SPRINT"), FLinearColor(0.1f, 0.7f, 0.9f), 1.0f); }

	// ---- timer + altitude, top-right
	float Elapsed = 0.0f;
	if (UJumpCourseSubsystem* Course = GetWorld() ? GetWorld()->GetSubsystem<UJumpCourseSubsystem>() : nullptr) { Elapsed = Course->GetElapsedSeconds(); }
	const int32 Min = FMath::FloorToInt(Elapsed / 60.0f);
	const float Sec = Elapsed - Min * 60.0f;
	const float TX = SW - 250.0f * Sc;
	DrawRect(FLinearColor(0, 0, 0, 0.45f), TX - 12.0f * Sc, 22.0f * Sc, 240.0f * Sc, 78.0f * Sc);
	Label(FString::Printf(TEXT("TIME  %d:%05.2f"), Min, Sec), TX, 28.0f * Sc, FLinearColor(1, 1, 1, 0.95f), 0.85f * Sc);
	Label(FString::Printf(TEXT("ALT   %d m"), FMath::RoundToInt(Char->GetActorLocation().Z / 100.0f)), TX, 62.0f * Sc, FLinearColor(0.75f, 1.0f, 0.75f, 0.95f), 0.85f * Sc);

	// ---- death banner
	const float DM = Char->GetDeathMessageTime();
	if (DM > 0.0f)
	{
		const float A = FMath::Clamp(DM / 0.8f, 0.0f, 1.0f);
		Label(TEXT("YOU DIED"), SW * 0.5f, SH * 0.30f, FLinearColor(0.95f, 0.1f, 0.1f, A), 2.6f * Sc, true);
		Label(TEXT("Back to the last checkpoint with full health"), SW * 0.5f, SH * 0.30f + 70.0f * Sc, FLinearColor(1, 1, 1, A), 0.9f * Sc, true);
	}
}
