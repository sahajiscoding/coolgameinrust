#include "NeonCityDirector.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "NeonCityGenerator.h"
#include "NeonVehiclePawn.h"
#include "NeonPedestrian.h"
#include "NeonPlayerCharacter.h"
#include "NeonPickup.h"
#include "NeonPlayerController.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyAtmosphere.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	FLinearColor LerpColor(const FLinearColor& A, const FLinearColor& B, float T)
	{
		return FLinearColor(
			FMath::Lerp(A.R, B.R, T),
			FMath::Lerp(A.G, B.G, T),
			FMath::Lerp(A.B, B.B, T),
			FMath::Lerp(A.A, B.A, T));
	}

	FLinearColor RandomCarPaint(FRandomStream& Stream)
	{
		static const FLinearColor Colors[] = {
			FLinearColor(0.75f, 0.12f, 0.14f), FLinearColor(0.12f, 0.30f, 0.78f),
			FLinearColor(0.12f, 0.62f, 0.30f), FLinearColor(0.92f, 0.55f, 0.10f),
			FLinearColor(0.55f, 0.55f, 0.58f), FLinearColor(0.10f, 0.10f, 0.12f),
			FLinearColor(0.94f, 0.94f, 0.95f), FLinearColor(0.55f, 0.16f, 0.72f),
			FLinearColor(0.95f, 0.78f, 0.12f), FLinearColor(0.10f, 0.68f, 0.72f)
		};
		return Colors[Stream.RandRange(0, 9)];
	}
}

ANeonCityDirector::ANeonCityDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	DirectorRandom.Initialize(777001);
}

void ANeonCityDirector::BeginPlay()
{
	Super::BeginPlay();
	Subsystem = UNeonLibrary::GetNeonSubsystem(this);
	if (!Subsystem)
	{
		return;
	}
	Subsystem->Director = this;

	EnsureEnvironment();
	CreateEffectPools();

	Generator = GetWorld()->SpawnActor<ANeonCityGenerator>(
		ANeonCityGenerator::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (Generator)
	{
		Generator->GenerateCity(Subsystem);
	}

	SpawnInitialPopulation();
	Subsystem->MissionRestartTimer = 1.5f;
}

void ANeonCityDirector::EnsureEnvironment()
{
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		SunActor = *It;
		break;
	}
	if (SunActor)
	{
		SunComponent = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent());
	}
	if (!SunComponent)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SunActor = GetWorld()->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(),
			FVector(0.f, 0.f, 9000.f), FRotator(-50.f, 35.f, 0.f), Params);
		if (SunActor)
		{
			SunActor->SetActorLabel(TEXT("NeonSun"));
			SunComponent = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent());
		}
	}
	if (SunComponent)
	{
		SunComponent->SetMobility(EComponentMobility::Movable);
		SunComponent->bAtmosphereSunLight = true;
		SunComponent->SetCastShadows(true);
		SunComponent->SetIntensity(3.f);
	}

	bool bHasSkyAtmo = false;
	for (TActorIterator<ASkyAtmosphere> It(GetWorld()); It; ++It)
	{
		bHasSkyAtmo = true;
		break;
	}
	if (!bHasSkyAtmo)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASkyAtmosphere* Sky = GetWorld()->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			Sky->SetActorLabel(TEXT("NeonSky"));
		}
	}

	ASkyLight* SkyLightActor = nullptr;
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		SkyLightActor = *It;
		break;
	}
	if (!SkyLightActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SkyLightActor = GetWorld()->SpawnActor<ASkyLight>(ASkyLight::StaticClass(),
			FVector(0.f, 0.f, 5000.f), FRotator::ZeroRotator, Params);
		if (SkyLightActor)
		{
			SkyLightActor->SetActorLabel(TEXT("NeonSkyLight"));
		}
	}
	if (SkyLightActor)
	{
		SkyLightComponent = Cast<USkyLightComponent>(SkyLightActor->GetLightComponent());
		if (SkyLightComponent)
		{
			SkyLightComponent->SetMobility(EComponentMobility::Movable);
			SkyLightComponent->SourceType = ESkyLightSourceType::SLS_CapturedScene;
			SkyLightComponent->bRealTimeCapture = true;
		}
	}

	AExponentialHeightFog* FogActor = nullptr;
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		FogActor = *It;
		break;
	}
	if (!FogActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		FogActor = GetWorld()->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (FogActor)
		{
			FogActor->SetActorLabel(TEXT("NeonFog"));
		}
	}
	if (FogActor)
	{
		FogComponent = FogActor->GetComponent();
	}

	bool bHasPPV = false;
	for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It)
	{
		bHasPPV = true;
		break;
	}
	if (!bHasPPV)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (APostProcessVolume* PPV = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, Params))
		{
			PPV->SetActorLabel(TEXT("NeonPostProcess"));
			PPV->bUnbound = true;
		}
	}
}

void ANeonCityDirector::CreateEffectPools()
{
	UMaterialInterface* Solid = UNeonLibrary::GetMaterial(NeonAssets::MatSolid);
	TracerMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.62f, 0.18f), 0.3f, 0.f, 6.f);
	SparkMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.78f, 0.25f), 0.3f, 0.f, 4.f);
	SmokeMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(0.42f, 0.42f, 0.45f), 1.f, 0.f, 0.f);
	FireMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.42f, 0.08f), 0.6f, 0.f, 3.f);
	BeaconMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.8f, 0.1f), 0.4f, 0.f, 2.5f);

	UStaticMesh* Cube = UNeonLibrary::GetBasicMesh(NeonAssets::MeshCube);
	UStaticMesh* Sphere = UNeonLibrary::GetBasicMesh(NeonAssets::MeshSphere);
	UStaticMesh* Cylinder = UNeonLibrary::GetBasicMesh(NeonAssets::MeshCylinder);

	auto SpawnPoolActor = [this](UStaticMesh* Mesh, UMaterialInterface* Mat, const TCHAR* Label) -> AStaticMeshActor*
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = this;
		AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
			FVector(0.f, 0.f, -6000.f), FRotator::ZeroRotator, Params);
		if (!Actor || !Mesh)
		{
			return nullptr;
		}
		Actor->SetActorLabel(Label);
		UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
		Comp->SetStaticMesh(Mesh);
		if (Mat)
		{
			Comp->SetMaterial(0, Mat);
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->CastShadow = false;
		Actor->SetActorHiddenInGame(true);
		return Actor;
	};

	for (int32 i = 0; i < 10; ++i)
	{
		FNeonTracerItem Item;
		Item.Actor = SpawnPoolActor(Cube, TracerMID, TEXT("Tracer"));
		Tracers.Add(Item);
	}
	for (int32 i = 0; i < 48; ++i)
	{
		FNeonSparkItem Item;
		Item.Actor = SpawnPoolActor(Sphere, SparkMID, TEXT("Spark"));
		Sparks.Add(Item);
	}
	for (int32 i = 0; i < 28; ++i)
	{
		FNeonPuffItem Item;
		Item.Actor = SpawnPoolActor(Sphere, SmokeMID, TEXT("Puff"));
		Puffs.Add(Item);
	}

	BeaconBeam = SpawnPoolActor(Cylinder, BeaconMID, TEXT("MissionBeaconBeam"));
	if (BeaconBeam)
	{
		BeaconBeam->SetActorScale3D(FVector(0.18f, 0.18f, 60.f));
	}
	BeaconRing = SpawnPoolActor(Sphere, BeaconMID, TEXT("MissionBeaconRing"));
	if (BeaconRing)
	{
		BeaconRing->SetActorScale3D(FVector(5.f, 5.f, 0.3f));
	}
}

