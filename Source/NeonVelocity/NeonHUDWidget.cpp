#include "NeonHUDWidget.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "NeonPlayerController.h"
#include "NeonPlayerCharacter.h"
#include "NeonVehiclePawn.h"
#include "Widgets/Layout/CanvasPanel.h"
#include "Widgets/Layout/CanvasPanelSlot.h"
#include "Widgets/Layout/VerticalBox.h"
#include "Widgets/Layout/HorizontalBox.h"
#include "Widgets/Layout/Spacer.h"
#include "Widgets/TextBlock.h"
#include "Widgets/Border.h"
#include "Widgets/Button.h"
#include "Widgets/Image.h"
#include "Widgets/ProgressBar.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	void BoxAdd(UVerticalBox* Box, UWidget* Child, float PadBottom = 4.f)
	{
		if (UVerticalBoxSlot* Slot = Box->AddChildToVerticalBox(Child))
		{
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetPadding(FMargin(0.f, 0.f, 0.f, PadBottom));
		}
	}

	void BoxAddSpacer(UVerticalBox* Box, float Height, UObject* Owner)
	{
		USpacer* Spacer = NewObject<USpacer>(Owner);
		Spacer->DesiredSize = FVector2D(1.f, Height);
		BoxAdd(Box, Spacer, 0.f);
	}

	const FLinearColor NeonPink(1.f, 0.2f, 0.55f);
	const FLinearColor NeonCyan(0.1f, 0.85f, 1.f);
	const FLinearColor NeonGold(1.f, 0.8f, 0.15f);
}

UNeonHUDWidget::UNeonHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

UTextBlock* UNeonHUDWidget::MakeText(const FString& Text, float Size, const FLinearColor& Color,
	ETextJustify::Type Justify)
{
	UTextBlock* Block = NewObject<UTextBlock>(this);
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo FontInfo = Block->GetFont();
	FontInfo.Size = FMath::RoundToInt(Size);
	Block->SetFont(FontInfo);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(Justify);
	return Block;
}

UBorder* UNeonHUDWidget::MakePanel(const FLinearColor& Color)
{
	UBorder* Panel = NewObject<UBorder>(this);
	Panel->SetBrushColor(Color);
	Panel->SetPadding(FMargin(14.f, 10.f, 14.f, 10.f));
	return Panel;
}

UButton* UNeonHUDWidget::MakeButton(const FString& Label, float FontSize, const FLinearColor& Background)
{
	UButton* Button = NewObject<UButton>(this);
	Button->SetColorAndOpacity(Background);
	UTextBlock* Text = MakeText(Label, FontSize, FLinearColor::White, ETextJustify::Center);
	Button->SetContent(Text);
	return Button;
}

UCanvasPanelSlot* UNeonHUDWidget::AddToCanvas(UWidget* Widget, const FVector2D& Anchor,
	const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size, int32 ZOrder)
{
	UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Widget);
	if (Slot)
	{
		Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y, Anchor.X, Anchor.Y));
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
		Slot->ZOrder = ZOrder;
	}
	return Slot;
}

