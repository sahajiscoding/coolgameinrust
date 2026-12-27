#include "NeonCityGenerator.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

ANeonCityGenerator::ANeonCityGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	CityRandom.Initialize(20261227);
}

AStaticMeshActor* ANeonCityGenerator::SpawnMesh(UStaticMesh* Mesh, UMaterialInterface* Mat,
	const FVector& Location, const FRotator& Rotation, const FVector& Scale,
	const FString& Label, bool bCollision, bool bCastShadow)
{
	if (!GetWorld() || !Mesh)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(
		AStaticMeshActor::StaticClass(), Location, Rotation, Params);
	if (!Actor)
	{
		return nullptr;
	}
	Actor->SetActorLabel(Label);
	Actor->SetActorScale3D(Scale);
	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetStaticMesh(Mesh);
	if (Mat)
	{
		Comp->SetMaterial(0, Mat);
	}
	if (bCollision)
	{
		Comp->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->CastShadow = bCastShadow;
	return Actor;
}

AStaticMeshActor* ANeonCityGenerator::SpawnBox(const FVector& Center, const FVector& SizeCm,
	UMaterialInterface* Mat, const FString& Label, bool bCollision, float YawDeg, bool bCastShadow)
{
	return SpawnMesh(CubeMesh, Mat, Center, FRotator(0.f, YawDeg, 0.f),
		FVector(SizeCm.X / 100.f, SizeCm.Y / 100.f, SizeCm.Z / 100.f), Label, bCollision, bCastShadow);
}

AStaticMeshActor* ANeonCityGenerator::SpawnPlane(const FVector& Center, float SizeX, float SizeY,
	UMaterialInterface* Mat, const FString& Label, float YawDeg)
{
	return SpawnMesh(PlaneMesh, Mat, Center, FRotator(0.f, YawDeg, 0.f),
		FVector(SizeX / 100.f, SizeY / 100.f, 1.f), Label, false, false);
}

void ANeonCityGenerator::GenerateCity(UNeonWorldSubsystem* Sub)
{
	if (bGenerated || !GetWorld())
	{
		return;
	}
	bGenerated = true;
	Subsystem = Sub;

	CubeMesh = UNeonLibrary::GetBasicMesh(NeonAssets::MeshCube);
	CylinderMesh = UNeonLibrary::GetBasicMesh(NeonAssets::MeshCylinder);
	SphereMesh = UNeonLibrary::GetBasicMesh(NeonAssets::MeshSphere);
	PlaneMesh = UNeonLibrary::GetBasicMesh(NeonAssets::MeshPlane);
	if (!CubeMesh || !PlaneMesh)
	{
		UE_LOG(LogTemp, Error, TEXT("NeonCityGenerator: engine basic shapes missing!"));
		return;
	}

	RoadMat = UNeonLibrary::GetMaterial(NeonAssets::MatRoad);
	AsphaltMat = UNeonLibrary::GetMaterial(NeonAssets::MatAsphalt);
	ConcreteMat = UNeonLibrary::GetMaterial(NeonAssets::MatConcrete);
	GrassMat = UNeonLibrary::GetMaterial(NeonAssets::MatGrass);
	RoofMat = UNeonLibrary::GetMaterial(NeonAssets::MatRoof);
	SolidMat = UNeonLibrary::GetMaterial(NeonAssets::MatSolid);
	for (int32 i = 0; i < 4; ++i)
	{
		FacadeMats[i] = UNeonLibrary::GetMaterial(GetFacadeMaterialPath(i));
	}

	WhitePaintMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.92f, 0.92f, 0.94f), 0.7f, 0.f, 0.f);
	DarkMetalMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.08f, 0.09f, 0.11f), 0.5f, 0.6f, 0.f);
	TrunkMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.32f, 0.20f, 0.12f), 0.95f, 0.f, 0.f);
	StoneMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.62f, 0.63f, 0.65f), 0.85f, 0.f, 0.f);
	WoodMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.45f, 0.28f, 0.16f), 0.85f, 0.f, 0.f);
	WaterMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.10f, 0.35f, 0.65f), 0.12f, 0.1f, 0.15f);
	SandMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.76f, 0.68f, 0.48f), 0.95f, 0.f, 0.f);
	LeafMIDs[0] = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.16f, 0.42f, 0.16f), 0.9f, 0.f, 0.f);
	LeafMIDs[1] = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.22f, 0.52f, 0.20f), 0.9f, 0.f, 0.f);
	LeafMIDs[2] = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.12f, 0.35f, 0.22f), 0.9f, 0.f, 0.f);

	const float RW = NeonCity::RoadWidth;
	const float BS = NeonCity::BlockSize;
	const float Pitch = NeonCity::Pitch;

	// ---- ground base -------------------------------------------------------
	SpawnBox(FVector(0.f, 0.f, -60.f), FVector(76000.f, 76000.f, 120.f), GrassMat, TEXT("CityGround"), true, 0.f, false);

	// ---- road segments (texture runs along the segment) --------------------
	for (int32 ix = 0; ix < NeonCity::RoadsX; ++ix)
	{
		for (int32 seg = 0; seg < NeonCity::BlocksY; ++seg)
		{
			const float MidY = (NeonCity::RoadCenterY(seg) + NeonCity::RoadCenterY(seg + 1)) * 0.5f;
			SpawnPlane(FVector(NeonCity::RoadCenterX(ix), MidY, 2.f), RW, Pitch, RoadMat, TEXT("RoadNS"), 0.f);
		}
	}
	for (int32 iy = 0; iy < NeonCity::RoadsY; ++iy)
	{
		for (int32 seg = 0; seg < NeonCity::BlocksX; ++seg)
		{
			const float MidX = (NeonCity::RoadCenterX(seg) + NeonCity::RoadCenterX(seg + 1)) * 0.5f;
			SpawnPlane(FVector(MidX, NeonCity::RoadCenterY(iy), 2.f), RW, Pitch, RoadMat, TEXT("RoadEW"), 90.f);
		}
	}

	// ---- intersections + crosswalks + lamps --------------------------------
	for (int32 ix = 0; ix < NeonCity::RoadsX; ++ix)
	{
		for (int32 iy = 0; iy < NeonCity::RoadsY; ++iy)
		{
			const FVector C = NeonCity::Intersection(ix, iy);
			SpawnPlane(FVector(C.X, C.Y, 5.f), RW, RW, AsphaltMat, TEXT("Intersection"), 0.f);

			const float BandOff = RW * 0.5f + 48.f;
			const float BandLen = RW * 0.92f;
			SpawnBox(FVector(C.X, C.Y - BandOff, 8.f), FVector(BandLen, 72.f, 4.f), WhitePaintMID, TEXT("Crosswalk"), false, 0.f, false);
			SpawnBox(FVector(C.X, C.Y + BandOff, 8.f), FVector(BandLen, 72.f, 4.f), WhitePaintMID, TEXT("Crosswalk"), false, 0.f, false);
			SpawnBox(FVector(C.X - BandOff, C.Y, 8.f), FVector(72.f, BandLen, 4.f), WhitePaintMID, TEXT("Crosswalk"), false, 0.f, false);
			SpawnBox(FVector(C.X + BandOff, C.Y, 8.f), FVector(72.f, BandLen, 4.f), WhitePaintMID, TEXT("Crosswalk"), false, 0.f, false);

			if ((ix + iy) % 2 == 0)
			{
				const float LampOff = RW * 0.5f + 170.f;
				AddLamp(C + FVector(LampOff, LampOff, 0.f), FVector(-1.f, -1.f, 0.f).GetSafeNormal2D(), true);
				AddLamp(C + FVector(-LampOff, -LampOff, 0.f), FVector(1.f, 1.f, 0.f).GetSafeNormal2D(), true);
				AddStreetFurniture(C + FVector(LampOff, -LampOff, 0.f), -45.f);
				AddStreetFurniture(C + FVector(-LampOff, LampOff, 0.f), 135.f);
			}
		}
	}

	// ---- traffic lights at central intersections ---------------------------
	for (int32 ix = 1; ix <= 4; ++ix)
	{
		for (int32 iy = 1; iy <= 4; ++iy)
		{
			if ((ix + iy) % 2 != 0)
			{
				continue;
			}
			AddTrafficLight(NeonCity::Intersection(ix, iy), true);
			AddTrafficLight(NeonCity::Intersection(ix, iy), false);
		}
	}

	// ---- blocks -------------------------------------------------------------
	for (int32 bx = 0; bx < NeonCity::BlocksX; ++bx)
	{
		for (int32 by = 0; by < NeonCity::BlocksY; ++by)
		{
			const FVector BlockMin(NeonCity::RoadCenterX(bx) + RW * 0.5f, NeonCity::RoadCenterY(by) + RW * 0.5f, 0.f);
			const FVector Center = BlockMin + FVector(BS * 0.5f, BS * 0.5f, 0.f);

			// sidewalk slab for every block
			SpawnBox(FVector(Center.X, Center.Y, 9.f), FVector(BS, BS, 18.f), ConcreteMat, TEXT("Sidewalk"), true, 0.f, false);

			if (bx == 1 && by == 3)
			{
				AddPark(BlockMin, true);
				continue;
			}
			if (bx == 2 && by == 2)
			{
				AddPlaza(BlockMin, true);
				continue;
			}

			const float Roll = CityRandom.FRandRange(0.f, 1.f);
			if (Roll < 0.12f)
			{
				AddPark(BlockMin, CityRandom.FRandRange(0.f, 1.f) < 0.45f);
			}
			else if (Roll < 0.28f)
			{
				AddParkingLot(BlockMin);
			}
			else if (Roll < 0.38f)
			{
				AddPlaza(BlockMin, false);
			}
			else
			{
				const float Pattern = CityRandom.FRandRange(0.f, 1.f);
				if (Pattern < 0.38f)
				{
					const float SX = CityRandom.FRandRange(2600.f, 3600.f);
					const float SY = CityRandom.FRandRange(2600.f, 3600.f);
					AddBuilding(Center, SX, SY, CityRandom.FRandRange(3400.f, 7600.f), CityRandom.RandRange(0, 3));
				}
				else if (Pattern < 0.78f)
				{
					const float Off = 1950.f;
					const float Cell = 2850.f;
					AddBuilding(Center + FVector(-Off, -Off, 0.f), Cell, Cell, CityRandom.FRandRange(1700.f, 4200.f), CityRandom.RandRange(0, 3));
					AddBuilding(Center + FVector(Off, -Off, 0.f), Cell, Cell, CityRandom.FRandRange(1700.f, 4200.f), CityRandom.RandRange(0, 3));
					AddBuilding(Center + FVector(-Off, Off, 0.f), Cell, Cell, CityRandom.FRandRange(1700.f, 4200.f), CityRandom.RandRange(0, 3));
					AddBuilding(Center + FVector(Off, Off, 0.f), Cell, Cell, CityRandom.FRandRange(1700.f, 4200.f), CityRandom.RandRange(0, 3));
				}
				else
				{
					for (int32 i = 0; i < 3; ++i)
					{
						AddBuilding(FVector(BlockMin.X + 1600.f + i * 2900.f, Center.Y, 0.f),
							2400.f, CityRandom.FRandRange(3800.f, 4600.f),
							CityRandom.FRandRange(2000.f, 5000.f), CityRandom.RandRange(0, 3));
					}
				}

				// a few sidewalk trees per built block
				const int32 TreeCount = CityRandom.RandRange(2, 4);
				for (int32 t = 0; t < TreeCount; ++t)
				{
					const float TX = BlockMin.X + CityRandom.FRandRange(200.f, BS - 200.f);
					const float EdgeDist = CityRandom.FRandRange(220.f, 480.f);
					const int32 Side = CityRandom.RandRange(0, 3);
					FVector Pos;
					switch (Side)
					{
					case 0: Pos = FVector(TX, BlockMin.Y + EdgeDist, 0.f); break;
					case 1: Pos = FVector(TX, BlockMin.Y + BS - EdgeDist, 0.f); break;
					case 2: Pos = FVector(BlockMin.X + EdgeDist, BlockMin.Y + CityRandom.FRandRange(200.f, BS - 200.f), 0.f); break;
					default: Pos = FVector(BlockMin.X + BS - EdgeDist, BlockMin.Y + CityRandom.FRandRange(200.f, BS - 200.f), 0.f); break;
					}
					if (Subsystem && !Subsystem->IsPointBlocked(Pos, 260.f))
					{
						AddTree(Pos);
					}
				}
			}
		}
	}

	// ---- street parked-car spots -------------------------------------------
	for (int32 i = 0; i < 26; ++i)
	{
		bool bPlaced = false;
		for (int32 Attempt = 0; Attempt < 12 && !bPlaced; ++Attempt)
		{
			const bool bVertical = CityRandom.FRandRange(0.f, 1.f) < 0.5f;
			const int32 RoadIdx = CityRandom.RandRange(0, (bVertical ? NeonCity::RoadsX : NeonCity::RoadsY) - 1);
			const int32 Seg = CityRandom.RandRange(0, (bVertical ? NeonCity::BlocksY : NeonCity::BlocksX) - 1);
			const float Along = CityRandom.FRandRange(-Pitch * 0.32f, Pitch * 0.32f);
			const float SideOff = (RW * 0.5f - 180.f) * (CityRandom.FRandRange(0.f, 1.f) < 0.5f ? 1.f : -1.f);
			FVector Pos;
			float Yaw = 0.f;
			if (bVertical)
			{
				const float MidY = (NeonCity::RoadCenterY(Seg) + NeonCity::RoadCenterY(Seg + 1)) * 0.5f;
				Pos = FVector(NeonCity::RoadCenterX(RoadIdx) + SideOff, MidY + Along, 0.f);
				Yaw = SideOff > 0.f ? 180.f : 0.f;
				if (CityRandom.FRandRange(0.f, 1.f) < 0.5f) { Yaw = SideOff > 0.f ? 0.f : 180.f; }
			}
			else
			{
				const float MidX = (NeonCity::RoadCenterX(Seg) + NeonCity::RoadCenterX(Seg + 1)) * 0.5f;
				Pos = FVector(MidX + Along, NeonCity::RoadCenterY(RoadIdx) + SideOff, 0.f);
				Yaw = SideOff > 0.f ? 270.f : 90.f;
				if (CityRandom.FRandRange(0.f, 1.f) < 0.5f) { Yaw = SideOff > 0.f ? 90.f : 270.f; }
			}
			if (Subsystem && Subsystem->IsPointBlocked(Pos, 320.f))
			{
				continue;
			}
			bool bTooClose = false;
			for (const FNeonParkedSpot& Spot : ParkedSpots)
			{
				if (FVector::Dist2D(Pos, Spot.Position) < 620.f)
				{
					bTooClose = true;
					break;
				}
			}
			if (bTooClose)
			{
				continue;
			}
			FNeonParkedSpot Spot;
			Spot.Position = Pos;
			Spot.YawDeg = Yaw;
			ParkedSpots.Add(Spot);
			bPlaced = true;
		}
	}

	// ---- landmarks ----------------------------------------------------------
	const FVector HospitalPos = NeonCity::Intersection(0, NeonCity::RoadsY - 1) + FVector(RW * 0.5f + 420.f, -(RW * 0.5f + 420.f), 0.f);
	const FVector PolicePos = NeonCity::Intersection(NeonCity::RoadsX - 1, 0) + FVector(-(RW * 0.5f + 420.f), RW * 0.5f + 420.f, 0.f);
	if (Subsystem)
	{
		Subsystem->HospitalLocation = HospitalPos;
		Subsystem->PoliceStationLocation = PolicePos;
	}

	// hospital sign: white board + red cross
	UMaterialInstanceDynamic* HospRedMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.9f, 0.08f, 0.1f), 0.5f, 0.f, 0.6f);
	SpawnMesh(CylinderMesh, DarkMetalMID, HospitalPos + FVector(0.f, 0.f, 260.f), FRotator::ZeroRotator, FVector(0.14f, 0.14f, 5.2f), TEXT("HospitalPole"), true);
	SpawnBox(HospitalPos + FVector(0.f, 0.f, 560.f), FVector(340.f, 36.f, 240.f), WhitePaintMID, TEXT("HospitalSign"), true);
	SpawnBox(HospitalPos + FVector(-20.f, -24.f, 560.f), FVector(150.f, 12.f, 48.f), HospRedMID, TEXT("HospitalCross"), false, 0.f, false);
	SpawnBox(HospitalPos + FVector(-20.f, -24.f, 560.f), FVector(48.f, 12.f, 150.f), HospRedMID, TEXT("HospitalCross"), false, 0.f, false);

	// police sign: blue board + white stripe
	UMaterialInstanceDynamic* PoliceBlueMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.08f, 0.18f, 0.75f), 0.5f, 0.f, 0.5f);
	SpawnMesh(CylinderMesh, DarkMetalMID, PolicePos + FVector(0.f, 0.f, 260.f), FRotator::ZeroRotator, FVector(0.14f, 0.14f, 5.2f), TEXT("PolicePole"), true);
	SpawnBox(PolicePos + FVector(0.f, 0.f, 560.f), FVector(340.f, 36.f, 240.f), PoliceBlueMID, TEXT("PoliceSign"), true);
	SpawnBox(PolicePos + FVector(20.f, 24.f, 560.f), FVector(180.f, 12.f, 44.f), WhitePaintMID, TEXT("PoliceStripe"), false, 0.f, false);

	// ---- player start + starter car -----------------------------------------
	const FVector StartInter = NeonCity::Intersection(2, 2);
	const FVector StartPos = StartInter + FVector(RW * 0.5f + 320.f, RW * 0.5f + 320.f, 24.f);
	if (Subsystem)
	{
		Subsystem->PlayerStartLocation = StartPos;
	}
	StarterCarLocation = StartInter + FVector(-(RW * 0.5f - 180.f), -1500.f, 0.f);
	StarterCarYaw = 90.f;

	// cash/health spots from plazas got registered in AddPlaza/AddParkingLot
	if (PickupSpots.Num() == 0)
	{
		FNeonPickupSpot Cash;
		Cash.Position = StartPos + FVector(500.f, -300.f, 30.f);
		Cash.Kind = EPickupKind::Cash;
		Cash.Amount = 60;
		PickupSpots.Add(Cash);
	}

	UE_LOG(LogTemp, Display, TEXT("NeonCityGenerator: city built (%d buildings boxes, %d parked spots)"),
		Subsystem ? Subsystem->BuildingBoxes.Num() : 0, ParkedSpots.Num());
}

