#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NeonTypes.h"
#include "NeonCityGenerator.generated.h"

class AStaticMeshActor;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNeonWorldSubsystem;

struct FNeonParkedSpot
{
	FVector Position = FVector::ZeroVector;
	float YawDeg = 0.f;
};

struct FNeonPickupSpot
{
	FVector Position = FVector::ZeroVector;
	EPickupKind Kind = EPickupKind::Cash;
	int32 Amount = 50;
};

/**
 * Builds the whole open city at runtime from the fixed road grid:
 * marked road segments, intersections with crosswalks, 25 themed blocks
 * (towers / parking / plazas / parks), trees, street lamps, traffic
 * lights, neon signs and landmarks. Deterministic seed every run.
 */
UCLASS()
class NEONVELOCITY_API ANeonCityGenerator : public AActor
{
	GENERATED_BODY()

public:
	ANeonCityGenerator();

	void GenerateCity(UNeonWorldSubsystem* Sub);

	TArray<FNeonParkedSpot> ParkedSpots;
	TArray<FNeonPickupSpot> PickupSpots;
	FVector StarterCarLocation = FVector::ZeroVector;
	float StarterCarYaw = 0.f;

protected:
	AStaticMeshActor* SpawnMesh(UStaticMesh* Mesh, UMaterialInterface* Mat, const FVector& Location,
		const FRotator& Rotation, const FVector& Scale, const FString& Label,
		bool bCollision = false, bool bCastShadow = true);
	AStaticMeshActor* SpawnBox(const FVector& Center, const FVector& SizeCm, UMaterialInterface* Mat,
		const FString& Label, bool bCollision = false, float YawDeg = 0.f, bool bCastShadow = true);
	AStaticMeshActor* SpawnPlane(const FVector& Center, float SizeX, float SizeY, UMaterialInterface* Mat,
		const FString& Label, float YawDeg = 0.f);
	void AddBuilding(const FVector& Center, float SizeX, float SizeY, float Height, int32 Variant);
	void AddTree(const FVector& Position);
	void AddLamp(const FVector& Position, const FVector& ArmDirection, bool bRealLight);
	void AddStreetFurniture(const FVector& Position, float YawDeg);
	void AddTrafficLight(const FVector& IntersectionPos, bool bNSAxis);
	void AddPark(const FVector& BlockMin, bool bWithPond);
	void AddParkingLot(const FVector& BlockMin);
	void AddPlaza(const FVector& BlockMin, bool bCentral);
	void AddNeonSign(const FVector& BuildingCenter, float SizeX, float SizeY, float Height);

	bool bGenerated = false;
	FRandomStream CityRandom;
	UNeonWorldSubsystem* Subsystem = nullptr;

	UStaticMesh* CubeMesh = nullptr;
	UStaticMesh* CylinderMesh = nullptr;
	UStaticMesh* SphereMesh = nullptr;
	UStaticMesh* PlaneMesh = nullptr;

	UMaterialInterface* RoadMat = nullptr;
	UMaterialInterface* AsphaltMat = nullptr;
	UMaterialInterface* ConcreteMat = nullptr;
	UMaterialInterface* GrassMat = nullptr;
	UMaterialInterface* RoofMat = nullptr;
	UMaterialInterface* SolidMat = nullptr;
	UMaterialInterface* FacadeMats[4] = { nullptr, nullptr, nullptr, nullptr };

	UMaterialInstanceDynamic* WhitePaintMID = nullptr;
	UMaterialInstanceDynamic* DarkMetalMID = nullptr;
	UMaterialInstanceDynamic* TrunkMID = nullptr;
	UMaterialInstanceDynamic* StoneMID = nullptr;
	UMaterialInstanceDynamic* WoodMID = nullptr;
	UMaterialInstanceDynamic* WaterMID = nullptr;
	UMaterialInstanceDynamic* BeaconMID = nullptr;
	UMaterialInstanceDynamic* SandMID = nullptr;
	UMaterialInstanceDynamic* LeafMIDs[3] = { nullptr, nullptr, nullptr };
};