void UNeonHUDWidget::SetPanelVisible(UWidget* Widget, bool bVisible) const
{
	if (Widget)
	{
		Widget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UNeonHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RootCanvas = NewObject<UCanvasPanel>(this, TEXT("RootCanvas"));
	if (WidgetTree)
	{
		WidgetTree->RootWidget = RootCanvas;
	}

	DotTexture = UNeonLibrary::GetTexture(NeonAssets::TexDot);
	ArrowTexture = UNeonLibrary::GetTexture(NeonAssets::TexArrow);

	BuildHUDChrome();
	BuildMainMenu();
	BuildPauseMenu();
	BuildEndScreen();
}

void UNeonHUDWidget::BuildHUDChrome()
{
	// ---- mission panel (top-left) ----
	MissionPanel = MakePanel(FLinearColor(0.02f, 0.03f, 0.06f, 0.82f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		MissionTitleText = MakeText(TEXT("PICK UP THE PACKAGE"), 20.f, NeonGold);
		MissionDetailText = MakeText(TEXT("Follow the beacon"), 16.f, FLinearColor::White);
		MissionTimeBar = NewObject<UProgressBar>(this);
		MissionTimeBar->SetFillColorAndOpacity(FLinearColor(1.f, 0.8f, 0.15f));
		MissionTimeBar->SetPercent(1.f);
		BoxAdd(Box, MissionTitleText, 2.f);
		BoxAdd(Box, MissionDetailText, 6.f);
		BoxAdd(Box, MissionTimeBar, 0.f);
		MissionPanel->SetContent(Box);
	}
	AddToCanvas(MissionPanel, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(18.f, 16.f), FVector2D(450.f, 104.f), 2);

	// ---- money + stars (top-right) ----
	MoneyText = MakeText(TEXT("$350"), 30.f, FLinearColor(0.35f, 1.f, 0.5f), ETextJustify::Right);
	AddToCanvas(MoneyText, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-22.f, 14.f), FVector2D(380.f, 44.f), 3);

	StarsBox = NewObject<UHorizontalBox>(this);
	for (int32 i = 0; i < 5; ++i)
	{
		UTextBlock* Star = MakeText(TEXT("*"), 34.f, FLinearColor(0.25f, 0.25f, 0.3f), ETextJustify::Center);
		if (UHorizontalBoxSlot* Slot = StarsBox->AddChildToHorizontalBox(Star))
		{
			Slot->SetPadding(FMargin(2.f, 0.f, 2.f, 0.f));
		}
		StarTexts.Add(Star);
	}
	AddToCanvas(StarsBox, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-22.f, 56.f), FVector2D(240.f, 46.f), 3);

	// ---- health panel (bottom-left) ----
	HealthPanel = MakePanel(FLinearColor(0.02f, 0.03f, 0.06f, 0.82f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		HealthLabelText = MakeText(TEXT("HEALTH 100"), 15.f, FLinearColor::White);
		HealthBar = NewObject<UProgressBar>(this);
		HealthBar->SetFillColorAndOpacity(FLinearColor(0.3f, 0.95f, 0.45f));
		HealthBar->SetPercent(1.f);
		AmmoText = MakeText(TEXT("PISTOL 60 / 60"), 15.f, NeonCyan);
		BoxAdd(Box, HealthLabelText, 3.f);
		BoxAdd(Box, HealthBar, 6.f);
		BoxAdd(Box, AmmoText, 0.f);

		BustPanel = MakePanel(FLinearColor(0.45f, 0.05f, 0.05f, 0.92f));
		UVerticalBox* BustBox = NewObject<UVerticalBox>(this);
		UTextBlock* BustLabel = MakeText(TEXT("BUSTING... RUN!"), 15.f, FLinearColor(1.f, 0.35f, 0.3f));
		BustBar = NewObject<UProgressBar>(this);
		BustBar->SetFillColorAndOpacity(FLinearColor(1.f, 0.2f, 0.15f));
		BustBar->SetPercent(0.f);
		BoxAdd(BustBox, BustLabel, 3.f);
		BoxAdd(BustBox, BustBar, 0.f);
		BustPanel->SetContent(BustBox);
		BoxAdd(Box, BustPanel, 0.f);

		HealthPanel->SetContent(Box);
	}
	AddToCanvas(HealthPanel, FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(18.f, -18.f), FVector2D(330.f, 168.f), 2);

	// ---- vehicle panel (bottom-center) ----
	VehiclePanel = MakePanel(FLinearColor(0.02f, 0.03f, 0.06f, 0.82f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		SpeedText = MakeText(TEXT("0 MPH"), 34.f, FLinearColor::White, ETextJustify::Center);
		UTextBlock* VehLabel = MakeText(TEXT("VEHICLE"), 12.f, NeonCyan, ETextJustify::Center);
		VehicleHealthBar = NewObject<UProgressBar>(this);
		VehicleHealthBar->SetFillColorAndOpacity(FLinearColor(1.f, 0.62f, 0.18f));
		VehicleHealthBar->SetPercent(1.f);
		BoxAdd(Box, SpeedText, 3.f);
		BoxAdd(Box, VehLabel, 2.f);
		BoxAdd(Box, VehicleHealthBar, 0.f);
		VehiclePanel->SetContent(Box);
	}
	AddToCanvas(VehiclePanel, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -18.f), FVector2D(300.f, 118.f), 2);

	// ---- crosshair + controls hint ----
	CrosshairText = MakeText(TEXT("+"), 30.f, FLinearColor(1.f, 1.f, 1.f, 0.9f), ETextJustify::Center);
	AddToCanvas(CrosshairText, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0.f, 0.f), FVector2D(44.f, 44.f), 6);

	ControlsHintText = MakeText(TEXT("WASD Drive/Move | E Enter Car | Mouse Aim | Click Fire | Shift Sprint | Esc Pause"),
		15.f, FLinearColor(0.85f, 0.88f, 0.95f, 0.9f), ETextJustify::Center);
	AddToCanvas(ControlsHintText, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -150.f), FVector2D(940.f, 30.f), 3);

	// ---- minimap (bottom-right) ----
	MinimapPanel = MakePanel(FLinearColor(0.02f, 0.03f, 0.05f, 0.92f));
	MinimapPanel->SetPadding(FMargin(5.f, 5.f, 5.f, 5.f));
	MinimapCanvas = NewObject<UCanvasPanel>(this);
	MinimapPanel->SetContent(MinimapCanvas);
	AddToCanvas(MinimapPanel, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-18.f, -18.f), FVector2D(232.f, 232.f), 2);

	auto AddMiniChild = [this](UWidget* Child, const FVector2D& Size, int32 ZOrder, int32 InitZ) -> UCanvasPanelSlot*
	{
		UCanvasPanelSlot* Slot = MinimapCanvas->AddChildToCanvas(Child);
		if (Slot)
		{
			Slot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			Slot->SetAlignment(FVector2D(0.5f, 0.5f));
			Slot->SetPosition(FVector2D(111.f, 111.f));
			Slot->SetSize(Size);
			Slot->ZOrder = ZOrder;
			(void)InitZ;
		}
		return Slot;
	};

	UImage* BaseImage = NewObject<UImage>(this);
	if (UTexture2D* MapTex = UNeonLibrary::GetTexture(NeonAssets::TexMinimap))
	{
		BaseImage->SetBrushFromTexture(MapTex);
	}
	BaseImage->SetColorAndOpacity(FLinearColor::White);
	if (UCanvasPanelSlot* Slot = MinimapCanvas->AddChildToCanvas(BaseImage))
	{
		Slot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		Slot->SetAlignment(FVector2D(0.f, 0.f));
		Slot->SetPosition(FVector2D(0.f, 0.f));
		Slot->SetSize(FVector2D(222.f, 222.f));
		Slot->ZOrder = 0;
	}

	MinimapArrowImage = NewObject<UImage>(this);
	if (ArrowTexture)
	{
		MinimapArrowImage->SetBrushFromTexture(ArrowTexture);
	}
	MinimapArrowImage->SetColorAndOpacity(FLinearColor::White);
	MinimapArrowImage->RenderTransformPivot = FVector2D(0.5f, 0.5f);
	MinimapArrowSlot = AddMiniChild(MinimapArrowImage, FVector2D(36.f, 36.f), 5, 0);

	for (int32 i = 0; i < 56; ++i)
	{
		UImage* Blip = NewObject<UImage>(this);
		if (DotTexture)
		{
			Blip->SetBrushFromTexture(DotTexture);
		}
		Blip->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanelSlot* Slot = AddMiniChild(Blip, FVector2D(9.f, 9.f), 3, 0);
		BlipImages.Add(Blip);
		BlipSlots.Add(Slot);
	}

	// ---- toast panel (top-center) ----
	ToastPanel = MakePanel(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		ToastTitleText = MakeText(TEXT(""), 24.f, FLinearColor::White, ETextJustify::Center);
		ToastSubtitleText = MakeText(TEXT(""), 15.f, FLinearColor(0.85f, 0.88f, 0.95f), ETextJustify::Center);
		BoxAdd(Box, ToastTitleText, 2.f);
		BoxAdd(Box, ToastSubtitleText, 0.f);
		ToastPanel->SetContent(Box);
	}
	AddToCanvas(ToastPanel, FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 122.f), FVector2D(580.f, 88.f), 10);
	SetPanelVisible(ToastPanel, false);
}

