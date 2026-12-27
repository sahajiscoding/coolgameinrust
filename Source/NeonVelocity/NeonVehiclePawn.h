#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "NeonTypes.h"
#include "NeonVehiclePawn.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UPointLightComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;

/**
 * Arcade 3D vehicle pawn built from primitive components.
 * One class serves parked cars, self-driving traffic and police cruisers;
 * when possessed by the player it switches to manual driving physics
 * (velocity decomposition with lateral grip + handbrake drift).
 */
UCLASS()
class NEONVELOCITY_API ANeonVehiclePawn : public APawn
{
	GENERATED_BODY()

public:
	ANeonVehiclePawn();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** kind/paint/scale — call between SpawnActorDeferred and FinishSpawningActor. */
	void ConfigureVehicle(ENeonVehicleKind Kind, const FLinearColor& Paint, float ScaleFactor = 1.f, bool bTaxiStyle = false);

	void SetPlayerDriven(bool bDriven);
	bool IsPlayerDriven() const { return bPlayerDriven; }
	ENeonVehicleKind GetVehicleKind() const { return VehicleKind; }
	void SetVehicleKind(ENeonVehicleKind Kind) { VehicleKind = Kind; }

	float GetForwardSpeed() const { return ForwardSpeed; }
	float GetSpeedKmh() const { return FMath::Abs(ForwardSpeed) * 0.036f; }
	FVector GetVehicleVelocity() const { return Velocity; }
	float GetHealth() const { return Health; }
	bool IsWrecked() const { return Health <= 0.f; }
	void RepairVehicle();

	/** Damage from impacts/shots. Handles smoke tint, sparks and crash feedback. */
	void ApplyImpactDamage(float Amount, const FVector& HitLocation);

	/** External shove (vehicle-vs-vehicle collisions handled by the director). */
	void ApplyImpulse(const FVector& ImpulseCmS);

	float GetLength() const { return BaseLength * VehicleScale; }
	float GetHalfWidth() const { return BaseWidth * 0.5f * VehicleScale; }

	UPROPERTY(EditAnywhere, Category = "Vehicle")
	float MaxSpeed = 4200.f;

	UPROPERTY(EditAnywhere, Category = "Vehicle")
	float Acceleration = 2100.f;

	UPROPERTY(EditAnywhere, Category = "Vehicle")
	FLinearColor PaintColor = FLinearColor(0.7f, 0.1f, 0.12f);

protected:
	void UpdatePlayerDriving(float DeltaTime);
	void UpdateAI(float DeltaTime);
	void UpdateParked(float DeltaTime);
	void MoveAndCollide(float DeltaTime);
	void UpdateWheelsAndLights(float DeltaTime);
	void SetDamageTint();
	void InitTrafficNodes();
	void ChooseNextNode();
	FVector CurrentWaypoint() const;
	void OnEnterExitPressed();
	void OnHornPressed();
	void OnHandbrakePressed();
	void OnHandbrakeReleased();
	void SetHandbrake(bool bHeld) { bHandbrakeHeld = bHeld; }
	int32 GetWantedLevelSafe(UNeonWorldSubsystem* Sub) const;

	static constexpr float BaseLength = 440.f;
	static constexpr float BaseWidth = 195.f;
	static constexpr float WheelRadius = 38.f;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	USceneComponent* VehicleRoot = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* BodyMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* ChassisMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* HoodMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* CabinMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* RoofMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* WheelFL = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* WheelFR = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* WheelRL = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* WheelRR = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* HeadlightLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* HeadlightRMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* TaillightLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* TaillightRMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* PoliceStripeLMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* PoliceStripeRMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* LightBarMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* LightBarRedMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* LightBarBlueMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UStaticMeshComponent* TaxiSignMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	USpringArmComponent* CameraArm = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	UCameraComponent* VehicleCamera = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	UPointLightComponent* HeadlightBeam = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	UAudioComponent* EngineAudio = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	UAudioComponent* SirenAudio = nullptr;

	ENeonVehicleKind VehicleKind = ENeonVehicleKind::Parked;
	FLinearColor EffectivePaint = FLinearColor(0.7f, 0.1f, 0.12f);
	float VehicleScale = 1.f;
	bool bIsTaxi = false;
	bool bConfigured = false;
	bool bPlayerDriven = false;
	bool bNodesInitialized = false;

	float Health = 100.f;
	FVector Velocity = FVector::ZeroVector;
	float ForwardSpeed = 0.f;

	float InputThrottle = 0.f;
	float InputSteer = 0.f;
	bool bHandbrakeHeld = false;

	// traffic / police AI state
	int32 CurrentNodeX = 0;
	int32 CurrentNodeY = 0;
	int32 PrevNodeX = 0;
	int32 PrevNodeY = 0;
	float CruiseSpeed = 1400.f;
	float StuckTimer = 0.f;
	float ReverseTimer = 0.f;
	float BlockedTimer = 0.f;
	float HonkCooldown = 0.f;
	float StuckSteerDir = 1.f;
	FVector LastTickLocation = FVector::ZeroVector;
	float SirenPhaseOffset = 0.f;

	float SmokeTimer = 0.f;
	float LastNightIntensity = -1.f;

	UMaterialInstanceDynamic* BodyMID = nullptr;
	UMaterialInstanceDynamic* HeadlightMID = nullptr;
	UMaterialInstanceDynamic* TaillightMID = nullptr;
	UMaterialInstanceDynamic* LightBarRedMID = nullptr;
	UMaterialInstanceDynamic* LightBarBlueMID = nullptr;
};
