#include "PJMenu.h"
#include "PJSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Input/Events.h"

namespace PJMenu
{
	const TCHAR* const CourseMap = TEXT("/Game/Maps/ObstacleCourse_Nature");
	const TCHAR* const MenuMap = TEXT("/Game/Maps/MainMenu");
}

namespace
{
	FSlateFontInfo MenuFont(int32 Size, const char* Weight = "Bold") { return FCoreStyle::GetDefaultFontStyle(Weight, Size); }
	TAttribute<FSlateColor> Tint(float R, float G, float B) { return TAttribute<FSlateColor>(FSlateColor(FLinearColor(R, G, B, 1.0f))); }
	const FSlateBrush* WhiteBox() { return FCoreStyle::Get().GetBrush("GenericWhiteBox"); }
	const FLinearColor TextCol(0.92f, 0.97f, 0.9f, 1.0f);
}

class SPJMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPJMenu) : _bPause(false) {}
		SLATE_ARGUMENT(bool, bPause)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PC)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
	{
		if (InKeyEvent.GetKey() == EKeys::Escape)
		{
			if (Panel != 0) { GoPanel(0); }
			else if (bPause) { DoResume(); }
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

	bool bPause = false;
	TWeakObjectPtr<APlayerController> PC;
	int32 Panel = 0;
	int32 PendingQuality = 2;
	bool bPendingFullscreen = false;
	TSharedPtr<SWidgetSwitcher> Switcher;

	TSharedRef<SWidget> MakeButton(const FString& Label, TFunction<void()> Fn, float Width = 380.0f, TAttribute<FSlateColor> Color = Tint(0.22f, 0.55f, 0.28f), int32 FontSize = 26);

	void GoPanel(int32 NewPanel)
	{
		if (NewPanel == 1)
		{
			if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
			{
				const int32 Q = GUS->GetOverallScalabilityLevel();
				PendingQuality = Q < 0 ? 2 : FMath::Clamp(Q, 0, 3);
				bPendingFullscreen = GUS->GetFullscreenMode() != EWindowMode::Windowed;
			}
		}
		else if (Panel == 1)
		{
			PJSettings::Save();
		}
		Panel = NewPanel;
		if (Switcher.IsValid()) { Switcher->SetActiveWidgetIndex(NewPanel); }
		UE_LOG(LogTemp, Log, TEXT("PJMENU panel -> %d"), NewPanel);
	}

	void DoPlay()
	{
		UE_LOG(LogTemp, Log, TEXT("PJMENU play -> %s"), PJMenu::CourseMap);
		APlayerController* P = PC.Get();
		PJMenu::Hide(P);
		UGameplayStatics::OpenLevel(P, FName(PJMenu::CourseMap));
	}
	void DoResume()
	{
		UE_LOG(LogTemp, Log, TEXT("PJMENU resume"));
		PJMenu::Hide(PC.Get());
	}
	void DoMainMenu()
	{
		UE_LOG(LogTemp, Log, TEXT("PJMENU main menu"));
		APlayerController* P = PC.Get();
		PJMenu::Hide(P);
		UGameplayStatics::OpenLevel(P, FName(PJMenu::MenuMap));
	}
	void DoQuit()
	{
		UE_LOG(LogTemp, Log, TEXT("PJMENU quit"));
		UKismetSystemLibrary::QuitGame(PC.Get(), PC.Get(), EQuitPreference::Quit, false);
	}
	void DoApply()
	{
		if (UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			GUS->SetOverallScalabilityLevel(PendingQuality);
			const EWindowMode::Type NewMode = bPendingFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
			if (GUS->GetFullscreenMode() != NewMode)
			{
				GUS->SetFullscreenMode(NewMode);
				if (NewMode == EWindowMode::Windowed)
				{
					const FIntPoint Desk = GUS->GetDesktopResolution();
					GUS->SetScreenResolution(FIntPoint((Desk.X * 3) / 4, (Desk.Y * 3) / 4));
				}
				GUS->ApplySettings(false);
			}
			else
			{
				GUS->ApplyNonResolutionSettings();
			}
			GUS->SaveSettings();
			UE_LOG(LogTemp, Log, TEXT("PJMENU applied: quality=%d (engine reports %d) mode=%d volume=%.2f sensitivity=%.2f"),
				PendingQuality, GUS->GetOverallScalabilityLevel(), (int32)GUS->GetFullscreenMode(), PJSettings::GetMasterVolume(), PJSettings::GetMouseSensitivity());
		}
		PJSettings::Save();
	}
};

TSharedRef<SWidget> SPJMenu::MakeButton(const FString& Label, TFunction<void()> Fn, float Width, TAttribute<FSlateColor> Color, int32 FontSize)
{
	return SNew(SBox).WidthOverride(Width).HeightOverride(54.0f)
	[
		SNew(SButton)
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		.ButtonColorAndOpacity(Color)
		.OnClicked_Lambda([Fn]() { Fn(); return FReply::Handled(); })
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(MenuFont(FontSize)).ColorAndOpacity(FLinearColor::White)
			.ShadowOffset(FVector2D(1.0f, 1.0f)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f))
		]
	];
}

