#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"

UStaticMesh* UNeonLibrary::GetBasicMesh(const TCHAR* Path)
{
	return LoadObject<UStaticMesh>(nullptr, Path);
}

UMaterialInterface* UNeonLibrary::GetMaterial(const TCHAR* Path)
{
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, Path);
	if (!Mat)
	{
		Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
	}
	return Mat;
}

UTexture2D* UNeonLibrary::GetTexture(const TCHAR* Path)
{
	return LoadObject<UTexture2D>(nullptr, Path);
}

USoundBase* UNeonLibrary::GetSound(const TCHAR* Path)
{
	return LoadObject<USoundBase>(nullptr, Path);
}

UMaterialInstanceDynamic* UNeonLibrary::MakeTinted(UObject* Outer, UMaterialInterface* Parent,
	const FLinearColor& Tint, float Roughness, float Metallic, float EmissiveIntensity)
{
	if (!Parent)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Parent, Outer);
	if (MID)
	{
		MID->SetVectorParameterValue(FName(TEXT("Tint")), Tint);
		MID->SetScalarParameterValue(FName(TEXT("Roughness")), Roughness);
		MID->SetScalarParameterValue(FName(TEXT("Metallic")), Metallic);
		MID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), EmissiveIntensity);
	}
	return MID;
}

UNeonWorldSubsystem* UNeonLibrary::GetNeonSubsystem(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
}

float UNeonLibrary::GetNightFactor(const UObject* WorldContext)
{
	UNeonWorldSubsystem* Sub = GetNeonSubsystem(WorldContext);
	return Sub ? Sub->NightFactor : 0.f;
}

void UNeonLibrary::PlaySoundAt(const UObject* WorldContext, const TCHAR* Path,
	const FVector& Location, float Volume, float Pitch)
{
	USoundBase* Sound = GetSound(Path);
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, Pitch);
	}
}
