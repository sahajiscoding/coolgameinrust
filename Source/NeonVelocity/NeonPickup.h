#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NeonTypes.h"
#include "NeonPickup.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/** Spinning cash stack (green) or health pack (white/red cross). */
UCLASS()
class NEONVELOCITY_API ANeonPickup : public AActor
{
	GENERATED_BODY()

public:
	ANeonPickup();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	void ConfigurePickup(EPickupKind InKind, int32 InAmount, float InRespawnTime);
	void Collect();
	bool IsActive() const { return bActive; }
	EPickupKind GetPickupKind() const { return Kind; }
	int32 GetAmount() const { return Amount; }
	float GetRespawnTime() const { return RespawnTime; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	USceneComponent* Root = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	UStaticMeshComponent* BoxMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	UStaticMeshComponent* CrossAMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	UStaticMeshComponent* CrossBMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	UPointLightComponent* GlowLight = nullptr;

	EPickupKind Kind = EPickupKind::Cash;
	int32 Amount = 50;
	float RespawnTime = 45.f;
	float RespawnTimer = 0.f;
	bool bActive = true;
	float BaseZ = 0.f;
	float PhaseOffset = 0.f;
};