void SPJMenu::Construct(const FArguments& InArgs)
{
	bPause = InArgs._bPause;
	PC = InArgs._PC;

	// ---------------- main panel
	TSharedRef<SVerticalBox> Main = SNew(SVerticalBox);
	auto AddBtn = [&Main](TSharedRef<SWidget> W) { Main->AddSlot().AutoHeight().Padding(0, 7).HAlign(HAlign_Left)[W]; };
	if (bPause)
	{
		AddBtn(MakeButton(TEXT("Resume"), [this]() { DoResume(); }));
		AddBtn(MakeButton(TEXT("Settings"), [this]() { GoPanel(1); }));
		AddBtn(MakeButton(TEXT("Main Menu"), [this]() { DoMainMenu(); }));
		AddBtn(MakeButton(TEXT("Quit"), [this]() { DoQuit(); }, 380.0f, Tint(0.55f, 0.2f, 0.18f)));
	}
	else
	{
		AddBtn(MakeButton(TEXT("Play"), [this]() { DoPlay(); }));
		AddBtn(MakeButton(TEXT("Settings"), [this]() { GoPanel(1); }));
		AddBtn(MakeButton(TEXT("Credits"), [this]() { GoPanel(2); }));
		AddBtn(MakeButton(TEXT("Quit"), [this]() { DoQuit(); }, 380.0f, Tint(0.55f, 0.2f, 0.18f)));
	}

	// ---------------- settings panel
	auto Label = [](const FString& Text) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(230.0f)
		[
			SNew(STextBlock).Text(FText::FromString(Text)).Font(MenuFont(22, "Regular")).ColorAndOpacity(TextCol)
		];
	};
	auto SliderRow = [&](const FString& Name, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString()> Readout) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(Name)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(300.0f).HeightOverride(30.0f)
				[
					SNew(SSlider).Value_Lambda([Get]() { return Get(); }).OnValueChanged_Lambda([Set](float V) { Set(V); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 0)
			[
				SNew(STextBlock).Text_Lambda([Readout]() { return FText::FromString(Readout()); }).Font(MenuFont(20, "Regular")).ColorAndOpacity(TextCol)
			];
	};

	TSharedRef<SHorizontalBox> QualityBtns = SNew(SHorizontalBox);
	const TCHAR* QNames[4] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
	for (int32 q = 0; q < 4; ++q)
	{
		QualityBtns->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
		[
			MakeButton(QNames[q], [this, q]() { PendingQuality = q; }, 108.0f,
				TAttribute<FSlateColor>::CreateLambda([this, q]() { return FSlateColor(PendingQuality == q ? FLinearColor(0.3f, 0.75f, 0.35f) : FLinearColor(0.16f, 0.22f, 0.17f)); }), 20)
		];
	}
	TSharedRef<SHorizontalBox> ModeBtns = SNew(SHorizontalBox);
	for (int32 m = 0; m < 2; ++m)
	{
		ModeBtns->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
		[
			MakeButton(m == 0 ? TEXT("Windowed") : TEXT("Fullscreen"), [this, m]() { bPendingFullscreen = (m == 1); }, 160.0f,
				TAttribute<FSlateColor>::CreateLambda([this, m]() { return FSlateColor((bPendingFullscreen ? 1 : 0) == m ? FLinearColor(0.3f, 0.75f, 0.35f) : FLinearColor(0.16f, 0.22f, 0.17f)); }), 20)
		];
	}

	TSharedRef<SVerticalBox> Settings = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Settings"))).Font(MenuFont(34)).ColorAndOpacity(FLinearColor(0.75f, 0.95f, 0.6f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 9)
		[
			SliderRow(TEXT("Master volume"), []() { return PJSettings::GetMasterVolume(); }, [](float V) { PJSettings::SetMasterVolume(V); },
				[]() { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(PJSettings::GetMasterVolume() * 100.0f)); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 9)
		[
			SliderRow(TEXT("Music volume"), []() { return PJSettings::GetMusicVolume(); }, [](float V) { PJSettings::SetMusicVolume(V); },
				[]() { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(PJSettings::GetMusicVolume() * 100.0f)); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 9)
		[
			SliderRow(TEXT("Mouse sensitivity"), []() { return (PJSettings::GetMouseSensitivity() - 0.25f) / 2.75f; }, [](float V) { PJSettings::SetMouseSensitivity(0.25f + V * 2.75f); },
				[]() { return FString::Printf(TEXT("%.2fx"), PJSettings::GetMouseSensitivity()); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 9)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(TEXT("Graphics quality"))]
			+ SHorizontalBox::Slot().AutoWidth()[QualityBtns]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 9)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label(TEXT("Display"))]
			+ SHorizontalBox::Slot().AutoWidth()[ModeBtns]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 22, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[MakeButton(TEXT("Apply"), [this]() { DoApply(); }, 180.0f)]
			+ SHorizontalBox::Slot().AutoWidth()[MakeButton(TEXT("Back"), [this]() { GoPanel(0); }, 180.0f, Tint(0.3f, 0.34f, 0.3f))]
		];

	// ---------------- credits panel
	auto CreditLine = [](const FString& Text, int32 Size = 22) -> TSharedRef<SWidget>
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(MenuFont(Size, "Regular")).ColorAndOpacity(TextCol).AutoWrapText(true);
	};
	TSharedRef<SVerticalBox> Credits = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Credits"))).Font(MenuFont(34)).ColorAndOpacity(FLinearColor(0.75f, 0.95f, 0.6f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[CreditLine(TEXT("Project Jump  -  a nature climbing obstacle course"), 24)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[CreditLine(TEXT("Made with Unreal Engine 5.7"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[CreditLine(TEXT("Poly Haven CC0 textures and models  (polyhaven.com)"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[CreditLine(TEXT("Synthesized sound effects"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[CreditLine(TEXT("Music: \"Hope (Orchestral battle music)\" by MintoDog, \"Treasure Hunter\" by TAD  -  CC0 (opengameart.org)"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0)
		[
			MakeButton(TEXT("Back"), [this]() { GoPanel(0); }, 180.0f, Tint(0.3f, 0.34f, 0.3f))
		];

	// ---------------- frame
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(WhiteBox()).BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, bPause ? 0.45f : 0.12f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
		[
			SNew(SBorder).BorderImage(WhiteBox()).BorderBackgroundColor(FLinearColor(0.01f, 0.05f, 0.025f, bPause ? 0.85f : 0.66f)).Padding(FMargin(80.0f, 0.0f, 80.0f, 0.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 90, 0, 0)
				[
					SNew(STextBlock).Text(FText::FromString(bPause ? TEXT("PAUSED") : TEXT("PROJECT JUMP"))).Font(MenuFont(66))
					.ColorAndOpacity(FLinearColor(0.78f, 0.97f, 0.62f)).ShadowOffset(FVector2D(3.0f, 3.0f)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 44)
				[
					SNew(STextBlock).Text(FText::FromString(bPause ? TEXT("Take a breather") : TEXT("Climb higher. Don't touch the water."))).Font(MenuFont(22, "Italic")).ColorAndOpacity(TextCol)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).WidthOverride(640.0f).MinDesiredHeight(380.0f)
					[
						SAssignNew(Switcher, SWidgetSwitcher).WidgetIndex(0)
						+ SWidgetSwitcher::Slot()[Main]
						+ SWidgetSwitcher::Slot()[Settings]
						+ SWidgetSwitcher::Slot()[Credits]
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)[SNew(SSpacer)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 34)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("WASD move   Space jump   Shift sprint   Esc pause"))).Font(MenuFont(18, "Regular")).ColorAndOpacity(FLinearColor(0.7f, 0.8f, 0.7f))
				]
			]
		]
	];
}

