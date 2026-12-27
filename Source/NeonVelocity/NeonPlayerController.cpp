#include "NeonPlayerController.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "NeonVehiclePawn.h"
#include "NeonPlayerCharacter.h"
#include "NeonCityDirector.h"
#include "NeonHUDWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/KismetMathLibrary.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"

ANeonPlayerController::ANeonPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void ANeonPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalPlayerController())
	{
		return;
	}
	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->PlayerController = this;
	}

	SpawnMenuCameraIfNeeded();

	HUDWidget = CreateWidget<UNeonHUDWidget>(this, UNeonHUDWidget::StaticClass());
	if (HUDWidget)
	{
		HUDWidget->AddToViewport(5);
	}

	RefreshInputForPhase();
	if (MenuCameraActor)
	{
		SetViewTargetWithBlend(MenuCameraActor, 0.f);
	}
}

void ANeonPlayerController::SpawnMenuCameraIfNeeded()
{
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		MenuCameraActor = *It;
		break;
	}
	if (!MenuCameraActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		MenuCameraActor = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),
			FVector(6000.f, -6000.f, 3800.f), FRotator(-32.f, 45.f, 0.f), Params);
		if (MenuCameraActor)
		{
			MenuCameraActor->SetActorLabel(TEXT("NeonMenuCamera"));
		}
	}
}

void ANeonPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || !InPawn)
	{
		return;
	}
	Sub->PlayerPawn = InPawn;
	if (ANeonPlayerCharacter* Character = Cast<ANeonPlayerCharacter>(InPawn))
	{
		Sub->PlayerCharacter = Character;
		if (Sub->PlayerVehicle)
		{
			Sub->PlayerVehicle->SetPlayerDriven(false);
			Sub->PlayerVehicle = nullptr;
		}
		Character->SetActorHiddenInGame(false);
	}
	else if (ANeonVehiclePawn* Vehicle = Cast<ANeonVehiclePawn>(InPawn))
	{
		Sub->PlayerVehicle = Vehicle;
		Vehicle->SetPlayerDriven(true);
	}
}

void ANeonPlayerController::RefreshInputForPhase()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	const EGamePhase Phase = Sub ? Sub->Phase : EGamePhase::MainMenu;
	if (Phase == EGamePhase::Playing)
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
	else
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
	}
}

bool ANeonPlayerController::HandlePauseKeyPoll()
{
	const bool bDown = IsInputKeyDown(EKeys::Escape) || IsInputKeyDown(EKeys::P);
	const bool bPressed = bDown && !bPauseKeyWasDown;
	bPauseKeyWasDown = bDown;
	return bPressed;
}

void ANeonPlayerController::TogglePause()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	if (Sub->Phase == EGamePhase::Playing)
	{
		Sub->Phase = EGamePhase::Paused;
		RefreshInputForPhase();
	}
	else if (Sub->Phase == EGamePhase::Paused)
	{
		ResumeGame();
	}
}

void ANeonPlayerController::ResumeGame()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	Sub->Phase = EGamePhase::Playing;
	RefreshInputForPhase();
}

void ANeonPlayerController::StartGameFromMenu()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	Sub->Phase = EGamePhase::Playing;
	if (GetPawn())
	{
		SetViewTargetWithBlend(GetPawn(), 0.9f);
	}
	RefreshInputForPhase();
	ShowToast(TEXT("NEON VELOCITY"), TEXT("Welcome to Vice District"), FLinearColor(1.f, 0.35f, 0.7f), 2.6f);
}

void ANeonPlayerController::RestartRunFromPause()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	if (Sub->PlayerVehicle && GetPawn() == (APawn*)Sub->PlayerVehicle)
	{
		ExitVehicleToCharacter();
	}
	if (Sub->Director)
	{
		Sub->Director->ResetRun();
	}
	Sub->Phase = EGamePhase::Playing;
	RefreshInputForPhase();
	ShowToast(TEXT("NEW RUN"), TEXT("Fresh start. Go get paid."), FLinearColor(0.4f, 0.9f, 1.f), 2.2f);
}