void ANeonCityGenerator::AddBuilding(const FVector& Center, float SizeX, float SizeY, float Height, int32 Variant)
{
	static const FLinearColor Tints[4] = {
		FLinearColor(0.98f, 0.94f, 0.88f), FLinearColor(1.02f, 0.92f, 0.86f),
		FLinearColor(0.90f, 0.96f, 1.04f), FLinearColor(0.94f, 1.0f, 0.94f)
	};
	UMaterialInstanceDynamic* FacadeMID = UNeonLibrary::MakeTinted(this, FacadeMats[Variant % 4],
		Tints[Variant % 4], 0.85f, 0.f, 0.18f);
	if (Subsystem && FacadeMID)
	{
		Subsystem->RegisterFacadeMID(FacadeMID);
	}

	const float BaseZ = 18.f;
	SpawnBox(FVector(Center.X, Center.Y, BaseZ + Height * 0.5f), FVector(SizeX, SizeY, Height),
		FacadeMID, TEXT("Building"), true);
	SpawnBox(FVector(Center.X, Center.Y, BaseZ + Height + 18.f), FVector(SizeX + 80.f, SizeY + 80.f, 36.f),
		RoofMat, TEXT("BuildingRoof"), true);
	if (Subsystem)
	{
		Subsystem->RegisterBuildingBox(FBox(
			FVector(Center.X - SizeX * 0.5f, Center.Y - SizeY * 0.5f, 0.f),
			FVector(Center.X + SizeX * 0.5f, Center.Y + SizeY * 0.5f, BaseZ + Height + 40.f)));
	}

	// rooftop clutter: AC units and sometimes a water tower
	const float RoofTop = BaseZ + Height + 36.f;
	const int32 ACcount = CityRandom.RandRange(1, 3);
	for (int32 i = 0; i < ACcount; ++i)
	{
		const float AX = Center.X + CityRandom.FRandRange(-SizeX * 0.32f, SizeX * 0.32f);
		const float AY = Center.Y + CityRandom.FRandRange(-SizeY * 0.32f, SizeY * 0.32f);
		SpawnBox(FVector(AX, AY, RoofTop + 55.f), FVector(300.f, 220.f, 110.f), StoneMID, TEXT("RooftopAC"), false, CityRandom.FRandRange(0.f, 180.f), false);
	}
	// antenna + blinking aircraft beacon on tall towers
	if (Height > 5200.f)
	{
		const FVector AntPos(Center.X - SizeX * 0.3f, Center.Y + SizeY * 0.3f, RoofTop);
		SpawnMesh(CylinderMesh, DarkMetalMID, AntPos + FVector(0.f, 0.f, 260.f), FRotator::ZeroRotator,
			FVector(0.12f, 0.12f, 5.2f), TEXT("Antenna"), false);
		if (!BeaconMID)
		{
			BeaconMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(1.f, 0.1f, 0.12f), 0.4f, 0.f, 0.4f);
			if (Subsystem && BeaconMID)
			{
				Subsystem->RegisterBeaconMID(BeaconMID);
			}
		}
		if (BeaconMID)
		{
			SpawnMesh(SphereMesh, BeaconMID, AntPos + FVector(0.f, 0.f, 545.f), FRotator::ZeroRotator,
				FVector(0.34f, 0.34f, 0.34f), TEXT("AntennaBeacon"), false, false);
		}
	}
	if (CityRandom.FRandRange(0.f, 1.f) < 0.30f)
	{
		const FVector TowerPos(Center.X + SizeX * 0.28f, Center.Y - SizeY * 0.28f, RoofTop);
		SpawnMesh(CylinderMesh, WoodMID, TowerPos + FVector(0.f, 0.f, 190.f), FRotator::ZeroRotator,
			FVector(2.6f, 2.6f, 3.8f), TEXT("WaterTower"), false);
		SpawnMesh(SphereMesh, DarkMetalMID, TowerPos + FVector(0.f, 0.f, 400.f), FRotator::ZeroRotator,
			FVector(3.0f, 3.0f, 1.4f), TEXT("WaterTowerCap"), false);
	}

	AddNeonSign(Center, SizeX, SizeY, Height);
}

