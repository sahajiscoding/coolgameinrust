#pragma once

#include "CoreMinimal.h"
#include "NeonTypes.generated.h"

UENUM(BlueprintType)
enum class ENeonVehicleKind : uint8
{
	Parked,
	Traffic,
	Police
};

UENUM(BlueprintType)
enum class EPickupKind : uint8
{
	Cash,
	Health
};

UENUM(BlueprintType)
enum class EGamePhase : uint8
{
	MainMenu,
	Playing,
	Paused,
	Wasted,
	Busted
};

UENUM(BlueprintType)
enum class EMissionStage : uint8
{
	None,
	Pickup,
	Deliver,
	Race
};

USTRUCT(BlueprintType)
struct NEONVELOCITY_API FNeonMissionInfo
{
	GENERATED_BODY()

	bool bActive = false;
	EMissionStage Stage = EMissionStage::None;
	FVector Target = FVector::ZeroVector;
	float TimeRemaining = 0.f;
	float InitialTime = 0.f;
	bool bHasTimer = false;
	int32 Reward = 0;
	FString Title;
	FString Hint;
};

USTRUCT(BlueprintType)
struct NEONVELOCITY_API FNeonCircleCollider
{
	GENERATED_BODY()

	FVector Center = FVector::ZeroVector;
	float Radius = 0.f;
};

USTRUCT()
struct FNeonTrafficLightRefs
{
	GENERATED_BODY()

	UMaterialInstanceDynamic* RedMID = nullptr;
	UMaterialInstanceDynamic* YellowMID = nullptr;
	UMaterialInstanceDynamic* GreenMID = nullptr;
	bool bNSGreen = true;
};

/** Shared city layout constants + math helpers (all units are Unreal cm). */
namespace NeonCity
{
	inline constexpr float RoadWidth = 1400.f;    // 14 m carriageway
	inline constexpr float BlockSize = 9000.f;    // 90 m city block
	inline constexpr float Pitch = RoadWidth + BlockSize;
	inline constexpr int32 BlocksX = 5;
	inline constexpr int32 BlocksY = 5;
	inline constexpr int32 RoadsX = BlocksX + 1;
	inline constexpr int32 RoadsY = BlocksY + 1;
	inline constexpr float CityHalfExtent = 26700.f;

	inline float RoadCenterX(int32 Index) { return (float(Index) - 2.5f) * Pitch; }
	inline float RoadCenterY(int32 Index) { return (float(Index) - 2.5f) * Pitch; }

	inline FVector Intersection(int32 IX, int32 IY)
	{
		return FVector(RoadCenterX(IX), RoadCenterY(IY), 0.f);
	}

	inline void NearestIntersection(const FVector& Pos, int32& OutIX, int32& OutIY)
	{
		OutIX = FMath::Clamp(FMath::RoundToInt(Pos.X / Pitch + 2.5f), 0, RoadsX - 1);
		OutIY = FMath::Clamp(FMath::RoundToInt(Pos.Y / Pitch + 2.5f), 0, RoadsY - 1);
	}

	inline FVector BlockCenter(int32 BX, int32 BY)
	{
		return FVector(RoadCenterX(BX) + RoadWidth * 0.5f + BlockSize * 0.5f,
					   RoadCenterY(BY) + RoadWidth * 0.5f + BlockSize * 0.5f, 0.f);
	}

	inline FVector ClampToCity(const FVector& Pos, float Margin)
	{
		FVector Result = Pos;
		Result.X = FMath::Clamp(Result.X, -CityHalfExtent + Margin, CityHalfExtent - Margin);
		Result.Y = FMath::Clamp(Result.Y, -CityHalfExtent + Margin, CityHalfExtent - Margin);
		return Result;
	}

	inline FVector RandomRoadPoint(FRandomStream& Stream, const FVector& From, float MinDist, float MaxDist)
	{
		FVector Best = Intersection(BlocksX / 2, BlocksY / 2);
		float BestScore = TNumericLimits<float>::Max();
		for (int32 Attempt = 0; Attempt < 48; ++Attempt)
		{
			const int32 IX = Stream.RandRange(0, RoadsX - 1);
			const int32 IY = Stream.RandRange(0, RoadsY - 1);
			FVector Pt = Intersection(IX, IY);
			// walk a random distance along one of the four road arms
			const int32 Dir = Stream.RandRange(0, 3);
			const float Along = Stream.FRandRange(0.f, Pitch * 0.85f);
			const float Lane = (Stream.FRandRange(0.f, 1.f) - 0.5f) * RoadWidth * 0.75f;
			switch (Dir)
			{
			case 0: Pt.X += Along; Pt.Y += Lane; break;
			case 1: Pt.X -= Along; Pt.Y += Lane; break;
			case 2: Pt.Y += Along; Pt.X += Lane; break;
			default: Pt.Y -= Along; Pt.X += Lane; break;
			}
			Pt = ClampToCity(Pt, 400.f);
			Pt.Z = 0.f;
			const float Dist = FVector::Dist2D(From, Pt);
			if (Dist >= MinDist && Dist <= MaxDist)
			{
				return Pt;
			}
			const float Score = FMath::Abs(Dist - (MinDist + MaxDist) * 0.5f);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = Pt;
			}
		}
		return Best;
	}

	inline FVector RandomSidewalkPoint(FRandomStream& Stream)
	{
		const int32 IX = Stream.RandRange(0, RoadsX - 1);
		const int32 IY = Stream.RandRange(0, RoadsY - 1);
		FVector Pt = Intersection(IX, IY);
		const float Off = RoadWidth * 0.5f + 220.f;
		Pt.X += (Stream.FRandRange(0.f, 1.f) < 0.5f ? -Off : Off);
		Pt.Y += (Stream.FRandRange(0.f, 1.f) < 0.5f ? -Off : Off);
		return ClampToCity(Pt, 300.f);
	}
}