ANeonVehiclePawn* ANeonCityDirector::SpawnVehicle(const FVector& Location, float YawDeg,
	ENeonVehicleKind Kind, const FLinearColor& Paint, float ScaleFactor, bool bTaxiStyle)
{
	const FTransform SpawnTransform(FRotator(0.f, YawDeg, 0.f), Location, FVector::OneVector);
	ANeonVehiclePawn* Vehicle = GetWorld()->SpawnActorDeferred<ANeonVehiclePawn>(
		ANeonVehiclePawn::StaticClass(), SpawnTransform, this,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Vehicle)
	{
		return nullptr;
	}
	Vehicle->ConfigureVehicle(Kind, Paint, ScaleFactor, bTaxiStyle);
	Vehicle->FinishSpawningActor(SpawnTransform);
	return Vehicle;
}

ANeonPedestrian* ANeonCityDirector::SpawnPed(const FVector& Location)
{
	const float Yaw = DirectorRandom.FRandRange(0.f, 360.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	return GetWorld()->SpawnActor<ANeonPedestrian>(ANeonPedestrian::StaticClass(),
		Location, FRotator(0.f, Yaw, 0.f), Params);
}

void ANeonCityDirector::SpawnPickupAt(const FVector& Location, EPickupKind Kind, int32 Amount, float RespawnTime)
{
	const FTransform SpawnTransform(FRotator::ZeroRotator, Location, FVector::OneVector);
	ANeonPickup* Pickup = GetWorld()->SpawnActorDeferred<ANeonPickup>(
		ANeonPickup::StaticClass(), SpawnTransform, this,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Pickup)
	{
		return;
	}
	Pickup->ConfigurePickup(Kind, Amount, RespawnTime);
	Pickup->FinishSpawningActor(SpawnTransform);
}

void ANeonCityDirector::SpawnTrafficCarFarFromPlayer()
{
	const FVector Reference = (Subsystem && Subsystem->PlayerPawn)
		? Subsystem->PlayerPawn->GetActorLocation()
		: Subsystem ? Subsystem->PlayerStartLocation : FVector::ZeroVector;

	for (int32 Attempt = 0; Attempt < 20; ++Attempt)
	{
		const int32 IX = DirectorRandom.RandRange(0, NeonCity::RoadsX - 1);
		const int32 IY = DirectorRandom.RandRange(0, NeonCity::RoadsY - 1);
		static const float DirYaws[4] = { 0.f, 90.f, 180.f, 270.f };
		const float Yaw = DirYaws[DirectorRandom.RandRange(0, 3)];
		const FVector Heading = NeonMath::HeadingFromYaw(Yaw);
		const FVector Right = NeonMath::RightFromHeading(Heading);
		const FVector Pos = NeonCity::Intersection(IX, IY) + Heading * (NeonCity::Pitch * 0.3f) +
			Right * (NeonCity::RoadWidth * 0.27f);
		if (FVector::Dist2D(Pos, Reference) < 7000.f)
		{
			continue;
		}
		if (Subsystem && Subsystem->IsPointBlocked(Pos, 300.f))
		{
			continue;
		}
		bool bTooClose = false;
		if (Subsystem)
		{
			for (ANeonVehiclePawn* Other : Subsystem->Vehicles)
			{
				if (IsValid(Other) && FVector::Dist2D(Pos, Other->GetActorLocation()) < 800.f)
				{
					bTooClose = true;
					break;
				}
			}
		}
		if (bTooClose)
		{
			continue;
		}
		const bool bTaxi = DirectorRandom.FRandRange(0.f, 1.f) < 0.16f;
		SpawnVehicle(Pos, Yaw, ENeonVehicleKind::Traffic,
			bTaxi ? FLinearColor(0.95f, 0.78f, 0.12f) : RandomCarPaint(DirectorRandom),
			DirectorRandom.FRandRange(0.92f, 1.12f), bTaxi);
		return;
	}
}

void ANeonCityDirector::SpawnInitialPopulation()
{
	for (int32 i = 0; i < 14; ++i)
	{
		SpawnTrafficCarFarFromPlayer();
	}

	// parked cars from generator spots (shuffled)
	if (Generator)
	{
		TArray<FNeonParkedSpot> Spots = Generator->ParkedSpots;
		for (int32 i = Spots.Num() - 1; i > 0; --i)
		{
			const int32 J = DirectorRandom.RandRange(0, i);
			Swap(Spots[i], Spots[J]);
		}
		const int32 Count = FMath::Min(Spots.Num(), 26);
		for (int32 i = 0; i < Count; ++i)
		{
			if (DirectorRandom.FRandRange(0.f, 1.f) < 0.55f)
			{
				continue;
			}
			SpawnVehicle(Spots[i].Position, Spots[i].YawDeg, ENeonVehicleKind::Parked,
				RandomCarPaint(DirectorRandom), DirectorRandom.FRandRange(0.9f, 1.15f), false);
		}

		// the player's starter car
		SpawnVehicle(Generator->StarterCarLocation, Generator->StarterCarYaw,
			ENeonVehicleKind::Parked, FLinearColor(0.95f, 0.16f, 0.45f), 1.05f, false);
	}

	const FVector Reference = Subsystem ? Subsystem->PlayerStartLocation : FVector::ZeroVector;
	for (int32 i = 0; i < 26; ++i)
	{
		for (int32 Attempt = 0; Attempt < 12; ++Attempt)
		{
			const FVector Pos = NeonCity::RandomSidewalkPoint(DirectorRandom);
			const float Dist = FVector::Dist2D(Pos, Reference);
			if (Dist < 1500.f || (Subsystem && Subsystem->IsPointBlocked(Pos, 140.f)))
			{
				continue;
			}
			SpawnPed(Pos + FVector(0.f, 0.f, 24.f));
			break;
		}
	}

	if (Generator)
	{
		for (const FNeonPickupSpot& Spot : Generator->PickupSpots)
		{
			SpawnPickupAt(Spot.Position, Spot.Kind, Spot.Amount, 45.f);
		}
	}
}

void ANeonCityDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Subsystem || DeltaTime <= 0.f)
	{
		return;
	}

	Subsystem->CrimeTimer = FMath::Max(0.f, Subsystem->CrimeTimer - DeltaTime);
	Subsystem->GunshotTimer = FMath::Max(0.f, Subsystem->GunshotTimer - DeltaTime);

	UpdateDayCycle(DeltaTime);
	UpdateTrafficLights();
	UpdateEffects(DeltaTime);
	UpdateMissionBeacon();

	if (Subsystem->Phase == EGamePhase::Paused)
	{
		return;
	}

	if (Subsystem->Phase == EGamePhase::Playing)
	{
		UpdateMissions(DeltaTime);
		UpdateWanted(DeltaTime);
		UpdatePickups();
	}
	UpdateAgentCollisions();
	MaintainPopulation(DeltaTime);

	// burning wreck injures the driver
	if (Subsystem->Phase == EGamePhase::Playing && Subsystem->PlayerVehicle && Subsystem->PlayerCharacter &&
		Subsystem->PlayerPawn == (APawn*)Subsystem->PlayerVehicle && Subsystem->PlayerVehicle->GetHealth() < 15.f &&
		Subsystem->PlayerVehicle->IsPlayerDriven())
	{
		const bool bDied = Subsystem->PlayerCharacter->ApplyHealthDamage(3.f * DeltaTime);
		if (bDied)
		{
			if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(Subsystem->PlayerController))
			{
				PC->OnPlayerWasted();
			}
		}
	}
}