void ANeonCityGenerator::AddNeonSign(const FVector& BuildingCenter, float SizeX, float SizeY, float Height)
{
	if (CityRandom.FRandRange(0.f, 1.f) > 0.5f)
	{
		return;
	}
	static const FLinearColor SignColors[5] = {
		FLinearColor(1.f, 0.15f, 0.55f), FLinearColor(0.1f, 0.85f, 1.f),
		FLinearColor(1.f, 0.55f, 0.1f), FLinearColor(0.55f, 0.2f, 1.f),
		FLinearColor(0.15f, 1.f, 0.6f)
	};
	UMaterialInstanceDynamic* SignMID = UNeonLibrary::MakeTinted(this, SolidMat,
		SignColors[CityRandom.RandRange(0, 4)], 0.4f, 0.f, 2.6f);

	const float FaceLength = FMath::Max(SizeX, SizeY);
	const float SignLen = FaceLength * CityRandom.FRandRange(0.4f, 0.72f);
	const float SignZ = 380.f + CityRandom.FRandRange(0.f, 500.f);
	const int32 Face = CityRandom.RandRange(0, 3);
	FVector Pos;
	FVector Size;
	switch (Face)
	{
	case 0: Pos = BuildingCenter + FVector(SizeX * 0.5f + 16.f, 0.f, SignZ); Size = FVector(24.f, SignLen, 130.f); break;
	case 1: Pos = BuildingCenter + FVector(-SizeX * 0.5f - 16.f, 0.f, SignZ); Size = FVector(24.f, SignLen, 130.f); break;
	case 2: Pos = BuildingCenter + FVector(0.f, SizeY * 0.5f + 16.f, SignZ); Size = FVector(SignLen, 24.f, 130.f); break;
	default: Pos = BuildingCenter + FVector(0.f, -SizeY * 0.5f - 16.f, SignZ); Size = FVector(SignLen, 24.f, 130.f); break;
	}
	SpawnBox(Pos, Size, SignMID, TEXT("NeonSign"), false, 0.f, false);
	if (CityRandom.FRandRange(0.f, 1.f) < 0.6f)
	{
		FVector SubPos = Pos;
		SubPos.Z -= 130.f;
		FVector SubSize = Size;
		SubSize.Z = 34.f;
		if (Face < 2) { SubSize.Y *= 0.62f; } else { SubSize.X *= 0.62f; }
		SpawnBox(SubPos, SubSize, WhitePaintMID, TEXT("NeonSignSub"), false, 0.f, false);
	}
}