void UNeonHUDWidget::BuildMainMenu()
{
	MainMenuPanel = MakePanel(FLinearColor(0.015f, 0.02f, 0.05f, 0.90f));
	MainMenuPanel->SetPadding(FMargin(34.f, 30.f, 34.f, 30.f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		BoxAddSpacer(Box, 46.f, this);
		BoxAdd(Box, MakeText(TEXT("NEON"), 56.f, NeonPink), 0.f);
		BoxAdd(Box, MakeText(TEXT("VELOCITY"), 56.f, NeonCyan), 6.f);
		BoxAdd(Box, MakeText(TEXT("G R A N D   A U T O  //  V I C E   D I S T R I C T"), 15.f, FLinearColor(0.62f, 0.68f, 0.85f)), 16.f);

		UTextBlock* Tagline = MakeText(
			TEXT("Rip through a neon-drenched open city. Jack cars, outrun the Vice District police, and stack cash on deliveries - all with a full day/night cycle and dynamic city lighting."),
			17.f, FLinearColor(0.88f, 0.9f, 0.96f));
		Tagline->SetAutoWrapText(true);
		BoxAdd(Box, Tagline, 24.f);

		UButton* StartButton = MakeButton(TEXT("START ENGINE"), 22.f, FLinearColor(0.85f, 0.12f, 0.42f));
		StartButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleStartClicked);
		BoxAdd(Box, StartButton, 10.f);

		UButton* HelpButton = MakeButton(TEXT("HOW TO PLAY"), 19.f, FLinearColor(0.09f, 0.13f, 0.26f));
		HelpButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleHelpClicked);
		BoxAdd(Box, HelpButton, 10.f);

		UButton* QuitButton = MakeButton(TEXT("QUIT GAME"), 19.f, FLinearColor(0.22f, 0.08f, 0.10f));
		QuitButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleQuitGameClicked);
		BoxAdd(Box, QuitButton, 18.f);

		BoxAdd(Box, MakeText(TEXT("NEON VELOCITY | Unreal Engine 5.4 | v1.0.0"), 13.f, FLinearColor(0.5f, 0.55f, 0.7f)), 0.f);
		MainMenuPanel->SetContent(Box);
	}
	AddToCanvas(MainMenuPanel, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(570.f, 3000.f), 20);

	// ---- help panel ----
	HelpPanel = MakePanel(FLinearColor(0.015f, 0.02f, 0.05f, 0.93f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		BoxAdd(Box, MakeText(TEXT("HOW TO PLAY"), 24.f, NeonCyan), 10.f);
		static const TCHAR* Rows[][2] = {
			{ TEXT("WASD / Arrows"), TEXT("Drive & move") },
			{ TEXT("E"), TEXT("Enter / exit vehicle") },
			{ TEXT("Mouse"), TEXT("Look & aim") },
			{ TEXT("Left Click"), TEXT("Fire pistol (on foot)") },
			{ TEXT("Shift"), TEXT("Sprint") },
			{ TEXT("Space"), TEXT("Jump / handbrake drift") },
			{ TEXT("H"), TEXT("Horn") },
			{ TEXT("R"), TEXT("Reload") },
			{ TEXT("Esc / P"), TEXT("Pause") }
		};
		for (const auto& Row : Rows)
		{
			UHorizontalBox* Line = NewObject<UHorizontalBox>(this);
			UTextBlock* KeyText = MakeText(Row[0], 16.f, NeonGold);
			UTextBlock* ActionText = MakeText(Row[1], 16.f, FLinearColor::White);
			if (UHorizontalBoxSlot* S1 = Line->AddChildToHorizontalBox(KeyText))
			{
				S1->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
			}
			Line->AddChildToHorizontalBox(ActionText);
			BoxAdd(Box, Line, 7.f);
		}
		BoxAddSpacer(Box, 14.f, this);
		UTextBlock* Goal = MakeText(
			TEXT("GOAL: Follow the yellow beacon. Pick up packages and deliver them before the timer runs out. Crime raises your wanted stars - lose the heat (and keep moving) to cool down. Don't get pinned by a cruiser!"),
			16.f, FLinearColor(0.88f, 0.9f, 0.96f));
		Goal->SetAutoWrapText(true);
		BoxAdd(Box, Goal, 0.f);
		HelpPanel->SetContent(Box);
	}
	AddToCanvas(HelpPanel, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-24.f, 24.f), FVector2D(470.f, 640.f), 21);
	SetPanelVisible(HelpPanel, false);
}