void ANeonCityDirector::UpdateDayCycle(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub)
	{
		return;
	}
	Sub->DayTimeHours = FMath::Fmod(Sub->DayTimeHours + DeltaTime * (24.f / 360.f), 24.f);
	const float Hour = Sub->DayTimeHours;

	const float SunSine = FMath::Sin(PI * (Hour - 6.f) / 12.f);
	Sub->SunAmount = FMath::Pow(FMath::Clamp(SunSine, 0.f, 1.f), 0.65f);
	Sub->NightFactor = 1.f - Sub->SunAmount;

	const float ElevationDeg = -14.f + Sub->SunAmount * 64.f;
	const float AzimuthDeg = (Hour / 24.f) * 360.f - 90.f;
	if (SunComponent)
	{
		SunComponent->SetWorldRotation(FRotator(-ElevationDeg, AzimuthDeg, 0.f));
		SunComponent->SetIntensity(FMath::Lerp(0.06f, 3.1f, Sub->SunAmount));
		const FLinearColor LowSun(1.f, 0.42f, 0.16f);
		const FLinearColor HighSun(1.f, 0.97f, 0.9f);
		SunComponent->SetLightColor(LerpColor(LowSun, HighSun, FMath::Clamp(Sub->SunAmount * 1.6f, 0.f, 1.f)));
	}
	if (SkyLightComponent)
	{
		SkyLightComponent->SetIntensity(FMath::Lerp(0.22f, 1.15f, Sub->SunAmount));
		SkyLightComponent->SetLightColor(LerpColor(FLinearColor(0.35f, 0.45f, 0.75f), FLinearColor(1.f, 1.f, 1.f), Sub->SunAmount));
	}
	if (FogComponent)
	{
		const float DawnFactor = FMath::Clamp(1.f - FMath::Abs(Hour - 6.5f) / 1.6f, 0.f, 1.f) +
			FMath::Clamp(1.f - FMath::Abs(Hour - 18.5f) / 1.6f, 0.f, 1.f);
		FLinearColor FogColor = LerpColor(FLinearColor(0.50f, 0.60f, 0.78f), FLinearColor(0.02f, 0.03f, 0.07f), Sub->NightFactor);
		FogColor = LerpColor(FogColor, FLinearColor(0.38f, 0.19f, 0.09f), FMath::Clamp(DawnFactor, 0.f, 0.75f) * Sub->SunAmount);
		FogComponent->SetFogInscatteringColor(FogColor);
		FogComponent->SetFogDensity(FMath::Lerp(0.0038f, 0.0095f, Sub->NightFactor));
	}

	// street lights + lamp heads
	for (APointLight* Light : Sub->StreetLights)
	{
		if (Light)
		{
			if (UPointLightComponent* Comp = Light->GetLightComponent())
			{
				Comp->SetIntensity(Sub->NightFactor * 18000.f);
			}
		}
	}
	for (UMaterialInstanceDynamic* MID : Sub->LampMIDs)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), Sub->NightFactor * 3.2f);
		}
	}

	// aircraft beacons on tall towers blink (stronger after dark)
	for (UMaterialInstanceDynamic* MID : Sub->BeaconMIDs)
	{
		if (MID)
		{
			const float Cycle = FMath::Sin(GetWorld() ? GetWorld()->GetTimeSeconds() * 2.6f : 0.f);
			const float I = (Cycle > 0.35f) ? (0.4f + Sub->NightFactor * 3.4f) : 0.06f;
			MID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), I);
		}
	}

	// building windows glow up at night
	static float LastFacadeNight = -1.f;
	if (FMath::Abs(Sub->NightFactor - LastFacadeNight) > 0.015f)
	{
		LastFacadeNight = Sub->NightFactor;
		const float Emissive = FMath::Lerp(0.18f, 2.4f, Sub->NightFactor);
		for (UMaterialInstanceDynamic* MID : Sub->FacadeMIDs)
		{
			if (MID)
			{
				MID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), Emissive);
			}
		}
	}
}

void ANeonCityDirector::UpdateTrafficLights()
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub || Sub->TrafficLights.Num() == 0 || !GetWorld())
	{
		return;
	}
	const float CycleT = FMath::Fmod(GetWorld()->GetTimeSeconds(), 12.f);
	const int32 PhaseInt = int32(CycleT * 2.f);
	if (PhaseInt == LastTrafficLightPhase)
	{
		return;
	}
	LastTrafficLightPhase = PhaseInt;

	int32 NSState = 0; // 0 red, 1 yellow, 2 green
	if (CycleT < 5.f) { NSState = 2; }
	else if (CycleT < 6.5f) { NSState = 1; }
	int32 EWState = 0;
	if (CycleT >= 6.5f && CycleT < 11.5f) { EWState = 2; }
	else if (CycleT >= 11.5f) { EWState = 1; }

	for (FNeonTrafficLightRefs& Refs : Sub->TrafficLights)
	{
		const int32 State = Refs.bNSGreen ? NSState : EWState;
		if (Refs.RedMID) { Refs.RedMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), State == 0 ? 5.f : 0.12f); }
		if (Refs.YellowMID) { Refs.YellowMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), State == 1 ? 5.f : 0.12f); }
		if (Refs.GreenMID) { Refs.GreenMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), State == 2 ? 5.f : 0.12f); }
	}
}