void ANeonCityGenerator::AddTree(const FVector& Position)
{
	const float BaseZ = 18.f;
	SpawnMesh(CylinderMesh, TrunkMID, Position + FVector(0.f, 0.f, BaseZ + 170.f), FRotator::ZeroRotator,
		FVector(0.38f, 0.38f, 3.4f), TEXT("TreeTrunk"), true);
	const float CanopyD = CityRandom.FRandRange(420.f, 580.f);
	UMaterialInstanceDynamic* Leaf = LeafMIDs[CityRandom.RandRange(0, 2)];
	SpawnMesh(SphereMesh, Leaf, Position + FVector(0.f, 0.f, BaseZ + 430.f), FRotator::ZeroRotator,
		FVector(CanopyD / 100.f, CanopyD / 100.f, CanopyD * 0.82f / 100.f), TEXT("TreeCanopy"), false);
	if (CityRandom.FRandRange(0.f, 1.f) < 0.55f)
	{
		SpawnMesh(SphereMesh, Leaf, Position + FVector(CanopyD * 0.28f, -CanopyD * 0.18f, BaseZ + 545.f), FRotator::ZeroRotator,
			FVector(CanopyD * 0.55f / 100.f, CanopyD * 0.55f / 100.f, CanopyD * 0.48f / 100.f), TEXT("TreeCanopy2"), false);
	}
	if (Subsystem)
	{
		Subsystem->RegisterCircleCollider(Position, 30.f);
	}
}

