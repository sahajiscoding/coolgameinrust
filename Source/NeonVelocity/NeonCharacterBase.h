#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NeonTypes.h"
#include "NeonCharacterBase.generated.h"

class USceneComponent;
class UStaticMeshComponent;

/**
 * Stylized low-poly human built entirely from primitive components
 * (torso/legs/arms/head with a swinging walk cycle). No skeletal mesh or
 * animation assets needed, and the outfit can be recolored per instance.
 */
UCLASS(Abstract)
class NEONVELOCITY_API ANeonCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	ANeonCharacterBase();

	virtual void Tick(float DeltaTime) override;

	void SetOutfitColors(const FLinearColor& Jacket, const FLinearColor& Pants,
		const FLinearColor& Skin, const FLinearColor& Accent);

	/** Returns true if this damage downed the character. */
	bool ApplyHealthDamage(float Amount);
	void Revive();
	void SetBodyFall(bool bDown);
	bool IsDowned() const { return bDowned; }
	float GetHealth() const { return Health; }
	void SetHealth(float NewHealth) { Health = FMath::Clamp(NewHealth, 0.f, 100.f); }

protected:
	void UpdateWalkAnimation(float DeltaTime);

	UPROPERTY(VisibleAnywhere, Category = "Body")
	USceneComponent* BodyRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* TorsoMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* ShirtMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* HeadMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* HairMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* CapBrimMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* ArmLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* ArmRMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* LegLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* LegRMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* HandLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* HandRMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* ShoeLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	UStaticMeshComponent* ShoeRMesh = nullptr;

	float Health = 100.f;
	bool bDowned = false;
	float WalkPhase = 0.f;
	float AnimAmplitude = 0.f;
	float LastDamageTime = -100.f;
};
