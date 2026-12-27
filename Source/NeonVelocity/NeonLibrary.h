#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NeonLibrary.generated.h"

class UNeonWorldSubsystem;

/**
 * Small helpers for loading engine/generated assets and creating tinted
 * material instances at runtime. Every lookup is null-safe: if the editor
 * generation step has not been run yet, engine fallback assets are used so
 * the project still opens and pies without errors.
 */
UCLASS()
class NEONVELOCITY_API UNeonLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static UStaticMesh* GetBasicMesh(const TCHAR* Path);
	static UMaterialInterface* GetMaterial(const TCHAR* Path);
	static UTexture2D* GetTexture(const TCHAR* Path);
	static USoundBase* GetSound(const TCHAR* Path);

	static UMaterialInstanceDynamic* MakeTinted(UObject* Outer, UMaterialInterface* Parent,
		const FLinearColor& Tint, float Roughness = 0.55f, float Metallic = 0.0f,
		float EmissiveIntensity = 0.0f);

	static UNeonWorldSubsystem* GetNeonSubsystem(const UObject* WorldContext);
	static float GetNightFactor(const UObject* WorldContext);

	static void PlaySoundAt(const UObject* WorldContext, const TCHAR* Path,
		const FVector& Location, float Volume = 1.f, float Pitch = 1.f);
};