void ANeonCityGenerator::AddLamp(const FVector& Position, const FVector& ArmDirection, bool bRealLight)
{
	const float BaseZ = 18.f;
	SpawnMesh(CylinderMesh, DarkMetalMID, Position + FVector(0.f, 0.f, BaseZ + 310.f), FRotator::ZeroRotator,
		FVector(0.16f, 0.16f, 6.2f), TEXT("LampPole"), false);

	const float ArmYaw = NeonMath::YawTo(FVector::ZeroVector, ArmDirection);
	const FVector ArmCenter = Position + ArmDirection * 85.f + FVector(0.f, 0.f, BaseZ + 615.f);
	SpawnBox(ArmCenter, FVector(190.f, 14.f, 14.f), DarkMetalMID, TEXT("LampArm"), false, ArmYaw, false);

	UMaterialInstanceDynamic* LampMID = UNeonLibrary::MakeTinted(this, SolidMat,
		FLinearColor(1.f, 0.78f, 0.42f), 0.4f, 0.f, 0.0f);
	const FVector HeadPos = Position + ArmDirection * 180.f + FVector(0.f, 0.f, BaseZ + 600.f);
	SpawnMesh(SphereMesh, LampMID, HeadPos, FRotator::ZeroRotator,
		FVector(0.46f, 0.46f, 0.34f), TEXT("LampHead"), false, false);

	APointLight* Light = nullptr;
	if (bRealLight && GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = this;
		Light = GetWorld()->SpawnActor<APointLight>(APointLight::StaticClass(), HeadPos, FRotator::ZeroRotator, Params);
		if (Light)
		{
			Light->SetActorLabel(TEXT("StreetLight"));
			UPointLightComponent* Comp = Light->GetLightComponent();
			Comp->SetIntensity(0.f);
			Comp->SetAttenuationRadius(1950.f);
			Comp->SetLightColor(FLinearColor(1.f, 0.72f, 0.38f));
			Comp->SetCastShadows(false);
			Comp->SetMobility(EComponentMobility::Movable);
		}
	}
	if (Subsystem)
	{
		Subsystem->RegisterStreetLight(Light, LampMID);
	}
}

