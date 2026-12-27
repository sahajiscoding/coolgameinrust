#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NeonTypes.h"
#include "NeonCityDirector.generated.h"

class ANeonCityGenerator;
class ANeonVehiclePawn;
class ANeonPedestrian;
class ANeonPickup;
class AStaticMeshActor;
class ADirectionalLight;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class ASkyAtmosphere;
class UMaterialInstanceDynamic;
class UNeonWorldSubsystem;

struct FNeonTracerItem
{
	AStaticMeshActor* Actor = nullptr;
	float Life = 0.f;
};

struct FNeonSparkItem
{
	AStaticMeshActor* Actor = nullptr;
	FVector Velocity = FVector::ZeroVector;
	float Life = 0.f;
	float MaxLife = 0.f;
};

struct FNeonPuffItem
{
	AStaticMeshActor* Actor = nullptr;
	FVector Velocity = FVector::ZeroVector;
	float Life = 0.f;
	float MaxLife = 0.f;
	float StartScale = 0.5f;
};

/**
 * Spawns the city and runs the living-world simulation: day/night cycle,
 * traffic lights, population upkeep, police/wanted, missions, pickups,
 * agent-vs-agent collisions and pooled impact/smoke/tracer effects.
 */
UCLASS()
class NEONVELOCITY_API ANeonCityDirector : public AActor
{
	GENERATED_BODY()

public:
	ANeonCityDirector();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// called by peds / player / vehicles
	void OnPedDown(ANeonPedestrian* Ped, bool bCausedByPlayer);
	void OnVehicleStolen(ANeonVehiclePawn* Vehicle);
	ANeonVehiclePawn* FindNearestDrivableVehicle(const FVector& FromLocation, float MaxDist) const;

	// pooled effects
	void SpawnTracer(const FVector& Start, const FVector& End);
	void SpawnImpactSparks(const FVector& Location, float Intensity);
	void SpawnDamagePuff(const FVector& Location, bool bFire);

	// run management (called by the player controller)
	void ResetRun();
	void RespawnPlayer(bool bBusted);

protected:
	void EnsureEnvironment();
	void CreateEffectPools();
	void SpawnInitialPopulation();
	ANeonVehiclePawn* SpawnVehicle(const FVector& Location, float YawDeg, ENeonVehicleKind Kind,
		const FLinearColor& Paint, float ScaleFactor, bool bTaxiStyle = false);
	ANeonPedestrian* SpawnPed(const FVector& Location);
	void SpawnPickupAt(const FVector& Location, EPickupKind Kind, int32 Amount, float RespawnTime = 45.f);
	void SpawnTrafficCarFarFromPlayer();
	void RemoveAllPolice();

	void UpdateDayCycle(float DeltaTime);
	void UpdateTrafficLights();
	void UpdateMissions(float DeltaTime);
	void GenerateNextMission();
	void FailMission();
	void UpdateWanted(float DeltaTime);
	void UpdatePickups();
	void MaintainPopulation(float DeltaTime);
	void UpdateAgentCollisions();
	void UpdateEffects(float DeltaTime);
	void UpdateMissionBeacon();

	ANeonCityGenerator* Generator = nullptr;
	UNeonWorldSubsystem* Subsystem = nullptr;

	ADirectionalLight* SunActor = nullptr;
	UDirectionalLightComponent* SunComponent = nullptr;
	USkyLightComponent* SkyLightComponent = nullptr;
	UExponentialHeightFogComponent* FogComponent = nullptr;

	AStaticMeshActor* BeaconBeam = nullptr;
	AStaticMeshActor* BeaconRing = nullptr;
	UMaterialInstanceDynamic* BeaconMID = nullptr;

	TArray<FNeonTracerItem> Tracers;
	TArray<FNeonSparkItem> Sparks;
	TArray<FNeonPuffItem> Puffs;
	int32 TracerCursor = 0;
	int32 SparkCursor = 0;
	int32 PuffCursor = 0;
	UMaterialInstanceDynamic* TracerMID = nullptr;
	UMaterialInstanceDynamic* SparkMID = nullptr;
	UMaterialInstanceDynamic* SmokeMID = nullptr;
	UMaterialInstanceDynamic* FireMID = nullptr;

	FRandomStream DirectorRandom;
	float PopulationTimer = 0.f;
	float PoliceSpawnTimer = 0.f;
	float PoliceDespawnTimer = 0.f;
	int32 LastWantedLevel = 0;
	int32 LastTrafficLightPhase = -1;
};
