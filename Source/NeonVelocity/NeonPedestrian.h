#pragma once

#include "CoreMinimal.h"
#include "NeonCharacterBase.h"
#include "NeonPedestrian.generated.h"

UENUM(BlueprintType)
enum class EPedState : uint8
{
	Walking,
	Fleeing,
	Down
};

/** Ambient city pedestrian: wanders sidewalks, flees danger, can be knocked down. */
UCLASS()
class NEONVELOCITY_API ANeonPedestrian : public ANeonCharacterBase
{
	GENERATED_BODY()

public:
	ANeonPedestrian();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	/** Returns true if this hit knocked the ped down. */
	bool ApplyPedDamage(float Amount, const FVector& HitLocation, bool bCausedByPlayer);
	void HitByVehicle(float Speed, const FVector& Direction, bool bCausedByPlayer = false);
	void NotifyThreat(const FVector& ThreatLocation);

	EPedState GetState() const { return State; }
	bool IsDown() const { return State == EPedState::Down; }

	UPROPERTY(EditAnywhere, Category = "Pedestrian")
	float WalkSpeed = 150.f;

	UPROPERTY(EditAnywhere, Category = "Pedestrian")
	float RunSpeed = 400.f;

	UPROPERTY(EditAnywhere, Category = "Pedestrian")
	FLinearColor JacketColor = FLinearColor(0.4f, 0.3f, 0.6f);

	UPROPERTY(EditAnywhere, Category = "Pedestrian")
	FLinearColor PantsColor = FLinearColor(0.15f, 0.15f, 0.2f);

	UPROPERTY(EditAnywhere, Category = "Pedestrian")
	bool bRandomizeOutfit = true;

protected:
	void ChooseWanderTarget();
	void GoDown(bool bCausedByPlayer);

	EPedState State = EPedState::Walking;
	FVector WanderTarget = FVector::ZeroVector;
	FVector ThreatLocation = FVector::ZeroVector;
	float WanderTimer = 0.f;
	float FleeTimer = 0.f;
	float DownTimer = 0.f;
	bool bDroppedCash = false;
	bool bDownCausedByPlayer = false;
	FRandomStream RandomStream;
};