void ANeonCityGenerator::AddStreetFurniture(const FVector& Position, float YawDeg)
{
	const auto Rot = [YawDeg](const FVector& V) { return FRotator(0.f, YawDeg, 0.f).RotateVector(V); };

	// bench: wooden slats on stone legs
	SpawnBox(Position + Rot(FVector(0.f, 0.f, 62.f)), FVector(230.f, 58.f, 14.f), WoodMID, TEXT("BenchSeat"), false, YawDeg, false);
	SpawnBox(Position + Rot(FVector(0.f, -32.f, 112.f)), FVector(230.f, 12.f, 84.f), WoodMID, TEXT("BenchBack"), false, YawDeg, false);
	SpawnBox(Position + Rot(FVector(-92.f, 0.f, 28.f)), FVector(16.f, 52.f, 56.f), StoneMID, TEXT("BenchLeg"), false, YawDeg, false);
	SpawnBox(Position + Rot(FVector(92.f, 0.f, 28.f)), FVector(16.f, 52.f, 56.f), StoneMID, TEXT("BenchLeg"), false, YawDeg, false);

	// litter bin
	SpawnMesh(CylinderMesh, DarkMetalMID, Position + Rot(FVector(185.f, 95.f, 58.f)), FRotator::ZeroRotator,
		FVector(0.85f, 0.85f, 1.15f), TEXT("LitterBin"), false);
	SpawnMesh(CylinderMesh, StoneMID, Position + Rot(FVector(185.f, 95.f, 122.f)), FRotator::ZeroRotator,
		FVector(0.95f, 0.95f, 0.12f), TEXT("BinLid"), false);

	// planter with a shrub
	SpawnBox(Position + Rot(FVector(-190.f, 110.f, 34.f)), FVector(150.f, 90.f, 68.f), StoneMID, TEXT("Planter"), false, YawDeg, false);
	if (LeafMIDs[0])
	{
		SpawnMesh(SphereMesh, LeafMIDs[0], Position + Rot(FVector(-190.f, 110.f, 105.f)), FRotator::ZeroRotator,
			FVector(1.5f, 1.1f, 0.9f), TEXT("PlanterShrub"), false);
	}
}

