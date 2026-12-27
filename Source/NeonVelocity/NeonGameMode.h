#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NeonGameMode.generated.h"

/** Default pawn = NeonPlayerCharacter, controller = NeonPlayerController.
 *  Spawns the city director on the next tick if the level doesn't already
 *  contain one (the generated map places one; empty test levels get one too). */
UCLASS()
class NEONVELOCITY_API ANeonGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANeonGameMode();

	virtual void BeginPlay() override;

protected:
	void SpawnDirectorIfMissing();
};
