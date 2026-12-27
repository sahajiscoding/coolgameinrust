#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NeonTypes.h"
#include "NeonHUDWidget.generated.h"

class UCanvasPanel;
class UCanvasPanelSlot;
class UTextBlock;
class UProgressBar;
class UBorder;
class UButton;
class UImage;
class UTexture2D;

struct FNeonToastItem
{
	FString Title;
	FString Subtitle;
	FLinearColor Color = FLinearColor::White;
	float Duration = 2.6f;
	float TimeLeft = 0.f;
};

/**
 * Entire game UI built in C++ UMG (no designer assets required):
 * HUD (mission/money/stars/health/minimap/toasts), main menu + help,
 * pause menu, wasted/busted screens. Polls the world subsystem each tick.
 */
UCLASS()
class NEONVELOCITY_API UNeonHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UNeonHUDWidget(const FObjectInitializer& ObjectInitializer);

	void QueueToast(const FString& Title, const FString& Subtitle,
		const FLinearColor& Color, float Duration);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void HandleStartClicked();
	UFUNCTION() void HandleResumeClicked();
	UFUNCTION() void HandleRestartClicked();
	UFUNCTION() void HandleQuitToMenuClicked();
	UFUNCTION() void HandleRespawnClicked();
	UFUNCTION() void HandleHelpClicked();
	UFUNCTION() void HandleQuitGameClicked();

	UTextBlock* MakeText(const FString& Text, float Size, const FLinearColor& Color,
		ETextJustify::Type Justify = ETextJustify::Left);
	UBorder* MakePanel(const FLinearColor& Color);
	UButton* MakeButton(const FString& Label, float FontSize, const FLinearColor& Background);
	UCanvasPanelSlot* AddToCanvas(UWidget* Widget, const FVector2D& Anchor, const FVector2D& Alignment,
		const FVector2D& Position, const FVector2D& Size, int32 ZOrder = 0);

	void BuildMainMenu();
	void BuildPauseMenu();
	void BuildEndScreen();
	void BuildHUDChrome();
	void UpdateHUD(float DeltaTime);
	void UpdateToasts(float DeltaTime);
	void UpdateMinimap();
	FString FormatMoney(int32 Value) const;
	FString FormatClockTime(float Seconds) const;
	void SetPanelVisible(UWidget* Widget, bool bVisible) const;

	// ---- HUD chrome ----
	UCanvasPanel* RootCanvas = nullptr;
	UBorder* MissionPanel = nullptr;
	UTextBlock* MissionTitleText = nullptr;
	UTextBlock* MissionDetailText = nullptr;
	UProgressBar* MissionTimeBar = nullptr;
	UTextBlock* MoneyText = nullptr;
	UHorizontalBox* StarsBox = nullptr;
	TArray<UTextBlock*> StarTexts;
	UBorder* HealthPanel = nullptr;
	UTextBlock* HealthLabelText = nullptr;
	UProgressBar* HealthBar = nullptr;
	UTextBlock* AmmoText = nullptr;
	UBorder* BustPanel = nullptr;
	UProgressBar* BustBar = nullptr;
	UBorder* VehiclePanel = nullptr;
	UTextBlock* SpeedText = nullptr;
	UProgressBar* VehicleHealthBar = nullptr;
	UTextBlock* CrosshairText = nullptr;
	UTextBlock* ControlsHintText = nullptr;

	UBorder* MinimapPanel = nullptr;
	UCanvasPanel* MinimapCanvas = nullptr;
	UImage* MinimapArrowImage = nullptr;
	UCanvasPanelSlot* MinimapArrowSlot = nullptr;
	TArray<UImage*> BlipImages;
	TArray<UCanvasPanelSlot*> BlipSlots;
	UTexture2D* DotTexture = nullptr;
	UTexture2D* ArrowTexture = nullptr;

	// ---- toasts ----
	UBorder* ToastPanel = nullptr;
	UTextBlock* ToastTitleText = nullptr;
	UTextBlock* ToastSubtitleText = nullptr;
	TArray<FNeonToastItem> ToastQueue;
	FNeonToastItem CurrentToast;
	bool bHasCurrentToast = false;

	// ---- main menu ----
	UBorder* MainMenuPanel = nullptr;
	UBorder* HelpPanel = nullptr;
	bool bShowHelp = false;

	// ---- pause / end screens ----
	UBorder* PausePanel = nullptr;
	UTextBlock* CenterMessageText = nullptr;
	UTextBlock* CenterSubText = nullptr;
	UButton* RespawnButton = nullptr;
	UTextBlock* RespawnButtonLabel = nullptr;

	EGamePhase LastHUDPhase = EGamePhase::MainMenu;
	float RunElapsed = 0.f;
	int32 LastMoneyShown = -1;
	int32 LastHealthShown = -1;
	int32 LastSpeedShown = -1;
	FString LastMissionTitleShown;
	FString LastMissionDetailShown;
};