void ANeonCityGenerator::AddTrafficLight(const FVector& IntersectionPos, bool bNSAxis)
{
	const float RW = NeonCity::RoadWidth;
	FVector BasePos;
	FVector LampOffsetDir;
	float HeadYaw = 0.f;
	if (bNSAxis)
	{
		// signal for north-south traffic, facing south (-Y), on the north-east corner
		BasePos = IntersectionPos + FVector(RW * 0.5f + 150.f, RW * 0.5f + 150.f, 0.f);
		LampOffsetDir = FVector(0.f, -1.f, 0.f);
		HeadYaw = 0.f;
	}
	else
	{
		// signal for east-west traffic, facing west (-X), on the south-east corner
		BasePos = IntersectionPos + FVector(RW * 0.5f + 150.f, -(RW * 0.5f + 150.f), 0.f);
		LampOffsetDir = FVector(-1.f, 0.f, 0.f);
		HeadYaw = 90.f;
	}

	SpawnMesh(CylinderMesh, DarkMetalMID, BasePos + FVector(0.f, 0.f, 300.f), FRotator::ZeroRotator,
		FVector(0.18f, 0.18f, 6.0f), TEXT("TrafficPole"), true);
	SpawnBox(BasePos + FVector(0.f, 0.f, 545.f), FVector(38.f, 78.f, 230.f), DarkMetalMID, TEXT("TrafficHead"), false, HeadYaw, false);

	UMaterialInstanceDynamic* RedMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(1.f, 0.06f, 0.08f), 0.35f, 0.f, 0.1f);
	UMaterialInstanceDynamic* YellowMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(1.f, 0.72f, 0.08f), 0.35f, 0.f, 0.1f);
	UMaterialInstanceDynamic* GreenMID = UNeonLibrary::MakeTinted(this, SolidMat, FLinearColor(0.1f, 0.95f, 0.3f), 0.35f, 0.f, 0.1f);
	const float LampZs[3] = { 620.f, 545.f, 470.f };
	UMaterialInstanceDynamic* MIDs[3] = { RedMID, YellowMID, GreenMID };
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector LampPos = BasePos + LampOffsetDir * 34.f + FVector(0.f, 0.f, LampZs[i]);
		SpawnMesh(SphereMesh, MIDs[i], LampPos, FRotator::ZeroRotator,
			FVector(0.34f, 0.34f, 0.34f), TEXT("TrafficLamp"), false, false);
	}
	if (Subsystem)
	{
		Subsystem->RegisterTrafficLight(RedMID, YellowMID, GreenMID, bNSAxis);
	}
}

void ANeonCityGenerator::AddPark(const FVector& BlockMin, bool bWithPond)
{
	const float BS = NeonCity::BlockSize;
	const FVector Center = BlockMin + FVector(BS * 0.5f, BS * 0.5f, 0.f);

	SpawnBox(FVector(Center.X, Center.Y, 16.f), FVector(BS - 240.f, BS - 240.f, 14.f), GrassMat, TEXT("ParkGrass"), true, 0.f, false);
	// crossing paths
	SpawnBox(FVector(Center.X, Center.Y, 26.f), FVector(BS - 500.f, 520.f, 8.f), ConcreteMat, TEXT("ParkPath"), false, 0.f, false);
	SpawnBox(FVector(Center.X, Center.Y, 26.f), FVector(520.f, BS - 500.f, 8.f), ConcreteMat, TEXT("ParkPath"), false, 0.f, false);

	FVector PondCenter = Center + FVector(BS * 0.22f, BS * 0.22f, 0.f);
	if (bWithPond)
	{
		SpawnMesh(CylinderMesh, SandMID, PondCenter + FVector(0.f, 0.f, 24.f), FRotator::ZeroRotator,
			FVector(25.f, 25.f, 0.14f), TEXT("PondSand"), false, false);
		SpawnMesh(CylinderMesh, WaterMID, PondCenter + FVector(0.f, 0.f, 34.f), FRotator::ZeroRotator,
			FVector(22.f, 22.f, 0.16f), TEXT("PondWater"), false, false);
		if (Subsystem)
		{
			Subsystem->RegisterCircleCollider(PondCenter, 1120.f);
		}
	}

	const int32 TreeCount = CityRandom.RandRange(9, 15);
	for (int32 i = 0; i < TreeCount; ++i)
	{
		FVector Pos;
		bool bOk = false;
		for (int32 Attempt = 0; Attempt < 10 && !bOk; ++Attempt)
		{
			Pos = BlockMin + FVector(CityRandom.FRandRange(400.f, BS - 400.f), CityRandom.FRandRange(400.f, BS - 400.f), 0.f);
			const float PathDist = FMath::Min(FMath::Abs(Pos.X - Center.X), FMath::Abs(Pos.Y - Center.Y));
			bOk = PathDist > 420.f;
			if (bWithPond && FVector::Dist2D(Pos, PondCenter) < 1650.f)
			{
				bOk = false;
			}
		}
		if (bOk)
		{
			AddTree(Pos);
		}
	}

	// benches along the paths + lamps
	for (int32 i = 0; i < 4; ++i)
	{
		const float Ang = float(i) * 90.f + 45.f;
		const FVector BenchPos = Center + NeonMath::HeadingFromYaw(Ang) * 1500.f + FVector(0.f, 0.f, 55.f);
		SpawnBox(BenchPos, FVector(280.f, 64.f, 46.f), WoodMID, TEXT("Bench"), false, Ang, false);
	}
	AddLamp(Center + FVector(900.f, 900.f, 0.f), FVector(-1.f, -1.f, 0.f).GetSafeNormal2D(), true);
	AddLamp(Center + FVector(-900.f, -900.f, 0.f), FVector(1.f, 1.f, 0.f).GetSafeNormal2D(), true);

	FNeonPickupSpot Cash;
	Cash.Position = Center + FVector(-1400.f, 900.f, 40.f);
	Cash.Kind = EPickupKind::Cash;
	Cash.Amount = 45;
	PickupSpots.Add(Cash);
}