namespace NeonMath
{
	inline FVector HeadingFromYaw(float YawDeg)
	{
		const float Rad = FMath::DegreesToRadians(YawDeg);
		return FVector(FMath::Cos(Rad), FMath::Sin(Rad), 0.f);
	}

	inline FVector RightFromHeading(const FVector& Heading)
	{
		return FVector(-Heading.Y, Heading.X, 0.f);
	}

	inline float YawTo(const FVector& From, const FVector& To)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(To.Y - From.Y, To.X - From.X));
	}

	inline float TurnTowardsDeg(float Current, float Target, float MaxStep)
	{
		const float Diff = FMath::UnwindDegrees(Target - Current);
		return Current + FMath::Clamp(Diff, -MaxStep, MaxStep);
	}

	inline float AngleDiffDeg(float A, float B)
	{
		return FMath::UnwindDegrees(A - B);
	}
}

namespace NeonAssets
{
	inline const TCHAR* MeshCube = TEXT("/Engine/BasicShapes/Cube.Cube");
	inline const TCHAR* MeshCylinder = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	inline const TCHAR* MeshSphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	inline const TCHAR* MeshPlane = TEXT("/Engine/BasicShapes/Plane.Plane");
	inline const TCHAR* MeshCone = TEXT("/Engine/BasicShapes/Cone.Cone");

	inline const TCHAR* MatSolid = TEXT("/Game/Materials/M_Solid.M_Solid");
	inline const TCHAR* MatRoad = TEXT("/Game/Materials/M_Road.M_Road");
	inline const TCHAR* MatAsphalt = TEXT("/Game/Materials/M_Asphalt.M_Asphalt");
	inline const TCHAR* MatConcrete = TEXT("/Game/Materials/M_Concrete.M_Concrete");
	inline const TCHAR* MatGrass = TEXT("/Game/Materials/M_Grass.M_Grass");
	inline const TCHAR* MatRoof = TEXT("/Game/Materials/M_Roof.M_Roof");
	inline const TCHAR* MatFacadeA = TEXT("/Game/Materials/M_FacadeA.M_FacadeA");
	inline const TCHAR* MatFacadeB = TEXT("/Game/Materials/M_FacadeB.M_FacadeB");
	inline const TCHAR* MatFacadeC = TEXT("/Game/Materials/M_FacadeC.M_FacadeC");
	inline const TCHAR* MatFacadeD = TEXT("/Game/Materials/M_FacadeD.M_FacadeD");

	inline const TCHAR* TexMinimap = TEXT("/Game/Textures/T_Minimap.T_Minimap");
	inline const TCHAR* TexDot = TEXT("/Game/Textures/T_Dot.T_Dot");
	inline const TCHAR* TexArrow = TEXT("/Game/Textures/T_Arrow.T_Arrow");

	inline const TCHAR* SndGunshot = TEXT("/Game/Audio/S_Gunshot.S_Gunshot");
	inline const TCHAR* SndCash = TEXT("/Game/Audio/S_Cash.S_Cash");
	inline const TCHAR* SndPickup = TEXT("/Game/Audio/S_Pickup.S_Pickup");
	inline const TCHAR* SndCrash = TEXT("/Game/Audio/S_Crash.S_Crash");
	inline const TCHAR* SndSiren = TEXT("/Game/Audio/S_Siren.S_Siren");
	inline const TCHAR* SndEngine = TEXT("/Game/Audio/S_Engine.S_Engine");
	inline const TCHAR* SndHorn = TEXT("/Game/Audio/S_Horn.S_Horn");
	inline const TCHAR* SndMissionComplete = TEXT("/Game/Audio/S_MissionComplete.S_MissionComplete");
}

inline const TCHAR* GetFacadeMaterialPath(int32 Index)
{
	switch (FMath::Abs(Index) % 4)
	{
	case 0: return NeonAssets::MatFacadeA;
	case 1: return NeonAssets::MatFacadeB;
	case 2: return NeonAssets::MatFacadeC;
	default: return NeonAssets::MatFacadeD;
	}
}