void ANeonCityDirector::UpdateMissions(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub || Sub->Phase != EGamePhase::Playing)
	{
		return;
	}
	if (!Sub->Mission.bActive)
	{
		Sub->MissionRestartTimer -= DeltaTime;
		if (Sub->MissionRestartTimer <= 0.f)
		{
			GenerateNextMission();
		}
		return;
	}

	FNeonMissionInfo& Mission = Sub->Mission;
	if (Mission.bHasTimer)
	{
		Mission.TimeRemaining -= DeltaTime;
		if (Mission.TimeRemaining <= 0.f)
		{
			FailMission();
			return;
		}
	}

	if (!Sub->PlayerPawn)
	{
		return;
	}
	const FVector PlayerPos = Sub->PlayerPawn->GetActorLocation();
	if (FVector::Dist2D(PlayerPos, Mission.Target) > 270.f)
	{
		return;
	}

	ANeonPlayerController* PC = Cast<ANeonPlayerController>(Sub->PlayerController);
	if (Mission.Stage == EMissionStage::Pickup)
	{
		if (PC)
		{
			PC->ShowToast(TEXT("PACKAGE SECURED"), TEXT("Deliver it to the drop-off"), FLinearColor(0.3f, 0.9f, 0.4f), 2.2f);
		}
		UNeonLibrary::PlaySoundAt(this, NeonAssets::SndCash, PlayerPos, 0.9f, 1.f);
		SpawnImpactSparks(Mission.Target + FVector(0.f, 0.f, 120.f), 10.f);

		Mission.Stage = EMissionStage::Deliver;
		Mission.Target = NeonCity::RandomRoadPoint(DirectorRandom, Mission.Target, 8000.f, 24000.f);
		const float Dist = FVector::Dist2D(PlayerPos, Mission.Target);
		Mission.Reward = int32(FMath::Clamp(Dist / 12.f, 250.f, 750.f)) + DirectorRandom.RandRange(0, 150);
		Mission.TimeRemaining = FMath::Clamp(Dist / 300.f + 35.f, 50.f, 170.f);
		Mission.InitialTime = Mission.TimeRemaining;
		Mission.bHasTimer = true;
		Mission.Title = TEXT("DELIVER THE PACKAGE");
		Mission.Hint = TEXT("Follow the yellow beacon");
		Sub->AddCrime(6.f, PlayerPos);
	}
	else if (Mission.Stage == EMissionStage::Deliver || Mission.Stage == EMissionStage::Race)
	{
		Sub->Money += Mission.Reward;
		Sub->CompletedDeliveries++;
		if (PC)
		{
			PC->ShowToast(TEXT("JOB DONE"), FString::Printf(TEXT("+$%d  •  jobs completed: %d"),
				Mission.Reward, Sub->CompletedDeliveries), FLinearColor(0.3f, 0.95f, 0.45f), 3.f);
		}
		UNeonLibrary::PlaySoundAt(this, NeonAssets::SndMissionComplete, PlayerPos, 0.9f, 1.f);
		SpawnImpactSparks(Mission.Target + FVector(0.f, 0.f, 140.f), 22.f);

		if (Mission.Stage == EMissionStage::Deliver && DirectorRandom.FRandRange(0.f, 1.f) < 0.3f)
		{
			Sub->AddCrime(14.f, PlayerPos);
			if (PC)
			{
				PC->ShowToast(TEXT("SPOTTED"), TEXT("Somebody saw that drop"), FLinearColor(1.f, 0.55f, 0.15f), 2.4f);
			}
		}
		Mission.bActive = false;
		Mission.Stage = EMissionStage::None;
		Sub->MissionRestartTimer = 2.5f;
	}
}

void ANeonCityDirector::GenerateNextMission()
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub || !Sub->PlayerPawn)
	{
		return;
	}
	Sub->MissionCounter++;
	FNeonMissionInfo& Mission = Sub->Mission;
	const FVector PlayerPos = Sub->PlayerPawn->GetActorLocation();
	Mission.bActive = true;

	const bool bRace = (Sub->MissionCounter % 3 == 0);
	if (bRace)
	{
		Mission.Stage = EMissionStage::Race;
		Mission.Target = NeonCity::RandomRoadPoint(DirectorRandom, PlayerPos, 9000.f, 24000.f);
		const float Dist = FVector::Dist2D(PlayerPos, Mission.Target);
		Mission.TimeRemaining = FMath::Clamp(Dist / 340.f + 30.f, 55.f, 150.f);
		Mission.InitialTime = Mission.TimeRemaining;
		Mission.bHasTimer = true;
		Mission.Reward = int32(FMath::Clamp(Dist / 9.f, 350.f, 950.f));
		Mission.Title = TEXT("REACH THE CHECKPOINT");
		Mission.Hint = TEXT("Grab a car and floor it");
	}
	else
	{
		Mission.Stage = EMissionStage::Pickup;
		if (Sub->MissionCounter <= 1)
		{
			Mission.Target = NeonCity::RandomRoadPoint(DirectorRandom, PlayerPos, 1800.f, 6500.f);
		}
		else
		{
			Mission.Target = NeonCity::RandomRoadPoint(DirectorRandom, PlayerPos, 2200.f, 9000.f);
		}
		Mission.bHasTimer = false;
		Mission.Reward = 0;
		Mission.TimeRemaining = 0.f;
		Mission.InitialTime = 0.f;
		Mission.Title = TEXT("PICK UP THE PACKAGE");
		Mission.Hint = TEXT("Yellow beacon • get paid on delivery");
	}

	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(Sub->PlayerController))
	{
		PC->ShowToast(Mission.Title, Mission.Hint, FLinearColor(1.f, 0.8f, 0.15f), 3.f);
	}
}

void ANeonCityDirector::FailMission()
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub)
	{
		return;
	}
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(Sub->PlayerController))
	{
		PC->ShowToast(TEXT("MISSION FAILED"), TEXT("Out of time"), FLinearColor(0.95f, 0.25f, 0.25f), 2.6f);
	}
	Sub->Mission.bActive = false;
	Sub->Mission.Stage = EMissionStage::None;
	Sub->MissionRestartTimer = 3.f;
}