void ANeonPlayerController::QuitToMainMenu()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	Sub->Phase = EGamePhase::MainMenu;
	SpawnMenuCameraIfNeeded();
	if (MenuCameraActor)
	{
		SetViewTargetWithBlend(MenuCameraActor, 0.6f);
	}
	RefreshInputForPhase();
}

void ANeonPlayerController::RespawnFromEndScreen()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || !Sub->Director)
	{
		return;
	}
	const bool bBusted = (Sub->Phase == EGamePhase::Busted);
	if (Sub->PlayerVehicle && GetPawn() == (APawn*)Sub->PlayerVehicle)
	{
		ExitVehicleToCharacter();
	}
	Sub->Director->RespawnPlayer(bBusted);
	RefreshInputForPhase();
}

void ANeonPlayerController::OnPlayerWasted()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || Sub->Phase != EGamePhase::Playing)
	{
		return;
	}
	Sub->Phase = EGamePhase::Wasted;
	Sub->BustMeter = 0.f;
	RefreshInputForPhase();
}

void ANeonPlayerController::OnPlayerBusted()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || Sub->Phase == EGamePhase::Busted || Sub->Phase == EGamePhase::Wasted)
	{
		return;
	}
	Sub->Phase = EGamePhase::Busted;
	RefreshInputForPhase();
}

void ANeonPlayerController::ShowToast(const FString& Title, const FString& Subtitle,
	const FLinearColor& Color, float Duration)
{
	if (HUDWidget)
	{
		HUDWidget->QueueToast(Title, Subtitle, Color, Duration);
	}
}

void ANeonPlayerController::NotifyCrash(float Intensity)
{
	const float Clamped = FMath::Clamp(Intensity / 60.f, 0.f, 1.f);
	CrashShakeIntensity = FMath::Max(CrashShakeIntensity, Clamped);
	CrashShakeTime = FMath::Max(CrashShakeTime, 0.15f + 0.3f * Clamped);
}

void ANeonPlayerController::EnterVehicle(ANeonVehiclePawn* Vehicle)
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Vehicle || !Sub || !Sub->PlayerCharacter)
	{
		return;
	}
	if (Sub->Director)
	{
		Sub->Director->OnVehicleStolen(Vehicle);
	}
	ANeonPlayerCharacter* Character = Sub->PlayerCharacter;
	Possess(Vehicle);
	Character->SetActorHiddenInGame(true);
	Character->SetActorEnableCollision(false);
	if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		Move->DisableMovement();
	}
}

void ANeonPlayerController::ExitVehicleToCharacter()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || !Sub->PlayerVehicle || !Sub->PlayerCharacter)
	{
		return;
	}
	ANeonVehiclePawn* Vehicle = Sub->PlayerVehicle;
	ANeonPlayerCharacter* Character = Sub->PlayerCharacter;

	const FRotator VehicleRot = Vehicle->GetActorRotation();
	const FVector RightVec = FRotationMatrix(FRotator(0.f, VehicleRot.Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	const FVector ExitPos = Vehicle->GetActorLocation() + RightVec * (Vehicle->GetHalfWidth() + 240.f) + FVector(0.f, 0.f, 24.f);

	Character->SetActorLocation(ExitPos);
	Character->SetActorRotation(FRotator(0.f, VehicleRot.Yaw, 0.f));
	Character->SetActorHiddenInGame(false);
	Character->SetActorEnableCollision(true);
	if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Walking);
	}
	Vehicle->SetPlayerDriven(false);
	Possess(Character);
}

