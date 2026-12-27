#include "NeonPickup.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

ANeonPickup::ANeonPickup()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(NeonAssets::MeshCube);
	UStaticMesh* Cube = CubeFinder.Object;

	BoxMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	BoxMesh->SetupAttachment(Root);
	BoxMesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.30f));
	BoxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoxMesh->CastShadow = true;
	if (Cube)
	{
		BoxMesh->SetStaticMesh(Cube);
	}

	CrossAMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrossA"));
	CrossAMesh->SetupAttachment(Root);
	CrossAMesh->SetRelativeScale3D(FVector(0.62f, 0.20f, 0.10f));
	CrossAMesh->SetRelativeLocation(FVector(0.f, 0.f, 28.f));
	CrossAMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Cube)
	{
		CrossAMesh->SetStaticMesh(Cube);
	}

	CrossBMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrossB"));
	CrossBMesh->SetupAttachment(Root);
	CrossBMesh->SetRelativeScale3D(FVector(0.20f, 0.62f, 0.10f));
	CrossBMesh->SetRelativeLocation(FVector(0.f, 0.f, 28.f));
	CrossBMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Cube)
	{
		CrossBMesh->SetStaticMesh(Cube);
	}

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	GlowLight->SetupAttachment(Root);
	GlowLight->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	GlowLight->SetIntensity(0.f);
	GlowLight->SetAttenuationRadius(420.f);
	GlowLight->SetCastShadows(false);
	GlowLight->SetMobility(EComponentMobility::Movable);
}

void ANeonPickup::ConfigurePickup(EPickupKind InKind, int32 InAmount, float InRespawnTime)
{
	Kind = InKind;
	Amount = InAmount;
	RespawnTime = InRespawnTime;

	UMaterialInterface* Solid = UNeonLibrary::GetMaterial(NeonAssets::MatSolid);
	const bool bCash = (Kind == EPickupKind::Cash);
	UMaterialInstanceDynamic* BoxMID = UNeonLibrary::MakeTinted(this, Solid,
		bCash ? FLinearColor(0.08f, 0.75f, 0.25f) : FLinearColor(0.95f, 0.95f, 0.97f),
		0.45f, 0.f, bCash ? 0.7f : 0.25f);
	UMaterialInstanceDynamic* CrossMID = UNeonLibrary::MakeTinted(this, Solid,
		FLinearColor(0.9f, 0.08f, 0.1f), 0.45f, 0.f, 0.8f);
	if (BoxMID)
	{
		BoxMesh->SetMaterial(0, BoxMID);
	}
	if (CrossMID)
	{
		CrossAMesh->SetMaterial(0, CrossMID);
		CrossBMesh->SetMaterial(0, CrossMID);
	}
	if (GlowLight)
	{
		GlowLight->SetLightColor(bCash ? FLinearColor(0.3f, 1.f, 0.45f) : FLinearColor(1.f, 0.35f, 0.3f));
	}
	CrossAMesh->SetVisibility(!bCash);
	CrossBMesh->SetVisibility(!bCash);
}

void ANeonPickup::BeginPlay()
{
	Super::BeginPlay();
	BaseZ = GetActorLocation().Z;
	PhaseOffset = FMath::FRandRange(0.f, 6.28f);
	if (BoxMesh && !BoxMesh->GetMaterial(0))
	{
		ConfigurePickup(Kind, Amount, RespawnTime);
	}
	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->RegisterPickup(this);
	}
}

void ANeonPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->UnregisterPickup(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ANeonPickup::Collect()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	RespawnTimer = RespawnTime;
	SetActorHiddenInGame(true);
	if (GlowLight)
	{
		GlowLight->SetIntensity(0.f);
	}
}

void ANeonPickup::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);

	if (!bActive)
	{
		if (RespawnTimer < 10000.f)
		{
			RespawnTimer -= DeltaTime;
			if (RespawnTimer <= 0.f)
			{
				bActive = true;
				SetActorHiddenInGame(false);
			}
		}
		return;
	}

	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	FVector Loc = GetActorLocation();
	Loc.Z = BaseZ + 55.f + FMath::Sin(T * 2.2f + PhaseOffset) * 12.f;
	SetActorLocation(Loc);
	SetActorRotation(FRotator(0.f, T * 70.f + PhaseOffset * 20.f, 0.f));

	if (GlowLight)
	{
		const float Night = Sub ? Sub->NightFactor : 0.f;
		GlowLight->SetIntensity((2600.f + Night * 5200.f) * (0.8f + 0.2f * FMath::Sin(T * 4.f + PhaseOffset)));
	}
}
