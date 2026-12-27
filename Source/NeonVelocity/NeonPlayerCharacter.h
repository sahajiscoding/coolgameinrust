#pragma once

#include "CoreMinimal.h"
#include "NeonCharacterBase.h"
#include "NeonPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UPointLightComponent;
class ANeonVehiclePawn;

/** The player on foot: third-person camera, sprint/jump, hitscan pistol. */
UCLASS()
class NEONVELOCITY_API ANeonPlayerCharacter : public ANeonCharacterBase
{
	GENERATED_BODY()

public:
	ANeonPlayerCharacter();

	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void HitByVehicle(float Speed, const FVector& Direction, ANeonVehiclePawn* SourceVehicle);

	int32 GetAmmo() const { return Ammo; }
	bool IsReloading() const { return ReloadTimer > 0.f; }
	void ResetWeapon()
	{
		Ammo = MaxAmmo;
		ReloadTimer = 0.f;
		FireCooldown = 0.f;
		bFireHeld = false;
	}

protected:
	void OnMoveForward(float Value) { InputForward = Value; }
	void OnMoveRight(float Value) { InputRight = Value; }
	void OnSprintPressed() { bSprintHeld = true; }
	void OnSprintReleased() { bSprintHeld = false; }
	void OnFirePressed() { bFireHeld = true; }
	void OnFireReleased() { bFireHeld = false; }
	void OnReloadPressed();
	void OnEnterExitPressed();
	void StartReload();
	void FireWeapon();

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	USpringArmComponent* CameraArm = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	UCameraComponent* PlayerCamera = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Weapon")
	UPointLightComponent* MuzzleLight = nullptr;

	float InputForward = 0.f;
	float InputRight = 0.f;
	bool bSprintHeld = false;
	bool bFireHeld = false;

	int32 Ammo = 60;
	int32 MaxAmmo = 60;
	float FireCooldown = 0.f;
	float ReloadTimer = 0.f;
	float MuzzleLightTime = 0.f;
	float CrashDamageCooldown = 0.f;
};