void ANeonCityDirector::UpdateMissionBeacon()
{
	const bool bShow = Subsystem && Subsystem->Mission.bActive && Subsystem->Phase == EGamePhase::Playing;
	if (BeaconBeam) { BeaconBeam->SetActorHiddenInGame(!bShow); }
	if (BeaconRing) { BeaconRing->SetActorHiddenInGame(!bShow); }
	if (!bShow)
	{
		return;
	}
	const FVector Target = Subsystem->Mission.Target;
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (BeaconBeam)
	{
		BeaconBeam->SetActorLocation(FVector(Target.X, Target.Y, 3050.f));
		const float Pulse = 0.16f + 0.05f * FMath::Sin(T * 3.f);
		BeaconBeam->SetActorScale3D(FVector(Pulse, Pulse, 60.f));
	}
	if (BeaconRing)
	{
		BeaconRing->SetActorLocation(FVector(Target.X, Target.Y, 42.f));
		const float RingScale = 4.2f + 0.9f * (0.5f + 0.5f * FMath::Sin(T * 3.2f));
		BeaconRing->SetActorScale3D(FVector(RingScale, RingScale, 0.3f));
	}
}

void ANeonCityDirector::UpdateWanted(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub || Sub->Phase != EGamePhase::Playing)
	{
		return;
	}

	const bool bWitnessed = Sub->CrimeTimer > 0.f;
	const int32 LevelBeforeDecay = Sub->GetWantedLevel();
	const float DecayRate = bWitnessed ? 0.f : (LevelBeforeDecay == 0 ? 3.2f : 1.7f);
	Sub->WantedHeat = FMath::Max(0.f, Sub->WantedHeat - DecayRate * DeltaTime);
	const int32 Level = Sub->GetWantedLevel();

	ANeonPlayerController* PC = Cast<ANeonPlayerController>(Sub->PlayerController);
	if (Level > LastWantedLevel && Level > 0)
	{
		if (PC)
		{
			PC->ShowToast(FString::Printf(TEXT("WANTED LEVEL %d"), Level),
				TEXT("Lose the heat to cool down"), FLinearColor(1.f, 0.4f, 0.15f), 2.4f);
		}
	}
	else if (Level == 0 && LastWantedLevel > 0)
	{
		if (PC)
		{
			PC->ShowToast(TEXT("HEAT CLEARED"), TEXT("You're clean... for now"), FLinearColor(0.4f, 0.9f, 1.f), 2.4f);
		}
	}
	LastWantedLevel = Level;

	// count police
	TArray<ANeonVehiclePawn*> PoliceCars;
	for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
	{
		if (IsValid(Vehicle) && Vehicle->GetVehicleKind() == ENeonVehicleKind::Police)
		{
			PoliceCars.Add(Vehicle);
		}
	}
	const int32 Desired = FMath::Min(Level, 4);

	PoliceSpawnTimer -= DeltaTime;
	if (PoliceCars.Num() < Desired && PoliceSpawnTimer <= 0.f && Sub->PlayerPawn)
	{
		PoliceSpawnTimer = 2.2f;
		const FVector PlayerPos = Sub->PlayerPawn->GetActorLocation();
		for (int32 Attempt = 0; Attempt < 16; ++Attempt)
		{
			const int32 IX = DirectorRandom.RandRange(0, NeonCity::RoadsX - 1);
			const int32 IY = DirectorRandom.RandRange(0, NeonCity::RoadsY - 1);
			const FVector Pos = NeonCity::Intersection(IX, IY);
			const float Dist = FVector::Dist2D(Pos, PlayerPos);
			if (Dist < 6500.f || Dist > 11500.f)
			{
				continue;
			}
			const float Yaw = NeonMath::YawTo(Pos, PlayerPos);
			SpawnVehicle(Pos, Yaw, ENeonVehicleKind::Police, FLinearColor(0.94f, 0.94f, 0.96f), 1.04f, false);
			break;
		}
	}

	if (PoliceCars.Num() > Desired)
	{
		PoliceDespawnTimer += DeltaTime;
		if (PoliceDespawnTimer > 1.f)
		{
			PoliceDespawnTimer = 0.f;
			ANeonVehiclePawn* Farthest = nullptr;
			float FarthestDist = 0.f;
			for (ANeonVehiclePawn* Cop : PoliceCars)
			{
				const float Dist = Sub->PlayerPawn ? FVector::Dist2D(Cop->GetActorLocation(), Sub->PlayerPawn->GetActorLocation()) : 0.f;
				if (Dist > FarthestDist)
				{
					FarthestDist = Dist;
					Farthest = Cop;
				}
			}
			if (Farthest && FarthestDist > (Desired == 0 ? 1500.f : 1000.f))
			{
				Farthest->Destroy();
			}
		}
	}
	else
	{
		PoliceDespawnTimer = 0.f;
	}

	// bust meter: pinned near a cruiser at low speed
	if (!Sub->PlayerPawn)
	{
		return;
	}
	float PlayerSpeed = 0.f;
	bool bOnFoot = false;
	if (ANeonVehiclePawn* PlayerVehicle = Cast<ANeonVehiclePawn>(Sub->PlayerPawn))
	{
		PlayerSpeed = PlayerVehicle->GetVehicleVelocity().Size2D();
	}
	else
	{
		PlayerSpeed = Sub->PlayerPawn->GetVelocity().Size2D();
		bOnFoot = true;
	}
	float NearestCop = TNumericLimits<float>::Max();
	for (ANeonVehiclePawn* Cop : PoliceCars)
	{
		NearestCop = FMath::Min(NearestCop, FVector::Dist2D(Cop->GetActorLocation(), Sub->PlayerPawn->GetActorLocation()));
	}
	if (Level > 0 && NearestCop < 820.f && PlayerSpeed < 470.f)
	{
		Sub->BustMeter += DeltaTime / (bOnFoot ? 2.0f : 3.2f);
		if (Sub->BustMeter >= 1.f)
		{
			Sub->BustMeter = 0.f;
			Sub->Phase = EGamePhase::Busted;
			if (PC)
			{
				PC->OnPlayerBusted();
			}
		}
	}
	else
	{
		Sub->BustMeter = FMath::Max(0.f, Sub->BustMeter - DeltaTime * 1.4f);
	}
}

