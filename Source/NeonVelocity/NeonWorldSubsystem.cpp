#include "NeonWorldSubsystem.h"
#include "NeonVehiclePawn.h"
#include "NeonPedestrian.h"
#include "NeonPickup.h"

void UNeonWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Phase = EGamePhase::MainMenu;
	Money = 350;
	WantedHeat = 0.f;
	BustMeter = 0.f;
	DayTimeHours = 9.8f;
	NightFactor = 0.f;
	SunAmount = 1.f;
	Mission = FNeonMissionInfo();
	CompletedDeliveries = 0;
	MissionCounter = 0;
}

void UNeonWorldSubsystem::RegisterVehicle(ANeonVehiclePawn* Vehicle)
{
	if (Vehicle && !Vehicles.Contains(Vehicle))
	{
		Vehicles.Add(Vehicle);
	}
}

void UNeonWorldSubsystem::UnregisterVehicle(ANeonVehiclePawn* Vehicle)
{
	Vehicles.Remove(Vehicle);
}

void UNeonWorldSubsystem::RegisterPed(ANeonPedestrian* Ped)
{
	if (Ped && !Peds.Contains(Ped))
	{
		Peds.Add(Ped);
	}
}

void UNeonWorldSubsystem::UnregisterPed(ANeonPedestrian* Ped)
{
	Peds.Remove(Ped);
}

void UNeonWorldSubsystem::RegisterPickup(ANeonPickup* Pickup)
{
	if (Pickup && !Pickups.Contains(Pickup))
	{
		Pickups.Add(Pickup);
	}
}

void UNeonWorldSubsystem::UnregisterPickup(ANeonPickup* Pickup)
{
	Pickups.Remove(Pickup);
}

void UNeonWorldSubsystem::RegisterBuildingBox(const FBox& Box)
{
	BuildingBoxes.Add(Box);
}

void UNeonWorldSubsystem::RegisterCircleCollider(const FVector& Center, float Radius)
{
	FNeonCircleCollider Circle;
	Circle.Center = Center;
	Circle.Radius = Radius;
	CircleColliders.Add(Circle);
}

void UNeonWorldSubsystem::RegisterFacadeMID(UMaterialInstanceDynamic* MID)
{
	if (MID)
	{
		FacadeMIDs.Add(MID);
	}
}

void UNeonWorldSubsystem::RegisterStreetLight(APointLight* Light, UMaterialInstanceDynamic* LampMID)
{
	StreetLights.Add(Light);
	LampMIDs.Add(LampMID);
}

void UNeonWorldSubsystem::RegisterBeaconMID(UMaterialInstanceDynamic* MID)
{
	if (MID)
	{
		BeaconMIDs.AddUnique(MID);
	}
}

void UNeonWorldSubsystem::RegisterTrafficLight(UMaterialInstanceDynamic* RedMID,
	UMaterialInstanceDynamic* YellowMID, UMaterialInstanceDynamic* GreenMID, bool bNSGreen)
{
	FNeonTrafficLightRefs Refs;
	Refs.RedMID = RedMID;
	Refs.YellowMID = YellowMID;
	Refs.GreenMID = GreenMID;
	Refs.bNSGreen = bNSGreen;
	TrafficLights.Add(Refs);
}

int32 UNeonWorldSubsystem::GetWantedLevel() const
{
	if (WantedHeat <= 0.5f)
	{
		return 0;
	}
	return FMath::Clamp(FMath::CeilToInt(WantedHeat / 20.f), 0, 5);
}

float UNeonWorldSubsystem::GetWantedProgress() const
{
	if (WantedHeat <= 0.f)
	{
		return 0.f;
	}
	const float Band = FMath::Fmod(WantedHeat, 20.f);
	return FMath::Clamp(Band / 20.f, 0.f, 1.f);
}

void UNeonWorldSubsystem::AddCrime(float HeatAmount, const FVector& Location)
{
	WantedHeat = FMath::Clamp(WantedHeat + HeatAmount, 0.f, 100.f);
	CrimeTimer = 5.f;
	LastGunshotLocation = Location;
}

void UNeonWorldSubsystem::NotifyGunshot(const FVector& Location)
{
	GunshotTimer = 3.f;
	LastGunshotLocation = Location;
	// nearby peds flee in their own tick by reading GunshotTimer/Location
}