void UNeonHUDWidget::BuildPauseMenu()
{
	PausePanel = MakePanel(FLinearColor(0.015f, 0.02f, 0.05f, 0.94f));
	PausePanel->SetPadding(FMargin(34.f, 28.f, 34.f, 28.f));
	{
		UVerticalBox* Box = NewObject<UVerticalBox>(this);
		BoxAdd(Box, MakeText(TEXT("PAUSED"), 40.f, FLinearColor::White, ETextJustify::Center), 6.f);
		PauseStatsText = MakeText(TEXT(""), 16.f, NeonCyan, ETextJustify::Center);
		BoxAdd(Box, PauseStatsText, 18.f);

		UButton* ResumeButton = MakeButton(TEXT("RESUME"), 20.f, FLinearColor(0.85f, 0.12f, 0.42f));
		ResumeButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleResumeClicked);
		BoxAdd(Box, ResumeButton, 10.f);

		UButton* RestartButton = MakeButton(TEXT("RESTART RUN"), 19.f, FLinearColor(0.09f, 0.13f, 0.26f));
		RestartButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleRestartClicked);
		BoxAdd(Box, RestartButton, 10.f);

		UButton* QuitButton = MakeButton(TEXT("QUIT TO MENU"), 19.f, FLinearColor(0.22f, 0.08f, 0.10f));
		QuitButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleQuitToMenuClicked);
		BoxAdd(Box, QuitButton, 16.f);

		BoxAdd(Box, MakeText(TEXT("Esc / P to resume"), 14.f, FLinearColor(0.55f, 0.6f, 0.75f), ETextJustify::Center), 0.f);
		PausePanel->SetContent(Box);
	}
	AddToCanvas(PausePanel, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0.f, 0.f), FVector2D(480.f, 440.f), 30);
	SetPanelVisible(PausePanel, false);
}

