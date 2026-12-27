#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NeonPlayerController.generated.h"

class UNeonHUDWidget;
class ANeonVehiclePawn;
class ANeonPlayerCharacter;
class ACameraActor;

/**
 * Owns the game flow around the pawns: main-menu attract camera, HUD widget,
 * enter/exit vehicles, pause, wasted/busted, toasts and crash shake.
 * World pausing is logical (EGamePhase): our actors gate their ticks on it,
 * which keeps menu widgets fully interactive.
 */
UCLASS()
class NEONVELOCITY_API ANeonPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANeonPlayerController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void OnPossess(APawn* InPawn) override;

	void RequestToggleVehicleInteraction();
	void StartGameFromMenu();
	void ResumeGame();
	void RestartRunFromPause();
	void QuitToMainMenu();
	void RespawnFromEndScreen();
	void OnPlayerWasted();
	void OnPlayerBusted();
	void ShowToast(const FString& Title, const FString& Subtitle,
		const FLinearColor& Color, float Duration = 2.6f);
	void NotifyCrash(float Intensity);

	UNeonHUDWidget* GetHUDWidget() const { return HUDWidget; }

protected:
	void EnterVehicle(ANeonVehiclePawn* Vehicle);
	void ExitVehicleToCharacter();
	void TogglePause();
	void RefreshInputForPhase();
	void SpawnMenuCameraIfNeeded();
	bool HandlePauseKeyPoll();

	UNeonHUDWidget* HUDWidget = nullptr;
	ACameraActor* MenuCameraActor = nullptr;
	float MenuCameraTime = 0.f;
	bool bPauseKeyWasDown = false;
	float CrashShakeTime = 0.f;
	float CrashShakeIntensity = 0.f;
};
