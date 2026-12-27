#include "NeonGameMode.h"
#include "NeonPlayerCharacter.h"
#include "NeonPlayerController.h"
#include "NeonCityDirector.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"

ANeonGameMode::ANeonGameMode()
{
	DefaultPawnClass = ANeonPlayerCharacter::StaticClass();
	PlayerControllerClass = ANeonPlayerController::StaticClass();
}

void ANeonGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld())
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &ANeonGameMode::SpawnDirectorIfMissing);
	}
}

void ANeonGameMode::SpawnDirectorIfMissing()
{
	if (!GetWorld())
	{
		return;
	}
	for (TActorIterator<ANeonCityDirector> It(GetWorld()); It; ++It)
	{
		return; // level already has one (generated map)
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANeonCityDirector* Director = GetWorld()->SpawnActor<ANeonCityDirector>(
		ANeonCityDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Director)
	{
		Director->SetActorLabel(TEXT("NeonCityDirector_Auto"));
	}
}