void ANeonPlayerController::RequestToggleVehicleInteraction()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || Sub->Phase != EGamePhase::Playing)
	{
		return;
	}
	if (Sub->PlayerVehicle && GetPawn() == (APawn*)Sub->PlayerVehicle)
	{
		if (FMath::Abs(Sub->PlayerVehicle->GetForwardSpeed()) > 500.f)
		{
			ShowToast(TEXT("TOO FAST"), TEXT("Slow down to get out"), FLinearColor(1.f, 0.6f, 0.2f), 1.4f);
			return;
		}
		ExitVehicleToCharacter();
		return;
	}

	ANeonPlayerCharacter* Character = Cast<ANeonPlayerCharacter>(GetPawn());
	if (!Character || Character->IsDowned())
	{
		return;
	}
	if (!Sub->Director)
	{
		return;
	}
	ANeonVehiclePawn* Vehicle = Sub->Director->FindNearestDrivableVehicle(Character->GetActorLocation(), 400.f);
	if (!Vehicle)
	{
		ShowToast(TEXT("NO CAR NEARBY"), TEXT("Get close to a vehicle and press E"), FLinearColor(1.f, 0.8f, 0.3f), 1.6f);
		return;
	}
	const float SpeedAbs = FMath::Abs(Vehicle->GetForwardSpeed());
	if (Vehicle->GetVehicleKind() == ENeonVehicleKind::Traffic && SpeedAbs > 260.f)
	{
		ShowToast(TEXT("TOO FAST"), TEXT("Slow the car down to carjack it"), FLinearColor(1.f, 0.6f, 0.2f), 1.6f);
		return;
	}
	if (Vehicle->GetVehicleKind() == ENeonVehicleKind::Police && SpeedAbs > 200.f)
	{
		ShowToast(TEXT("TOO FAST"), TEXT("You can't jump a moving cruiser"), FLinearColor(1.f, 0.6f, 0.2f), 1.6f);
		return;
	}
	EnterVehicle(Vehicle);
}

void ANeonPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!IsLocalPlayerController())
	{
		return;
	}
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}

	if (HandlePauseKeyPoll())
	{
		TogglePause();
	}

	if (Sub->Phase == EGamePhase::MainMenu && MenuCameraActor)
	{
		MenuCameraTime += DeltaTime;
		const float T = MenuCameraTime;
		const FVector CamPos(FMath::Sin(T * 0.055f) * 9000.f, FMath::Cos(T * 0.041f) * 9000.f,
			4300.f + FMath::Sin(T * 0.11f) * 650.f);
		MenuCameraActor->SetActorLocation(CamPos);
		MenuCameraActor->SetActorRotation(UKismetMathLibrary::FindLookAtRotation(CamPos, FVector(0.f, 0.f, 250.f)));
		if (GetViewTarget() != MenuCameraActor)
		{
			SetViewTarget(MenuCameraActor);
		}
	}

	// keep the hidden on-foot character glued to the driven vehicle
	if (Sub->PlayerVehicle && Sub->PlayerCharacter && GetPawn() == (APawn*)Sub->PlayerVehicle)
	{
		Sub->PlayerCharacter->SetActorLocation(Sub->PlayerVehicle->GetActorLocation());
		Sub->PlayerCharacter->SetActorRotation(FRotator(0.f, Sub->PlayerVehicle->GetActorRotation().Yaw, 0.f));
	}

	// crash camera shake via camera component relative rotation jitter
	if (CrashShakeTime > 0.f && GetPawn())
	{
		CrashShakeTime -= DeltaTime;
		if (UCameraComponent* Cam = GetPawn()->FindComponentByClass<UCameraComponent>())
		{
			if (CrashShakeTime > 0.f)
			{
				const float Amp = CrashShakeIntensity * 2.4f * (CrashShakeTime / 0.45f);
				Cam->SetRelativeRotation(FRotator(
					FMath::FRandRange(-Amp, Amp), 0.f, FMath::FRandRange(-Amp, Amp)));
			}
			else
			{
				Cam->SetRelativeRotation(FRotator::ZeroRotator);
				CrashShakeIntensity = 0.f;
			}
		}
	}
}