void ANeonCityDirector::UpdatePickups()
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub || !Sub->PlayerPawn)
	{
		return;
	}
	const FVector PlayerPos = Sub->PlayerPawn->GetActorLocation();
	const float Radius = Sub->PlayerVehicle && Sub->PlayerPawn == (APawn*)Sub->PlayerVehicle ? 280.f : 200.f;

	for (ANeonPickup* Pickup : Sub->Pickups)
	{
		if (!IsValid(Pickup) || !Pickup->IsActive())
		{
			continue;
		}
		if (FVector::Dist2D(Pickup->GetActorLocation(), PlayerPos) > Radius)
		{
			continue;
		}
		Pickup->Collect();
		SpawnImpactSparks(Pickup->GetActorLocation() + FVector(0.f, 0.f, 60.f), 8.f);
		ANeonPlayerController* PC = Cast<ANeonPlayerController>(Sub->PlayerController);

		if (Pickup->GetPickupKind() == EPickupKind::Cash)
		{
			Sub->Money += Pickup->GetAmount();
			UNeonLibrary::PlaySoundAt(this, NeonAssets::SndCash, PlayerPos, 0.85f, 1.f);
			if (PC)
			{
				PC->ShowToast(FString::Printf(TEXT("+$%d"), Pickup->GetAmount()), TEXT(""), FLinearColor(0.4f, 1.f, 0.5f), 1.1f);
			}
		}
		else
		{
			if (Sub->PlayerCharacter)
			{
				Sub->PlayerCharacter->SetHealth(Sub->PlayerCharacter->GetHealth() + float(Pickup->GetAmount()));
			}
			UNeonLibrary::PlaySoundAt(this, NeonAssets::SndPickup, PlayerPos, 0.85f, 1.f);
			if (PC)
			{
				PC->ShowToast(TEXT("HEALTH +"), FString::Printf(TEXT("+%d HP"), Pickup->GetAmount()), FLinearColor(1.f, 0.45f, 0.45f), 1.1f);
			}
		}
	}
}

void ANeonCityDirector::MaintainPopulation(float DeltaTime)
{
	PopulationTimer -= DeltaTime;
	if (PopulationTimer > 0.f)
	{
		return;
	}
	PopulationTimer = 2.f;
	if (!Subsystem)
	{
		return;
	}

	int32 TrafficCount = 0;
	int32 PedCount = 0;
	for (ANeonVehiclePawn* Vehicle : Subsystem->Vehicles)
	{
		if (IsValid(Vehicle) && Vehicle->GetVehicleKind() == ENeonVehicleKind::Traffic)
		{
			TrafficCount++;
		}
	}
	for (ANeonPedestrian* Ped : Subsystem->Peds)
	{
		if (IsValid(Ped))
		{
			PedCount++;
		}
	}
	while (TrafficCount < 12)
	{
		const int32 Before = TrafficCount;
		SpawnTrafficCarFarFromPlayer();
		TrafficCount++;
		// recount cheap guard against spawn failures looping forever
		int32 Now = 0;
		for (ANeonVehiclePawn* Vehicle : Subsystem->Vehicles)
		{
			if (IsValid(Vehicle) && Vehicle->GetVehicleKind() == ENeonVehicleKind::Traffic)
			{
				Now++;
			}
		}
		TrafficCount = Now;
		if (TrafficCount == Before)
		{
			break;
		}
	}
	if (PedCount < 24 && Subsystem->PlayerPawn)
	{
		const FVector PlayerPos = Subsystem->PlayerPawn->GetActorLocation();
		for (int32 i = 0; i < 3 && PedCount < 26; ++i)
		{
			for (int32 Attempt = 0; Attempt < 12; ++Attempt)
			{
				const FVector Pos = NeonCity::RandomSidewalkPoint(DirectorRandom);
				const float Dist = FVector::Dist2D(Pos, PlayerPos);
				if (Dist < 2500.f || Dist > 15000.f || Subsystem->IsPointBlocked(Pos, 140.f))
				{
					continue;
				}
				SpawnPed(Pos + FVector(0.f, 0.f, 24.f));
				PedCount++;
				break;
			}
		}
	}
}

void ANeonCityDirector::OnPedDown(ANeonPedestrian* Ped, bool bCausedByPlayer)
{
	if (!Ped || !Subsystem)
	{
		return;
	}
	const FVector Loc = Ped->GetActorLocation();
	if (bCausedByPlayer)
	{
		Subsystem->AddCrime(30.f, Loc);
		if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(Subsystem->PlayerController))
		{
			PC->ShowToast(TEXT("PEDESTRIAN DOWN"), TEXT("That's serious heat"), FLinearColor(1.f, 0.3f, 0.25f), 2.2f);
		}
	}
	SpawnPickupAt(Loc + FVector(0.f, 0.f, 35.f), EPickupKind::Cash, DirectorRandom.RandRange(25, 90), 9999.f);
	for (ANeonPedestrian* Other : Subsystem->Peds)
	{
		if (IsValid(Other) && Other != Ped && FVector::Dist2D(Other->GetActorLocation(), Loc) < 650.f)
		{
			Other->NotifyThreat(Loc);
		}
	}
}

ANeonVehiclePawn* ANeonCityDirector::FindNearestDrivableVehicle(const FVector& FromLocation, float MaxDist) const
{
	if (!Subsystem)
	{
		return nullptr;
	}
	ANeonVehiclePawn* Best = nullptr;
	float BestDist = MaxDist;
	for (ANeonVehiclePawn* Vehicle : Subsystem->Vehicles)
	{
		if (!IsValid(Vehicle) || Vehicle->IsWrecked())
		{
			continue;
		}
		const float Dist = FVector::Dist2D(Vehicle->GetActorLocation(), FromLocation);
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Vehicle;
		}
	}
	return Best;
}

void ANeonCityDirector::OnVehicleStolen(ANeonVehiclePawn* Vehicle)
{
	if (!Vehicle || !Subsystem)
	{
		return;
	}
	const ENeonVehicleKind Kind = Vehicle->GetVehicleKind();
	const FVector Loc = Vehicle->GetActorLocation();
	if (Kind == ENeonVehicleKind::Traffic)
	{
		const FVector Right = NeonMath::RightFromHeading(NeonMath::HeadingFromYaw(Vehicle->GetActorRotation().Yaw));
		const float Side = DirectorRandom.FRandRange(0.f, 1.f) < 0.5f ? 1.f : -1.f;
		ANeonPedestrian* Driver = SpawnPed(Loc + Right * (Vehicle->GetHalfWidth() + 190.f) * Side + FVector(0.f, 0.f, 24.f));
		if (Driver)
		{
			Driver->NotifyThreat(Loc);
		}
		Subsystem->AddCrime(18.f, Loc);
		if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(Subsystem->PlayerController))
		{
			PC->ShowToast(TEXT("VEHICLE STOLEN"), TEXT("The driver is not happy"), FLinearColor(1.f, 0.55f, 0.15f), 2.2f);
		}
	}
	else if (Kind == ENeonVehicleKind::Police)
	{
		Subsystem->AddCrime(30.f, Loc);
		if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(Subsystem->PlayerController))
		{
			PC->ShowToast(TEXT("POLICE CRUISER STOLEN"), TEXT("Every cop in the city wants this car"), FLinearColor(1.f, 0.3f, 0.25f), 2.6f);
		}
	}
}