void UNeonHUDWidget::BuildEndScreen()
{
	CenterMessageText = MakeText(TEXT("WASTED"), 84.f, FLinearColor(0.95f, 0.16f, 0.16f), ETextJustify::Center);
	AddToCanvas(CenterMessageText, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0.f, -120.f), FVector2D(1000.f, 120.f), 31);

	CenterSubText = MakeText(TEXT(""), 19.f, FLinearColor::White, ETextJustify::Center);
	AddToCanvas(CenterSubText, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0.f, -24.f), FVector2D(860.f, 40.f), 31);

	RespawnButton = MakeButton(TEXT("RESPAWN"), 20.f, FLinearColor(0.12f, 0.28f, 0.8f));
	RespawnButton->OnClicked.AddDynamic(this, &UNeonHUDWidget::HandleRespawnClicked);
	if (RespawnButton->GetContent())
	{
		RespawnButtonLabel = Cast<UTextBlock>(RespawnButton->GetContent());
	}
	AddToCanvas(RespawnButton, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0.f, 70.f), FVector2D(360.f, 64.f), 31);

	SetPanelVisible(CenterMessageText, false);
	SetPanelVisible(CenterSubText, false);
	SetPanelVisible(RespawnButton, false);
}

void UNeonHUDWidget::HandleStartClicked()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetOwningPlayerController()))
	{
		PC->StartGameFromMenu();
	}
}

void UNeonHUDWidget::HandleResumeClicked()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetOwningPlayerController()))
	{
		PC->ResumeGame();
	}
}

void UNeonHUDWidget::HandleRestartClicked()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetOwningPlayerController()))
	{
		PC->RestartRunFromPause();
	}
}

void UNeonHUDWidget::HandleQuitToMenuClicked()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetOwningPlayerController()))
	{
		PC->QuitToMainMenu();
	}
}

void UNeonHUDWidget::HandleRespawnClicked()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetOwningPlayerController()))
	{
		PC->RespawnFromEndScreen();
	}
}

void UNeonHUDWidget::HandleHelpClicked()
{
	bShowHelp = !bShowHelp;
}

void UNeonHUDWidget::HandleQuitGameClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
}

void UNeonHUDWidget::QueueToast(const FString& Title, const FString& Subtitle,
	const FLinearColor& Color, float Duration)
{
	FNeonToastItem Item;
	Item.Title = Title;
	Item.Subtitle = Subtitle;
	Item.Color = Color;
	Item.Duration = Duration;
	ToastQueue.Add(Item);
	while (ToastQueue.Num() > 5)
	{
		ToastQueue.RemoveAt(0);
	}
}

void UNeonHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (InDeltaTime <= 0.f)
	{
		return;
	}
	UpdateHUD(InDeltaTime);
	UpdateToasts(InDeltaTime);
	UpdateMinimap();
}

void UNeonHUDWidget::UpdateToasts(float DeltaTime)
{
	if (!bHasCurrentToast)
	{
		if (ToastQueue.Num() == 0)
		{
			SetPanelVisible(ToastPanel, false);
			return;
		}
		CurrentToast = ToastQueue[0];
		ToastQueue.RemoveAt(0);
		CurrentToast.TimeLeft = CurrentToast.Duration;
		bHasCurrentToast = true;
		if (ToastTitleText)
		{
			ToastTitleText->SetText(FText::FromString(CurrentToast.Title));
			ToastTitleText->SetColorAndOpacity(FSlateColor(CurrentToast.Color));
		}
		if (ToastSubtitleText)
		{
			ToastSubtitleText->SetText(FText::FromString(CurrentToast.Subtitle));
		}
		SetPanelVisible(ToastPanel, true);
	}

	CurrentToast.TimeLeft -= DeltaTime;
	const float Total = FMath::Max(CurrentToast.Duration, 0.01f);
	float Alpha = 1.f;
	if (CurrentToast.TimeLeft < 0.35f)
	{
		Alpha = FMath::Clamp(CurrentToast.TimeLeft / 0.35f, 0.f, 1.f);
	}
	else if (CurrentToast.Duration - CurrentToast.TimeLeft < 0.15f)
	{
		Alpha = FMath::Clamp((CurrentToast.Duration - CurrentToast.TimeLeft) / 0.15f, 0.f, 1.f);
	}
	if (ToastPanel)
	{
		ToastPanel->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, Alpha));
	}
	if (CurrentToast.TimeLeft <= 0.f)
	{
		bHasCurrentToast = false;
		SetPanelVisible(ToastPanel, false);
		if (ToastQueue.Num() > 0)
		{
			UpdateToasts(0.f);
		}
	}
}

