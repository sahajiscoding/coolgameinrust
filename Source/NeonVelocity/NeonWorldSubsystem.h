#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NeonTypes.h"
#include "NeonWorldSubsystem.generated.h"

class ANeonVehiclePawn;
class ANeonPedestrian;
class ANeonPickup;
class ANeonPlayerCharacter;
class ANeonCityDirector;
class APointLight;
class UMaterialInstanceDynamic;

/**
 * Shared per-world game state: money, wanted level, mission, day/night,
 * registries of vehicles/peds/pickups, and the static collision data for
 * buildings/trees produced by the city generator. Everything gameplay-y
 * (director, HUD, vehicles, characters) talks through this one subsystem
 * instead of fragile actor-to-actor casts.
 */
UCLASS()
class NEONVELOCITY_API UNeonWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// ---- registration -----------------------------------------------------
	void RegisterVehicle(ANeonVehiclePawn* Vehicle);
	void UnregisterVehicle(ANeonVehiclePawn* Vehicle);
	void RegisterPed(ANeonPedestrian* Ped);
	void UnregisterPed(ANeonPedestrian* Ped);
	void RegisterPickup(ANeonPickup* Pickup);
	void UnregisterPickup(ANeonPickup* Pickup);
	void RegisterBuildingBox(const FBox& Box);
	void RegisterCircleCollider(const FVector& Center, float Radius);
	void RegisterFacadeMID(UMaterialInstanceDynamic* MID);
	void RegisterStreetLight(APointLight* Light, UMaterialInstanceDynamic* LampMID);
	void RegisterBeaconMID(UMaterialInstanceDynamic* MID);
	void RegisterTrafficLight(UMaterialInstanceDynamic* RedMID, UMaterialInstanceDynamic* YellowMID,
		UMaterialInstanceDynamic* GreenMID, bool bNSGreen = true);

	// ---- collision helpers ------------------------------------------------
	/** Push a ground-plane circle out of every building box / tree circle. */
	FVector ResolveCollisions(const FVector& Pos, float Radius, FVector* OutNormal = nullptr) const;
	/** Slab ray test against building boxes (for hitscan shooting). */
	bool TraceBuildings(const FVector& Origin, const FVector& Direction, float MaxDist, FVector& HitPoint) const;
	bool IsPointBlocked(const FVector& Point, float Pad) const;

	// ---- wanted / crime ---------------------------------------------------
	int32 GetWantedLevel() const;
	float GetWantedProgress() const;
	void AddCrime(float HeatAmount, const FVector& Location);
	void NotifyGunshot(const FVector& Location);

	// ---- shared state -----------------------------------------------------
	EGamePhase Phase = EGamePhase::MainMenu;
	int32 Money = 350;
	float WantedHeat = 0.f;
	float CrimeTimer = 0.f;
	float GunshotTimer = 0.f;
	FVector LastGunshotLocation = FVector::ZeroVector;
	float BustMeter = 0.f;

	float DayTimeHours = 9.8f;
	float NightFactor = 0.f;   // 0 = noon, 1 = midnight
	float SunAmount = 1.f;

	FNeonMissionInfo Mission;
	int32 CompletedDeliveries = 0;
	int32 MissionCounter = 0;
	float MissionRestartTimer = 0.f;

	APawn* PlayerPawn = nullptr;
	APlayerController* PlayerController = nullptr;
	ANeonPlayerCharacter* PlayerCharacter = nullptr;
	ANeonVehiclePawn* PlayerVehicle = nullptr;
	ANeonCityDirector* Director = nullptr;

	TArray<ANeonVehiclePawn*> Vehicles;
	TArray<ANeonPedestrian*> Peds;
	TArray<ANeonPickup*> Pickups;
	TArray<FBox> BuildingBoxes;
	TArray<FNeonCircleCollider> CircleColliders;
	TArray<UMaterialInstanceDynamic*> FacadeMIDs;
	TArray<APointLight*> StreetLights;
	TArray<UMaterialInstanceDynamic*> LampMIDs;
	TArray<UMaterialInstanceDynamic*> BeaconMIDs;
	TArray<FNeonTrafficLightRefs> TrafficLights;

	FVector HospitalLocation = FVector::ZeroVector;
	FVector PoliceStationLocation = FVector::ZeroVector;
	FVector PlayerStartLocation = FVector::ZeroVector;
};