void ANeonCityDirector::UpdateAgentCollisions()
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub)
	{
		return;
	}

	// vehicle vs vehicle (circle approx along body axis)
	for (int32 i = 0; i < Sub->Vehicles.Num(); ++i)
	{
		ANeonVehiclePawn* A = Sub->Vehicles[i];
		if (!IsValid(A))
		{
			continue;
		}
		for (int32 j = i + 1; j < Sub->Vehicles.Num(); ++j)
		{
			ANeonVehiclePawn* B = Sub->Vehicles[j];
			if (!IsValid(B))
			{
				continue;
			}
			FVector Delta = B->GetActorLocation() - A->GetActorLocation();
			Delta.Z = 0.f;
			const float Dist = Delta.Size2D();
			const float Combined = (A->GetLength() + B->GetLength()) * 0.30f;
			if (Dist >= Combined || Dist < 1.f)
			{
				continue;
			}
			const FVector Normal = Delta.GetSafeNormal2D();
			const float Overlap = Combined - Dist;
			const bool bAParked = A->GetVehicleKind() == ENeonVehicleKind::Parked && !A->IsPlayerDriven();
			const bool bBParked = B->GetVehicleKind() == ENeonVehicleKind::Parked && !B->IsPlayerDriven();

			if (bAParked && !bBParked)
			{
				B->SetActorLocation(B->GetActorLocation() + Normal * Overlap);
			}
			else if (bBParked && !bAParked)
			{
				A->SetActorLocation(A->GetActorLocation() - Normal * Overlap);
			}
			else if (!bAParked && !bBParked)
			{
				A->SetActorLocation(A->GetActorLocation() - Normal * Overlap * 0.5f);
				B->SetActorLocation(B->GetActorLocation() + Normal * Overlap * 0.5f);
			}

			const FVector VA = A->IsPlayerDriven() ? A->GetVehicleVelocity() :
				A->GetVehicleKind() != ENeonVehicleKind::Parked ? NeonMath::HeadingFromYaw(A->GetActorRotation().Yaw) * A->GetForwardSpeed() : A->GetVehicleVelocity();
			const FVector VB = B->IsPlayerDriven() ? B->GetVehicleVelocity() :
				B->GetVehicleKind() != ENeonVehicleKind::Parked ? NeonMath::HeadingFromYaw(B->GetActorRotation().Yaw) * B->GetForwardSpeed() : B->GetVehicleVelocity();
			const float Closing = FVector::DotProduct(VA - VB, Normal);
			if (Closing > 240.f)
			{
				const float Damage = (Closing - 240.f) * 0.03f;
				const FVector Mid = (A->GetActorLocation() + B->GetActorLocation()) * 0.5f + FVector(0.f, 0.f, 80.f);
				A->ApplyImpactDamage(Damage, Mid);
				B->ApplyImpactDamage(Damage, Mid);
				const FVector Impulse = Normal * Closing * 0.42f;
				A->ApplyImpulse(-Impulse);
				B->ApplyImpulse(Impulse);
				if ((A->IsPlayerDriven() || B->IsPlayerDriven()) && Closing > 650.f)
				{
					Sub->AddCrime(9.f, Mid);
				}
			}
		}
	}

	// vehicle vs peds + player character
	const bool bPlaying = Sub->Phase == EGamePhase::Playing;
	for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
	{
		if (!IsValid(Vehicle))
		{
			continue;
		}
		const float Speed = Vehicle->GetForwardSpeed();
		if (FMath::Abs(Speed) < 180.f)
		{
			continue;
		}
		const float Length = Vehicle->GetLength();
		const float Radius = Vehicle->GetHalfWidth() + 50.f;
		const FVector Heading = NeonMath::HeadingFromYaw(Vehicle->GetActorRotation().Yaw);
		const float Offsets[3] = { -Length * 0.38f, 0.f, Length * 0.38f };
		const bool bByPlayer = Vehicle->IsPlayerDriven();

		for (ANeonPedestrian* Ped : Sub->Peds)
		{
			if (!IsValid(Ped) || Ped->IsDown())
			{
				continue;
			}
			bool bHit = false;
			for (float Off : Offsets)
			{
				if (FVector::Dist2D(Ped->GetActorLocation(), Vehicle->GetActorLocation() + Heading * Off) < Radius)
				{
					bHit = true;
					break;
				}
			}
			if (bHit)
			{
				Ped->HitByVehicle(FMath::Abs(Speed), Heading, bByPlayer);
			}
		}

		if (bPlaying && Sub->PlayerCharacter && Sub->PlayerPawn == (APawn*)Sub->PlayerCharacter && !bByPlayer)
		{
			bool bHit = false;
			for (float Off : Offsets)
			{
				if (FVector::Dist2D(Sub->PlayerCharacter->GetActorLocation(), Vehicle->GetActorLocation() + Heading * Off) < Radius + 15.f)
				{
					bHit = true;
					break;
				}
			}
			if (bHit)
			{
				Sub->PlayerCharacter->HitByVehicle(FMath::Abs(Speed), Heading, Vehicle);
			}
		}
	}
}

void ANeonCityDirector::SpawnTracer(const FVector& Start, const FVector& End)
{
	if (Tracers.Num() == 0)
	{
		return;
	}
	FNeonTracerItem& Item = Tracers[TracerCursor % Tracers.Num()];
	TracerCursor++;
	if (!Item.Actor)
	{
		return;
	}
	const float Length = FVector::Dist(Start, End);
	Item.Actor->SetActorLocation((Start + End) * 0.5f);
	Item.Actor->SetActorRotation(UKismetMathLibrary::FindLookAtRotation(Start, End));
	Item.Actor->SetActorScale3D(FVector(FMath::Max(Length, 1.f) / 100.f, 0.045f, 0.045f));
	Item.Actor->SetActorHiddenInGame(false);
	Item.Life = 0.06f;
}

void ANeonCityDirector::SpawnImpactSparks(const FVector& Location, float Intensity)
{
	if (Sparks.Num() == 0)
	{
		return;
	}
	const int32 Count = FMath::Clamp(int32(4.f + Intensity / 7.f), 4, 14);
	for (int32 i = 0; i < Count; ++i)
	{
		FNeonSparkItem& Item = Sparks[SparkCursor % Sparks.Num()];
		SparkCursor++;
		if (!Item.Actor)
		{
			continue;
		}
		FVector Dir(DirectorRandom.FRandRange(-1.f, 1.f), DirectorRandom.FRandRange(-1.f, 1.f),
			DirectorRandom.FRandRange(0.1f, 1.2f));
		Dir = Dir.GetSafeNormal();
		Item.Velocity = Dir * DirectorRandom.FRandRange(260.f, 780.f);
		Item.Actor->SetActorLocation(Location + Dir * 12.f);
		const float S = DirectorRandom.FRandRange(0.07f, 0.17f);
		Item.Actor->SetActorScale3D(FVector(S, S, S));
		Item.Actor->SetActorHiddenInGame(false);
		Item.MaxLife = DirectorRandom.FRandRange(0.3f, 0.65f);
		Item.Life = Item.MaxLife;
	}
}