FString UNeonHUDWidget::FormatMoney(int32 Value) const
{
	const bool bNegative = Value < 0;
	const FString Digits = FString::Printf(TEXT("%d"), FMath::Abs(Value));
	FString Result;
	const int32 Len = Digits.Len();
	for (int32 i = 0; i < Len; ++i)
	{
		if (i > 0 && (Len - i) % 3 == 0)
		{
			Result += TEXT(",");
		}
		Result += Digits.Mid(i, 1);
	}
	return (bNegative ? TEXT("-$") : TEXT("$")) + Result;
}

FString UNeonHUDWidget::FormatClockTime(float Seconds) const
{
	const int32 Total = FMath::Max(0, FMath::CeilToInt(Seconds));
	return FString::Printf(TEXT("%d:%02d"), Total / 60, Total % 60);
}

void UNeonHUDWidget::UpdateHUD(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	const EGamePhase Phase = Sub->Phase;
	const bool bPlaying = Phase == EGamePhase::Playing;
	const bool bInGame = bPlaying || Phase == EGamePhase::Paused;
	if (bPlaying)
	{
		RunElapsed += DeltaTime;
	}

	SetPanelVisible(MoneyText, bInGame);
	SetPanelVisible(StarsBox, bInGame);
	SetPanelVisible(HealthPanel, bInGame);
	SetPanelVisible(MinimapPanel, bInGame);
	SetPanelVisible(MainMenuPanel, Phase == EGamePhase::MainMenu);
	SetPanelVisible(HelpPanel, Phase == EGamePhase::MainMenu && bShowHelp);
	SetPanelVisible(PausePanel, Phase == EGamePhase::Paused);
	SetPanelVisible(ControlsHintText, bPlaying && RunElapsed < 18.f);
	SetPanelVisible(CrosshairText, bPlaying && !Sub->PlayerVehicle);

	if (Phase != LastHUDPhase)
	{
		if (Phase == EGamePhase::Wasted && CenterMessageText)
		{
			CenterMessageText->SetText(FText::FromString(TEXT("W A S T E D")));
			CenterMessageText->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.16f, 0.16f)));
		}
		else if (Phase == EGamePhase::Busted && CenterMessageText)
		{
			CenterMessageText->SetText(FText::FromString(TEXT("B U S T E D")));
			CenterMessageText->SetColorAndOpacity(FSlateColor(FLinearColor(0.3f, 0.55f, 1.f)));
		}
		if (CenterSubText)
		{
			CenterSubText->SetText(FText::FromString(
				Phase == EGamePhase::Wasted
					? TEXT("The city is unforgiving. Hospital bill: $100")
					: Phase == EGamePhase::Busted
						? TEXT("Vice District PD has a cot with your name on it. Fine: $150")
						: FString()));
		}
		if (RespawnButtonLabel)
		{
			RespawnButtonLabel->SetText(FText::FromString(
				Phase == EGamePhase::Wasted ? TEXT("RESPAWN  (-$100)") : TEXT("PAY FINE & RELEASE  (-$150)")));
		}
		if (RespawnButton)
		{
			RespawnButton->SetColorAndOpacity(Phase == EGamePhase::Wasted
				? FLinearColor(0.75f, 0.12f, 0.14f)
				: FLinearColor(0.10f, 0.25f, 0.8f));
		}
		if (Phase == EGamePhase::Paused && PauseStatsText)
		{
			PauseStatsText->SetText(FText::FromString(FString::Printf(
				TEXT("Cash %s  |  Jobs done: %d  |  Wanted: %d stars"),
				*FormatMoney(Sub->Money), Sub->CompletedDeliveries, Sub->GetWantedLevel())));
		}
		LastHUDPhase = Phase;
	}
	const bool bEndScreen = Phase == EGamePhase::Wasted || Phase == EGamePhase::Busted;
	SetPanelVisible(CenterMessageText, bEndScreen);
	SetPanelVisible(CenterSubText, bEndScreen);
	SetPanelVisible(RespawnButton, bEndScreen);
	SetPanelVisible(ToastPanel, bEndScreen ? false : (ToastPanel && ToastPanel->GetVisibility() != ESlateVisibility::Collapsed));

	if (!bInGame)
	{
		return;
	}

	// money
	if (MoneyText && Sub->Money != LastMoneyShown)
	{
		LastMoneyShown = Sub->Money;
		MoneyText->SetText(FText::FromString(FormatMoney(Sub->Money)));
	}

	// wanted stars
	const int32 Level = Sub->GetWantedLevel();
	const float Progress = Sub->GetWantedProgress();
	for (int32 i = 0; i < StarTexts.Num(); ++i)
	{
		FLinearColor C(0.25f, 0.25f, 0.3f);
		if (i < Level)
		{
			C = NeonGold;
		}
		else if (i == Level && Level < 5 && Progress > 0.02f)
		{
			C = FLinearColor(0.55f, 0.38f, 0.1f);
		}
		StarTexts[i]->SetColorAndOpacity(FSlateColor(C));
	}

	// health / ammo
	float Health = 100.f;
	if (Sub->PlayerCharacter)
	{
		Health = Sub->PlayerCharacter->GetHealth();
	}
	if (HealthBar)
	{
		HealthBar->SetPercent(FMath::Clamp(Health / 100.f, 0.f, 1.f));
		HealthBar->SetFillColorAndOpacity(Health > 45.f
			? FLinearColor(0.3f, 0.95f, 0.45f)
			: Health > 20.f ? FLinearColor(1.f, 0.62f, 0.18f) : FLinearColor(0.95f, 0.2f, 0.18f));
	}
	const int32 HealthInt = FMath::RoundToInt(Health);
	if (Sub->PlayerCharacter && HealthInt != LastHealthShown)
	{
		LastHealthShown = HealthInt;
		HealthLabelText->SetText(FText::FromString(FString::Printf(TEXT("HEALTH %d"), HealthInt)));
	}

	const bool bDriving = Sub->PlayerVehicle && Sub->PlayerPawn == (APawn*)Sub->PlayerVehicle;
	SetPanelVisible(VehiclePanel, bDriving);
	SetPanelVisible(AmmoText, !bDriving && Sub->PlayerCharacter != nullptr);
	if (Sub->PlayerCharacter && AmmoText)
	{
		if (Sub->PlayerCharacter->IsReloading())
		{
			AmmoText->SetText(FText::FromString(TEXT("PISTOL  RELOADING...")));
		}
		else
		{
			AmmoText->SetText(FText::FromString(FString::Printf(TEXT("PISTOL  %d / 60"), Sub->PlayerCharacter->GetAmmo())));
		}
	}
	if (bDriving)
	{
		const int32 MPH = FMath::RoundToInt(Sub->PlayerVehicle->GetSpeedKmh() * 0.621371f);
		if (SpeedText && MPH != LastSpeedShown)
		{
			LastSpeedShown = MPH;
			SpeedText->SetText(FText::FromString(FString::Printf(TEXT("%d MPH"), MPH)));
		}
		if (VehicleHealthBar)
		{
			VehicleHealthBar->SetPercent(FMath::Clamp(Sub->PlayerVehicle->GetHealth() / 100.f, 0.f, 1.f));
		}
	}

	SetPanelVisible(BustPanel, Sub->BustMeter > 0.01f);
	if (BustBar)
	{
		BustBar->SetPercent(FMath::Clamp(Sub->BustMeter, 0.f, 1.f));
	}

	// mission
	const bool bMission = Sub->Mission.bActive;
	SetPanelVisible(MissionPanel, bMission);
	if (bMission)
	{
		FString Detail;
		if (Sub->PlayerPawn)
		{
			const float DistM = FVector::Dist2D(Sub->PlayerPawn->GetActorLocation(), Sub->Mission.Target) / 100.f;
			Detail = FString::Printf(TEXT("%s  |  %.0f m"), *Sub->Mission.Hint, DistM);
			if (Sub->Mission.bHasTimer)
			{
				Detail += FString::Printf(TEXT("  |  TIME %s"), *FormatClockTime(Sub->Mission.TimeRemaining));
			}
		}
		if (Detail != LastMissionDetailShown)
		{
			LastMissionDetailShown = Detail;
			MissionDetailText->SetText(FText::FromString(Detail));
		}
		if (Sub->Mission.Title != LastMissionTitleShown)
		{
			LastMissionTitleShown = Sub->Mission.Title;
			MissionTitleText->SetText(FText::FromString(Sub->Mission.Title));
		}
		if (MissionTimeBar)
		{
			SetPanelVisible(MissionTimeBar, Sub->Mission.bHasTimer);
			if (Sub->Mission.bHasTimer && Sub->Mission.InitialTime > 0.f)
			{
				const float Frac = FMath::Clamp(Sub->Mission.TimeRemaining / Sub->Mission.InitialTime, 0.f, 1.f);
				MissionTimeBar->SetPercent(Frac);
				MissionTimeBar->SetFillColorAndOpacity(Frac < 0.25f
					? FLinearColor(0.95f, 0.2f, 0.15f)
					: NeonGold);
			}
		}
	}
}