FVector UNeonWorldSubsystem::ResolveCollisions(const FVector& Pos, float Radius, FVector* OutNormal) const
{
	FVector Result = Pos;
	FVector StrongNormal = FVector::ZeroVector;
	float StrongPen = 0.f;

	for (const FBox& Box : BuildingBoxes)
	{
		const float ClosestX = FMath::Clamp(Result.X, Box.Min.X, Box.Max.X);
		const float ClosestY = FMath::Clamp(Result.Y, Box.Min.Y, Box.Max.Y);
		float DX = Result.X - ClosestX;
		float DY = Result.Y - ClosestY;
		const float DistSq = DX * DX + DY * DY;
		if (DistSq >= Radius * Radius)
		{
			continue;
		}
		FVector Normal;
		float Penetration;
		if (DistSq > 0.0001f)
		{
			const float Dist = FMath::Sqrt(DistSq);
			Normal = FVector(DX / Dist, DY / Dist, 0.f);
			Penetration = Radius - Dist;
		}
		else
		{
			// center inside the box: exit through the nearest face
			const float LeftDist = Result.X - Box.Min.X;
			const float RightDist = Box.Max.X - Result.X;
			const float BottomDist = Result.Y - Box.Min.Y;
			const float TopDist = Box.Max.Y - Result.Y;
			const float MinDist = FMath::Min4(LeftDist, RightDist, BottomDist, TopDist);
			if (MinDist == LeftDist) { Normal = FVector(-1.f, 0.f, 0.f); }
			else if (MinDist == RightDist) { Normal = FVector(1.f, 0.f, 0.f); }
			else if (MinDist == BottomDist) { Normal = FVector(0.f, -1.f, 0.f); }
			else { Normal = FVector(0.f, 1.f, 0.f); }
			Penetration = Radius + MinDist;
		}
		Result += Normal * Penetration;
		if (Penetration > StrongPen)
		{
			StrongPen = Penetration;
			StrongNormal = Normal;
		}
	}

	for (const FNeonCircleCollider& Circle : CircleColliders)
	{
		const float DX = Result.X - Circle.Center.X;
		const float DY = Result.Y - Circle.Center.Y;
		const float Combined = Radius + Circle.Radius;
		const float DistSq = DX * DX + DY * DY;
		if (DistSq >= Combined * Combined || DistSq < 0.0001f)
		{
			continue;
		}
		const float Dist = FMath::Sqrt(DistSq);
		const FVector Normal(DX / Dist, DY / Dist, 0.f);
		const float Penetration = Combined - Dist;
		Result += Normal * Penetration;
		if (Penetration > StrongPen)
		{
			StrongPen = Penetration;
			StrongNormal = Normal;
		}
	}

	if (OutNormal)
	{
		*OutNormal = StrongNormal;
	}
	return Result;
}

bool UNeonWorldSubsystem::TraceBuildings(const FVector& Origin, const FVector& Direction,
	float MaxDist, FVector& HitPoint) const
{
	float BestT = MaxDist;
	bool bHit = false;
	auto AxisValue = [](const FVector& V, int32 Axis) -> float
	{
		return Axis == 0 ? V.X : (Axis == 1 ? V.Y : V.Z);
	};

	for (const FBox& Box : BuildingBoxes)
	{
		float TMin = 0.f;
		float TMax = BestT;
		bool bMiss = false;
		for (int32 Axis = 0; Axis < 3 && !bMiss; ++Axis)
		{
			const float Org = AxisValue(Origin, Axis);
			const float Dir = AxisValue(Direction, Axis);
			const float Lo = AxisValue(Box.Min, Axis);
			const float Hi = AxisValue(Box.Max, Axis);
			if (FMath::IsNearlyZero(Dir))
			{
				if (Org < Lo || Org > Hi)
				{
					bMiss = true;
				}
			}
			else
			{
				float T1 = (Lo - Org) / Dir;
				float T2 = (Hi - Org) / Dir;
				if (T1 > T2)
				{
					Swap(T1, T2);
				}
				TMin = FMath::Max(TMin, T1);
				TMax = FMath::Min(TMax, T2);
				if (TMin > TMax)
				{
					bMiss = true;
				}
			}
		}
		if (!bMiss && TMin >= 0.f && TMin < BestT)
		{
			BestT = TMin;
			bHit = true;
		}
	}
	if (bHit)
	{
		HitPoint = Origin + Direction * BestT;
	}
	return bHit;
}

bool UNeonWorldSubsystem::IsPointBlocked(const FVector& Point, float Pad) const
{
	for (const FBox& Box : BuildingBoxes)
	{
		if (Point.X > Box.Min.X - Pad && Point.X < Box.Max.X + Pad &&
			Point.Y > Box.Min.Y - Pad && Point.Y < Box.Max.Y + Pad)
		{
			return true;
		}
	}
	for (const FNeonCircleCollider& Circle : CircleColliders)
	{
		if (FVector::Dist2D(Point, Circle.Center) < Circle.Radius + Pad)
		{
			return true;
		}
	}
	return false;
}