void ANeonCityDirector::SpawnDamagePuff(const FVector& Location, bool bFire)
{
	if (Puffs.Num() == 0)
	{
		return;
	}
	FNeonPuffItem& Item = Puffs[PuffCursor % Puffs.Num()];
	PuffCursor++;
	if (!Item.Actor)
	{
		return;
	}
	if (bFire)
	{
		Item.Actor->GetStaticMeshComponent()->SetMaterial(0, FireMID);
	}
	else
	{
		Item.Actor->GetStaticMeshComponent()->SetMaterial(0, SmokeMID);
	}
	Item.Velocity = FVector(DirectorRandom.FRandRange(-35.f, 35.f), DirectorRandom.FRandRange(-35.f, 35.f),
		DirectorRandom.FRandRange(110.f, 230.f));
	Item.StartScale = bFire ? 0.5f : 0.6f;
	Item.Actor->SetActorLocation(Location);
	Item.Actor->SetActorHiddenInGame(false);
	Item.MaxLife = bFire ? 0.5f : 0.85f;
	Item.Life = Item.MaxLife;
}

void ANeonCityDirector::UpdateEffects(float DeltaTime)
{
	for (FNeonTracerItem& Item : Tracers)
	{
		if (Item.Life > 0.f)
		{
			Item.Life -= DeltaTime;
			if (Item.Life <= 0.f && Item.Actor)
			{
				Item.Actor->SetActorHiddenInGame(true);
			}
		}
	}
	for (FNeonSparkItem& Item : Sparks)
	{
		if (Item.Life > 0.f && Item.Actor)
		{
			Item.Life -= DeltaTime;
			Item.Velocity.Z -= 1500.f * DeltaTime;
			FVector Loc = Item.Actor->GetActorLocation() + Item.Velocity * DeltaTime;
			if (Loc.Z < 40.f)
			{
				Loc.Z = 40.f;
				Item.Velocity.Z *= -0.35f;
				Item.Velocity.X *= 0.7f;
				Item.Velocity.Y *= 0.7f;
			}
			Item.Actor->SetActorLocation(Loc);
			if (Item.Life <= 0.f)
			{
				Item.Actor->SetActorHiddenInGame(true);
			}
		}
	}
	for (FNeonPuffItem& Item : Puffs)
	{
		if (Item.Life > 0.f && Item.Actor)
		{
			Item.Life -= DeltaTime;
			Item.Velocity *= FMath::Exp(-1.6f * DeltaTime);
			Item.Actor->SetActorLocation(Item.Actor->GetActorLocation() + Item.Velocity * DeltaTime);
			const float Age01 = Item.MaxLife > 0.f ? 1.f - (Item.Life / Item.MaxLife) : 1.f;
			const float S = Item.StartScale * (1.f + Age01 * 2.2f);
			Item.Actor->SetActorScale3D(FVector(S, S, S));
			if (Item.Life <= 0.f)
			{
				Item.Actor->SetActorHiddenInGame(true);
			}
		}
	}
}

void ANeonCityDirector::RemoveAllPolice()
{
	if (!Subsystem)
	{
		return;
	}
	TArray<ANeonVehiclePawn*> Copy = Subsystem->Vehicles;
	for (ANeonVehiclePawn* Vehicle : Copy)
	{
		if (IsValid(Vehicle) && Vehicle->GetVehicleKind() == ENeonVehicleKind::Police)
		{
			Vehicle->Destroy();
		}
	}
	LastWantedLevel = 0;
}

void ANeonCityDirector::ResetRun()
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub)
	{
		return;
	}
	Sub->Money = 350;
	Sub->WantedHeat = 0.f;
	Sub->BustMeter = 0.f;
	Sub->CrimeTimer = 0.f;
	Sub->CompletedDeliveries = 0;
	Sub->MissionCounter = 0;
	Sub->Mission = FNeonMissionInfo();
	Sub->MissionRestartTimer = 1.5f;
	LastWantedLevel = 0;

	RemoveAllPolice();
	for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
	{
		if (IsValid(Vehicle))
		{
			Vehicle->RepairVehicle();
		}
	}
	TArray<ANeonPickup*> PickupCopy = Sub->Pickups;
	for (ANeonPickup* Pickup : PickupCopy)
	{
		if (IsValid(Pickup) && Pickup->GetRespawnTime() > 9000.f)
		{
			Pickup->Destroy();
		}
	}

	if (Sub->PlayerCharacter)
	{
		Sub->PlayerCharacter->Revive();
		Sub->PlayerCharacter->ResetWeapon();
		Sub->PlayerCharacter->SetActorLocation(Sub->PlayerStartLocation);
		Sub->PlayerCharacter->SetActorRotation(FRotator(0.f, 20.f, 0.f));
		if (UCharacterMovementComponent* Move = Sub->PlayerCharacter->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
}

void ANeonCityDirector::RespawnPlayer(bool bBusted)
{
	UNeonWorldSubsystem* Sub = Subsystem;
	if (!Sub)
	{
		return;
	}
	const int32 Fee = bBusted ? 150 : 100;
	Sub->Money = FMath::Max(0, Sub->Money - Fee);
	Sub->WantedHeat = 0.f;
	Sub->BustMeter = 0.f;
	Sub->CrimeTimer = 0.f;
	LastWantedLevel = 0;
	RemoveAllPolice();

	if (Sub->Mission.bActive)
	{
		Sub->Mission.bActive = false;
		Sub->Mission.Stage = EMissionStage::None;
		Sub->MissionRestartTimer = 2.5f;
	}

	const FVector RespawnPos = (bBusted ? Sub->PoliceStationLocation : Sub->HospitalLocation) + FVector(0.f, 0.f, 24.f);
	if (Sub->PlayerCharacter)
	{
		Sub->PlayerCharacter->Revive();
		Sub->PlayerCharacter->ResetWeapon();
		Sub->PlayerCharacter->SetActorLocation(RespawnPos);
		Sub->PlayerCharacter->SetActorRotation(FRotator(0.f, 0.f, 0.f));
		if (UCharacterMovementComponent* Move = Sub->PlayerCharacter->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
		}
	}
	Sub->Phase = EGamePhase::Playing;
}