void ANeonCityGenerator::AddParkingLot(const FVector& BlockMin)
{
	const float BS = NeonCity::BlockSize;
	const FVector Center = BlockMin + FVector(BS * 0.5f, BS * 0.5f, 0.f);

	SpawnBox(FVector(Center.X, Center.Y, 15.f), FVector(BS - 300.f, BS - 300.f, 16.f), AsphaltMat, TEXT("ParkingLot"), true, 0.f, false);
	// painted edge lines + bay ticks
	SpawnBox(FVector(Center.X, Center.Y - BS * 0.38f, 26.f), FVector(BS - 900.f, 26.f, 5.f), WhitePaintMID, TEXT("LotLine"), false, 0.f, false);
	SpawnBox(FVector(Center.X, Center.Y + BS * 0.38f, 26.f), FVector(BS - 900.f, 26.f, 5.f), WhitePaintMID, TEXT("LotLine"), false, 0.f, false);
	for (int32 i = 0; i < 7; ++i)
	{
		const float X = Center.X - BS * 0.36f + float(i) * (BS * 0.72f / 6.f);
		SpawnBox(FVector(X, Center.Y - BS * 0.38f, 26.f), FVector(22.f, 300.f, 5.f), WhitePaintMID, TEXT("LotTick"), false, 0.f, false);
		SpawnBox(FVector(X, Center.Y + BS * 0.38f, 26.f), FVector(22.f, 300.f, 5.f), WhitePaintMID, TEXT("LotTick"), false, 0.f, false);
	}

	// parked-car spots on both long edges
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = Center.X - BS * 0.34f + float(i) * (BS * 0.68f / 5.f);
		FNeonParkedSpot Top;
		Top.Position = FVector(X, Center.Y - BS * 0.38f - 260.f, 0.f);
		Top.YawDeg = 90.f;
		ParkedSpots.Add(Top);
		FNeonParkedSpot Bottom;
		Bottom.Position = FVector(X, Center.Y + BS * 0.38f + 260.f, 0.f);
		Bottom.YawDeg = 270.f;
		ParkedSpots.Add(Bottom);
	}

	AddLamp(Center + FVector(BS * 0.42f, BS * 0.42f, 0.f), FVector(-1.f, -1.f, 0.f).GetSafeNormal2D(), true);

	FNeonPickupSpot Health;
	Health.Position = Center + FVector(0.f, 0.f, 40.f);
	Health.Kind = EPickupKind::Health;
	Health.Amount = 50;
	PickupSpots.Add(Health);
}

void ANeonCityGenerator::AddPlaza(const FVector& BlockMin, bool bCentral)
{
	const float BS = NeonCity::BlockSize;
	const FVector Center = BlockMin + FVector(BS * 0.5f, BS * 0.5f, 0.f);

	SpawnBox(FVector(Center.X, Center.Y, 17.f), FVector(BS - 400.f, BS - 400.f, 12.f), ConcreteMat, TEXT("Plaza"), true, 0.f, false);

	// fountain
	SpawnMesh(CylinderMesh, StoneMID, Center + FVector(0.f, 0.f, 55.f), FRotator::ZeroRotator,
		FVector(7.6f, 7.6f, 1.1f), TEXT("FountainBasin"), true);
	SpawnMesh(CylinderMesh, WaterMID, Center + FVector(0.f, 0.f, 92.f), FRotator::ZeroRotator,
		FVector(6.6f, 6.6f, 0.22f), TEXT("FountainWater"), false, false);
	SpawnMesh(CylinderMesh, StoneMID, Center + FVector(0.f, 0.f, 210.f), FRotator::ZeroRotator,
		FVector(0.9f, 0.9f, 3.4f), TEXT("FountainPillar"), false);
	SpawnMesh(SphereMesh, WaterMID, Center + FVector(0.f, 0.f, 395.f), FRotator::ZeroRotator,
		FVector(1.7f, 1.7f, 1.1f), TEXT("FountainTop"), false, false);
	if (Subsystem)
	{
		Subsystem->RegisterCircleCollider(Center, 400.f);
	}

	for (int32 i = 0; i < 4; ++i)
	{
		const float Ang = float(i) * 90.f + 45.f;
		const FVector BenchPos = Center + NeonMath::HeadingFromYaw(Ang) * 1050.f + FVector(0.f, 0.f, 55.f);
		SpawnBox(BenchPos, FVector(300.f, 68.f, 46.f), WoodMID, TEXT("PlazaBench"), false, Ang, false);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		const float Ang = float(i) * 90.f;
		AddStreetFurniture(Center + NeonMath::HeadingFromYaw(Ang) * 1500.f + FVector(0.f, 0.f, 23.f), Ang + 90.f);
	}
	const float Corner = BS * 0.5f - 500.f;
	AddLamp(Center + FVector(Corner, Corner, 0.f), FVector(-1.f, -1.f, 0.f).GetSafeNormal2D(), true);
	AddLamp(Center + FVector(-Corner, -Corner, 0.f), FVector(1.f, 1.f, 0.f).GetSafeNormal2D(), false);
	AddLamp(Center + FVector(Corner, -Corner, 0.f), FVector(-1.f, 1.f, 0.f).GetSafeNormal2D(), false);
	AddLamp(Center + FVector(-Corner, Corner, 0.f), FVector(1.f, -1.f, 0.f).GetSafeNormal2D(), false);

	FNeonPickupSpot Cash;
	Cash.Position = Center + FVector(800.f, -800.f, 40.f);
	Cash.Kind = EPickupKind::Cash;
	Cash.Amount = bCentral ? 120 : 75;
	PickupSpots.Add(Cash);
}