namespace PJMenu
{
	static TSharedPtr<SPJMenu> GMenu;

	void Show(APlayerController* PC, bool bPause)
	{
		if (!PC || !GEngine || !GEngine->GameViewport) { return; }
		if (GMenu.IsValid()) { GEngine->GameViewport->RemoveViewportWidgetContent(GMenu.ToSharedRef()); GMenu.Reset(); }
		PJSettings::Load();
		GMenu = SNew(SPJMenu).bPause(bPause).PC(PC);
		GEngine->GameViewport->AddViewportWidgetContent(GMenu.ToSharedRef(), 1000);
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(GMenu);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
		if (bPause) { PC->SetPause(true); }
		UE_LOG(LogTemp, Log, TEXT("PJMENU shown (%s)"), bPause ? TEXT("pause") : TEXT("main"));
	}

	void Hide(APlayerController* PC)
	{
		const bool bWasPause = GMenu.IsValid() && GMenu->bPause;
		if (GMenu.IsValid() && GEngine && GEngine->GameViewport) { GEngine->GameViewport->RemoveViewportWidgetContent(GMenu.ToSharedRef()); }
		GMenu.Reset();
		if (PC)
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->bShowMouseCursor = false;
			if (bWasPause) { PC->SetPause(false); }
		}
	}

	bool IsShown() { return GMenu.IsValid(); }

	void DebugAction(const FString& A)
	{
		if (!GMenu.IsValid()) { UE_LOG(LogTemp, Warning, TEXT("PJMENU debug '%s' but no menu"), *A); return; }
		SPJMenu& M = *GMenu;
		if (A == TEXT("play")) { M.DoPlay(); }
		else if (A == TEXT("settings")) { M.GoPanel(1); }
		else if (A == TEXT("credits")) { M.GoPanel(2); }
		else if (A == TEXT("back")) { M.GoPanel(0); }
		else if (A == TEXT("apply")) { M.DoApply(); }
		else if (A == TEXT("resume")) { M.DoResume(); }
		else if (A == TEXT("mainmenu")) { M.DoMainMenu(); }
		else if (A.Len() == 2 && A[0] == 'q') { M.PendingQuality = FMath::Clamp(A[1] - '0', 0, 3); }
		else if (A == TEXT("win")) { M.bPendingFullscreen = false; }
		else if (A == TEXT("full")) { M.bPendingFullscreen = true; }
		else if (A == TEXT("vol0")) { PJSettings::SetMasterVolume(0.35f); PJSettings::SetMouseSensitivity(1.6f); }
	}
}