void UNeonHUDWidget::UpdateMinimap()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || !Sub->PlayerPawn || !MinimapArrowSlot)
	{
		return;
	}
	if (Sub->Phase != EGamePhase::Playing && Sub->Phase != EGamePhase::Paused)
	{
		return;
	}

	const float CanvasSize = 222.f;
	const float Center = CanvasSize * 0.5f;
	auto WorldToMap = [&](const FVector& WorldPos) -> FVector2D
	{
		const float U = (WorldPos.X + NeonCity::CityHalfExtent) / (NeonCity::CityHalfExtent * 2.f);
		const float V = (WorldPos.Y + NeonCity::CityHalfExtent) / (NeonCity::CityHalfExtent * 2.f);
		return FVector2D((0.076f + U * 0.848f) * CanvasSize, (0.076f + V * 0.848f) * CanvasSize);
	};
	auto ClampToCircle = [&](FVector2D& MapPos)
	{
		const FVector2D Offset = MapPos - FVector2D(Center, Center);
		const float Len = Offset.Size();
		const float MaxR = Center - 12.f;
		if (Len > MaxR && Len > 0.01f)
		{
			MapPos = FVector2D(Center, Center) + Offset * (MaxR / Len);
		}
	};

	const FVector PlayerPos = Sub->PlayerPawn->GetActorLocation();
	FVector2D ArrowPos = WorldToMap(PlayerPos);
	ClampToCircle(ArrowPos);
	MinimapArrowSlot->SetPosition(ArrowPos);
	if (MinimapArrowImage)
	{
		MinimapArrowImage->RenderTransformAngle = Sub->PlayerPawn->GetActorRotation().Yaw;
	}

	struct FLocalBlip
	{
		FVector2D Pos;
		FLinearColor Color;
		float Size;
	};
	TArray<FLocalBlip> Blips;
	const float TimeNow = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	if (Sub->Mission.bActive)
	{
		FVector2D MP = WorldToMap(Sub->Mission.Target);
		ClampToCircle(MP);
		const float Pulse = 0.75f + 0.25f * FMath::Sin(TimeNow * 5.f);
		Blips.Add({ MP, FLinearColor(1.f, 0.82f, 0.12f, Pulse), 17.f });
	}

	const bool bRedPhase = int32(TimeNow * 2.f) % 2 == 0;
	for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
	{
		if (!IsValid(Vehicle) || Vehicle == Sub->PlayerVehicle)
		{
			continue;
		}
		if (Vehicle->GetVehicleKind() == ENeonVehicleKind::Police)
		{
			FVector2D BP = WorldToMap(Vehicle->GetActorLocation());
			ClampToCircle(BP);
			Blips.Add({ BP, bRedPhase ? FLinearColor(1.f, 0.15f, 0.15f) : FLinearColor(0.2f, 0.4f, 1.f), 13.f });
		}
	}
	for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
	{
		if (!IsValid(Vehicle) || Vehicle == Sub->PlayerVehicle)
		{
			continue;
		}
		if (Vehicle->GetVehicleKind() == ENeonVehicleKind::Traffic)
		{
			FVector2D BP = WorldToMap(Vehicle->GetActorLocation());
			ClampToCircle(BP);
			Blips.Add({ BP, FLinearColor(0.62f, 0.68f, 0.8f, 0.85f), 7.f });
		}
	}

	for (int32 i = 0; i < BlipImages.Num(); ++i)
	{
		if (i < Blips.Num() && BlipSlots[i])
		{
			BlipSlots[i]->SetPosition(Blips[i].Pos);
			BlipSlots[i]->SetSize(FVector2D(Blips[i].Size, Blips[i].Size));
			BlipImages[i]->SetColorAndOpacity(Blips[i].Color);
			BlipImages[i]->SetVisibility(ESlateVisibility::Visible);
		}
		else if (BlipImages[i])
		{
			BlipImages[i]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}
