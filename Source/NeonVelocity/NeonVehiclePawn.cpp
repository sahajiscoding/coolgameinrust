#include "NeonVehiclePawn.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "NeonCityDirector.h"
#include "NeonPedestrian.h"
#include "NeonPlayerController.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace
{
	float MoveTowardFloat(float Current, float Target, float MaxDelta)
	{
		if (Current < Target)
		{
			return FMath::Min(Current + MaxDelta, Target);
		}
		return FMath::Max(Current - MaxDelta, Target);
	}

	UStaticMeshComponent* MakeCarPart(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh,
		const FVector& RelativeLocation, const FVector& SizeCm, FName Name,
		const FRotator& RelativeRotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Comp = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetRelativeLocation(RelativeLocation);
		Comp->SetRelativeRotation(RelativeRotation);
		if (Mesh)
		{
			Comp->SetStaticMesh(Mesh);
		}
		Comp->SetRelativeScale3D(FVector(SizeCm.X / 100.f, SizeCm.Y / 100.f, SizeCm.Z / 100.f));
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->CastShadow = true;
		return Comp;
	}
}

ANeonVehiclePawn::ANeonVehiclePawn()
{
	PrimaryActorTick.bCanEverTick = true;

	VehicleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VehicleRoot"));
	SetRootComponent(VehicleRoot);
	VehicleRoot->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(NeonAssets::MeshCube);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(NeonAssets::MeshSphere);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(NeonAssets::MeshCylinder);
	UStaticMesh* Cube = CubeFinder.Object;
	UStaticMesh* Sphere = SphereFinder.Object;
	UStaticMesh* Cylinder = CylinderFinder.Object;

	BodyMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(0.f, 0.f, 78.f), FVector(440.f, 195.f, 62.f), TEXT("Body"));
	ChassisMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(0.f, 0.f, 44.f), FVector(450.f, 200.f, 30.f), TEXT("Chassis"));
	HoodMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(158.f, 0.f, 104.f), FVector(150.f, 178.f, 26.f), TEXT("Hood"));
	CabinMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-18.f, 0.f, 138.f), FVector(232.f, 176.f, 58.f), TEXT("CabinGlass"));
	RoofMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-22.f, 0.f, 170.f), FVector(176.f, 162.f, 12.f), TEXT("Roof"));

	const FRotator WheelRotation(0.f, 0.f, 90.f);
	WheelFL = MakeCarPart(this, VehicleRoot, Cylinder, FVector(152.f, 97.f, WheelRadius), FVector(76.f, 76.f, 32.f), TEXT("WheelFL"), WheelRotation);
	WheelFR = MakeCarPart(this, VehicleRoot, Cylinder, FVector(152.f, -97.f, WheelRadius), FVector(76.f, 76.f, 32.f), TEXT("WheelFR"), WheelRotation);
	WheelRL = MakeCarPart(this, VehicleRoot, Cylinder, FVector(-152.f, 97.f, WheelRadius), FVector(76.f, 76.f, 32.f), TEXT("WheelRL"), WheelRotation);
	WheelRR = MakeCarPart(this, VehicleRoot, Cylinder, FVector(-152.f, -97.f, WheelRadius), FVector(76.f, 76.f, 32.f), TEXT("WheelRR"), WheelRotation);

	HeadlightLMesh = MakeCarPart(this, VehicleRoot, Sphere, FVector(221.f, 62.f, 84.f), FVector(20.f, 30.f, 24.f), TEXT("HeadlightL"));
	HeadlightRMesh = MakeCarPart(this, VehicleRoot, Sphere, FVector(221.f, -62.f, 84.f), FVector(20.f, 30.f, 24.f), TEXT("HeadlightR"));
	TaillightLMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-222.f, 62.f, 86.f), FVector(10.f, 38.f, 16.f), TEXT("TaillightL"));
	TaillightRMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-222.f, -62.f, 86.f), FVector(10.f, 38.f, 16.f), TEXT("TaillightR"));

	PoliceStripeLMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-10.f, 100.f, 80.f), FVector(320.f, 5.f, 30.f), TEXT("PoliceStripeL"));
	PoliceStripeRMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-10.f, -100.f, 80.f), FVector(320.f, 5.f, 30.f), TEXT("PoliceStripeR"));

	LightBarMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-20.f, 0.f, 180.f), FVector(42.f, 124.f, 10.f), TEXT("LightBarBase"));
	LightBarRedMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-20.f, 34.f, 190.f), FVector(36.f, 52.f, 20.f), TEXT("LightBarRed"));
	LightBarBlueMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-20.f, -34.f, 190.f), FVector(36.f, 52.f, 20.f), TEXT("LightBarBlue"));
	TaxiSignMesh = MakeCarPart(this, VehicleRoot, Cube, FVector(-22.f, 0.f, 190.f), FVector(74.f, 26.f, 24.f), TEXT("TaxiSign"));

	// side mirrors
	MakeCarPart(this, VehicleRoot, Cube, FVector(96.f, 108.f, 132.f), FVector(12.f, 26.f, 14.f), TEXT("MirrorL"));
	MakeCarPart(this, VehicleRoot, Cube, FVector(96.f, -108.f, 132.f), FVector(12.f, 26.f, 14.f), TEXT("MirrorR"));

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(VehicleRoot);
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	CameraArm->TargetArmLength = 1020.f;
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 6.f;
	CameraArm->CameraLagMaxDistance = 350.f;
	CameraArm->SetMobility(EComponentMobility::Movable);

	VehicleCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("VehicleCamera"));
	VehicleCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	VehicleCamera->FieldOfView = 74.f;

	HeadlightBeam = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeadlightBeam"));
	HeadlightBeam->SetupAttachment(VehicleRoot);
	HeadlightBeam->SetRelativeLocation(FVector(330.f, 0.f, 80.f));
	HeadlightBeam->SetIntensity(0.f);
	HeadlightBeam->SetAttenuationRadius(1700.f);
	HeadlightBeam->SetLightColor(FLinearColor(1.f, 0.92f, 0.75f));
	HeadlightBeam->SetCastShadows(false);
	HeadlightBeam->SetMobility(EComponentMobility::Movable);

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(VehicleRoot);
	EngineAudio->bAutoActivate = false;
	EngineAudio->SetVolumeMultiplier(0.f);

	SirenAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("SirenAudio"));
	SirenAudio->SetupAttachment(VehicleRoot);
	SirenAudio->bAutoActivate = false;
	SirenAudio->SetVolumeMultiplier(0.f);
}

void ANeonVehiclePawn::ConfigureVehicle(ENeonVehicleKind Kind, const FLinearColor& Paint,
	float ScaleFactor, bool bTaxiStyle)
{
	VehicleKind = Kind;
	VehicleScale = FMath::Clamp(ScaleFactor, 0.7f, 1.5f);
	bIsTaxi = bTaxiStyle;
	bConfigured = true;
	EffectivePaint = (Kind == ENeonVehicleKind::Police)
		? FLinearColor(0.94f, 0.94f, 0.96f)
		: Paint;

	if (VehicleRoot)
	{
		VehicleRoot->SetRelativeScale3D(FVector(VehicleScale));
	}

	UMaterialInterface* Solid = UNeonLibrary::GetMaterial(NeonAssets::MatSolid);
	BodyMID = UNeonLibrary::MakeTinted(this, Solid, EffectivePaint, 0.32f, 0.65f, 0.f);
	UMaterialInstanceDynamic* DarkMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(0.05f, 0.05f, 0.06f), 0.9f, 0.1f, 0.f);
	UMaterialInstanceDynamic* GlassMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(0.04f, 0.08f, 0.13f), 0.12f, 0.9f, 0.f);
	HeadlightMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.95f, 0.8f), 0.4f, 0.f, 0.5f);
	TaillightMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(0.85f, 0.05f, 0.06f), 0.4f, 0.f, 0.9f);
	LightBarRedMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.05f, 0.08f), 0.3f, 0.f, 0.2f);
	LightBarBlueMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(0.1f, 0.25f, 1.f), 0.3f, 0.f, 0.2f);
	UMaterialInstanceDynamic* StripeMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(0.08f, 0.08f, 0.1f), 0.5f, 0.2f, 0.f);
	UMaterialInstanceDynamic* TaxiMID = UNeonLibrary::MakeTinted(this, Solid, FLinearColor(1.f, 0.85f, 0.35f), 0.5f, 0.f, 1.6f);

	auto Assign = [](UStaticMeshComponent* Comp, UMaterialInstanceDynamic* MID)
	{
		if (Comp && MID)
		{
			Comp->SetMaterial(0, MID);
		}
	};
	Assign(BodyMesh, BodyMID);
	Assign(HoodMesh, BodyMID);
	Assign(RoofMesh, BodyMID);
	Assign(ChassisMesh, DarkMID);
	Assign(CabinMesh, GlassMID);
	Assign(WheelFL, DarkMID);
	Assign(WheelFR, DarkMID);
	Assign(WheelRL, DarkMID);
	Assign(WheelRR, DarkMID);
	Assign(HeadlightLMesh, HeadlightMID);
	Assign(HeadlightRMesh, HeadlightMID);
	Assign(TaillightLMesh, TaillightMID);
	Assign(TaillightRMesh, TaillightMID);
	Assign(PoliceStripeLMesh, StripeMID);
	Assign(PoliceStripeRMesh, StripeMID);
	Assign(LightBarMesh, DarkMID);
	Assign(LightBarRedMesh, LightBarRedMID);
	Assign(LightBarBlueMesh, LightBarBlueMID);
	Assign(TaxiSignMesh, TaxiMID);

	const bool bPolice = (Kind == ENeonVehicleKind::Police);
	if (PoliceStripeLMesh) { PoliceStripeLMesh->SetVisibility(bPolice); }
	if (PoliceStripeRMesh) { PoliceStripeRMesh->SetVisibility(bPolice); }
	if (LightBarMesh) { LightBarMesh->SetVisibility(bPolice); }
	if (LightBarRedMesh) { LightBarRedMesh->SetVisibility(bPolice); }
	if (LightBarBlueMesh) { LightBarBlueMesh->SetVisibility(bPolice); }
	if (TaxiSignMesh) { TaxiSignMesh->SetVisibility(bIsTaxi && !bPolice); }

	SetDamageTint();
}

void ANeonVehiclePawn::SetDamageTint()
{
	if (BodyMID)
	{
		const float Factor = FMath::Lerp(0.32f, 1.f, FMath::Clamp(Health / 100.f, 0.f, 1.f));
		BodyMID->SetVectorParameterValue(FName(TEXT("Tint")), EffectivePaint * Factor);
	}
}

void ANeonVehiclePawn::BeginPlay()
{
	Super::BeginPlay();
	if (!bConfigured)
	{
		ConfigureVehicle(ENeonVehicleKind::Parked, PaintColor, 1.f, false);
	}
	if (VehicleKind == ENeonVehicleKind::Traffic)
	{
		CruiseSpeed = FMath::RandRange(1150.f, 1700.f);
		InitTrafficNodes();
	}
	SirenPhaseOffset = FMath::FRandRange(0.f, 1.f);
	LastTickLocation = GetActorLocation();

	if (EngineAudio)
	{
		EngineAudio->SetSound(UNeonLibrary::GetSound(NeonAssets::SndEngine));
	}
	if (SirenAudio)
	{
		SirenAudio->SetSound(UNeonLibrary::GetSound(NeonAssets::SndSiren));
		SirenAudio->bLoop = true;
		if (VehicleKind == ENeonVehicleKind::Police && UNeonLibrary::GetSound(NeonAssets::SndSiren))
		{
			SirenAudio->Play();
		}
	}

	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->RegisterVehicle(this);
	}
}

void ANeonVehiclePawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->UnregisterVehicle(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ANeonVehiclePawn::SetPlayerDriven(bool bDriven)
{
	bPlayerDriven = bDriven;
	if (EngineAudio && UNeonLibrary::GetSound(NeonAssets::SndEngine))
	{
		if (bDriven)
		{
			EngineAudio->Play();
		}
		else
		{
			EngineAudio->Stop();
		}
	}
	if (!bDriven && VehicleKind == ENeonVehicleKind::Traffic)
	{
		// driver got out: the car is abandoned where it stopped
		VehicleKind = ENeonVehicleKind::Parked;
	}
}

void ANeonVehiclePawn::ApplyImpulse(const FVector& ImpulseCmS)
{
	Velocity += ImpulseCmS;
	if (VehicleKind == ENeonVehicleKind::Traffic && !bPlayerDriven)
	{
		ForwardSpeed = FVector::DotProduct(Velocity, NeonMath::HeadingFromYaw(GetActorRotation().Yaw));
	}
}

void ANeonVehiclePawn::RepairVehicle()
{
	Health = 100.f;
	SetDamageTint();
}

void ANeonVehiclePawn::ApplyImpactDamage(float Amount, const FVector& HitLocation)
{
	if (Amount <= 0.f || Health <= 0.f)
	{
		return;
	}
	Health = FMath::Clamp(Health - Amount, 0.f, 100.f);
	SetDamageTint();

	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (Sub && Sub->Director)
	{
		Sub->Director->SpawnImpactSparks(HitLocation, Amount);
	}
	if (bPlayerDriven)
	{
		UNeonLibrary::PlaySoundAt(this, NeonAssets::SndCrash, GetActorLocation(), 0.9f, 1.f);
		if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetController()))
		{
			PC->NotifyCrash(Amount);
		}
	}
	else if (Sub && Sub->PlayerPawn)
	{
		const float Dist = FVector::Dist(GetActorLocation(), Sub->PlayerPawn->GetActorLocation());
		if (Dist < 1800.f)
		{
			UNeonLibrary::PlaySoundAt(this, NeonAssets::SndCrash, GetActorLocation(),
				FMath::Clamp(1.f - Dist / 1800.f, 0.f, 1.f) * 0.7f, 1.f);
		}
	}
}

void ANeonVehiclePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!PlayerInputComponent)
	{
		return;
	}
	PlayerInputComponent->BindAxis(TEXT("VehicleThrottle"), [this](float Value) { InputThrottle = Value; });
	PlayerInputComponent->BindAxis(TEXT("VehicleSteer"), [this](float Value) { InputSteer = Value; });
	PlayerInputComponent->BindAction(TEXT("Handbrake"), IE_Pressed, this, &ANeonVehiclePawn::OnHandbrakePressed);
	PlayerInputComponent->BindAction(TEXT("Handbrake"), IE_Released, this, &ANeonVehiclePawn::OnHandbrakeReleased);
	PlayerInputComponent->BindAction(TEXT("EnterExit"), IE_Pressed, this, &ANeonVehiclePawn::OnEnterExitPressed);
	PlayerInputComponent->BindAction(TEXT("Horn"), IE_Pressed, this, &ANeonVehiclePawn::OnHornPressed);
	PlayerInputComponent->BindAxis(TEXT("Turn"), &APawn::AddControllerYawInput);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), &APawn::AddControllerPitchInput);
}

void ANeonVehiclePawn::OnHandbrakePressed() { SetHandbrake(true); }
void ANeonVehiclePawn::OnHandbrakeReleased() { SetHandbrake(false); }

void ANeonVehiclePawn::OnEnterExitPressed()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetController()))
	{
		PC->RequestToggleVehicleInteraction();
	}
}

void ANeonVehiclePawn::OnHornPressed()
{
	if (bPlayerDriven)
	{
		UNeonLibrary::PlaySoundAt(this, NeonAssets::SndHorn, GetActorLocation(), 0.8f, 1.f);
	}
}

void ANeonVehiclePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (DeltaTime <= 0.f)
	{
		return;
	}
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || Sub->Phase == EGamePhase::Paused || Sub->Phase == EGamePhase::Wasted || Sub->Phase == EGamePhase::Busted)
	{
		if (EngineAudio) { EngineAudio->SetVolumeMultiplier(0.f); }
		if (SirenAudio) { SirenAudio->SetVolumeMultiplier(0.f); }
		return;
	}

	if (bPlayerDriven)
	{
		UpdatePlayerDriving(DeltaTime);
	}
	else if (VehicleKind == ENeonVehicleKind::Traffic || VehicleKind == ENeonVehicleKind::Police)
	{
		UpdateAI(DeltaTime);
	}
	else
	{
		UpdateParked(DeltaTime);
	}

	UpdateWheelsAndLights(DeltaTime);
	LastTickLocation = GetActorLocation();
}

void ANeonVehiclePawn::UpdatePlayerDriving(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || Sub->Phase != EGamePhase::Playing)
	{
		InputThrottle = 0.f;
		InputSteer = 0.f;
	}

	float Yaw = GetActorRotation().Yaw;
	FVector Forward = NeonMath::HeadingFromYaw(Yaw);
	FVector Right = NeonMath::RightFromHeading(Forward);

	float FSpeed = FVector::DotProduct(Velocity, Forward);
	float Lateral = FVector::DotProduct(Velocity, Right);
	const float OldFSpeed = FSpeed;

	const float HealthFactor = Health <= 0.f ? 0.f : (Health < 25.f ? 0.45f : 1.f);
	const float MaxF = MaxSpeed * HealthFactor;
	const float MaxRev = -950.f;
	const float BrakePower = 3200.f;

	if (InputThrottle > 0.05f)
	{
		const float Rate = (FSpeed < 0.f)
			? BrakePower
			: Acceleration * (1.f - 0.7f * FMath::Clamp(FSpeed / FMath::Max(MaxF, 1.f), 0.f, 1.f));
		FSpeed += InputThrottle * Rate * DeltaTime;
		FSpeed = FMath::Min(FSpeed, MaxF);
	}
	else if (InputThrottle < -0.05f)
	{
		const float Rate = (FSpeed > 20.f)
			? BrakePower
			: 1600.f * (1.f - 0.6f * FMath::Clamp(FMath::Abs(FSpeed) / 950.f, 0.f, 1.f));
		FSpeed += InputThrottle * Rate * DeltaTime;
		FSpeed = FMath::Max(FSpeed, MaxRev);
	}
	else
	{
		const float Coast = bHandbrakeHeld ? 900.f : 420.f;
		FSpeed -= FMath::Sign(FSpeed) * FMath::Min(FMath::Abs(FSpeed), Coast * DeltaTime);
	}
	if (bHandbrakeHeld && InputThrottle >= 0.f)
	{
		FSpeed -= FMath::Sign(FSpeed) * FMath::Min(FMath::Abs(FSpeed), 650.f * DeltaTime);
	}

	// steering: VehicleSteer axis is +1 for A (left), -1 for D (right)
	const float SpeedAbs = FMath::Abs(FSpeed);
	const float Authority = FMath::Clamp(SpeedAbs / 650.f, 0.f, 1.f) *
		(1.f - 0.35f * FMath::Clamp(SpeedAbs / FMath::Max(MaxF, 1.f), 0.f, 1.f));
	float YawRate = -InputSteer * 98.f * Authority;
	if (bHandbrakeHeld)
	{
		YawRate *= 1.55f;
	}
	if (FSpeed < -10.f)
	{
		YawRate = -YawRate;
	}
	Yaw += YawRate * DeltaTime;

	Forward = NeonMath::HeadingFromYaw(Yaw);
	Right = NeonMath::RightFromHeading(Forward);
	const float Grip = bHandbrakeHeld ? 0.9f : 7.f;
	Lateral *= FMath::Exp(-Grip * DeltaTime);

	Velocity = Forward * FSpeed + Right * Lateral;
	ForwardSpeed = FSpeed;

	const float LongAccel = DeltaTime > 0.f ? (FSpeed - OldFSpeed) / DeltaTime : 0.f;
	const float PitchVis = FMath::Clamp(LongAccel * 0.0016f, -4.f, 5.f);
	const float RollVis = FMath::Clamp(-InputSteer * SpeedAbs * 0.0012f, -5.f, 5.f);
	SetActorRotation(FRotator(PitchVis, Yaw, RollVis * (FSpeed < 0.f ? -1.f : 1.f)));

	MoveAndCollide(DeltaTime);

	if (EngineAudio)
	{
		EngineAudio->SetVolumeMultiplier(0.30f + FMath::Abs(InputThrottle) * 0.35f);
		EngineAudio->PitchMultiplier = 0.65f + (SpeedAbs / FMath::Max(MaxSpeed, 1.f)) * 1.15f;
	}
	if (VehicleCamera)
	{
		VehicleCamera->FieldOfView = 72.f + FMath::Clamp(SpeedAbs / MaxSpeed, 0.f, 1.f) * 12.f;
	}
}

// ------------------------------------------------------------------ AI logic
void ANeonVehiclePawn::InitTrafficNodes()
{
	int32 IX = 0, IY = 0;
	NeonCity::NearestIntersection(GetActorLocation(), IX, IY);
	PrevNodeX = IX;
	PrevNodeY = IY;
	CurrentNodeX = IX;
	CurrentNodeY = IY;
	ChooseNextNode();
	bNodesInitialized = true;
}

void ANeonVehiclePawn::ChooseNextNode()
{
	// candidate neighbour nodes inside the road grid, preferring not to U-turn
	struct DirOption { int32 DX; int32 DY; };
	const DirOption Dirs[4] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1} };
	int32 BestX = CurrentNodeX;
	int32 BestY = CurrentNodeY;
	float BestScore = -1.f;
	for (const DirOption& D : Dirs)
	{
		const int32 NX = CurrentNodeX + D.DX;
		const int32 NY = CurrentNodeY + D.DY;
		if (NX < 0 || NY < 0 || NX >= NeonCity::RoadsX || NY >= NeonCity::RoadsY)
		{
			continue;
		}
		float Score = FMath::FRandRange(0.f, 0.6f);
		if (NX == PrevNodeX && NY == PrevNodeY)
		{
			Score -= 2.f; // discourage reversing
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			BestX = NX;
			BestY = NY;
		}
	}
	PrevNodeX = CurrentNodeX;
	PrevNodeY = CurrentNodeY;
	CurrentNodeX = BestX;
	CurrentNodeY = BestY;
}

FVector ANeonVehiclePawn::CurrentWaypoint() const
{
	FVector Node = NeonCity::Intersection(CurrentNodeX, CurrentNodeY);
	FVector Dir = Node - NeonCity::Intersection(PrevNodeX, PrevNodeY);
	if (Dir.Size2D() < 1.f)
	{
		Dir = GetActorForwardVector();
	}
	Dir = Dir.GetSafeNormal2D();
	const FVector Right = NeonMath::RightFromHeading(Dir);
	return Node + Right * (NeonCity::RoadWidth * 0.27f);
}

void ANeonVehiclePawn::UpdateAI(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub)
	{
		return;
	}
	const bool bPolice = (VehicleKind == ENeonVehicleKind::Police);
	float Yaw = GetActorRotation().Yaw;
	float DesiredYaw = Yaw;
	float TargetSpeed = 0.f;
	float TurnRate = 105.f;

	if (bPolice && Sub->Phase == EGamePhase::Playing && Sub->PlayerPawn && Sub->GetWantedLevel() > 0)
	{
		APawn* TargetPawn = Sub->PlayerPawn;
		FVector TargetPos = TargetPawn->GetActorLocation();
		FVector TargetVel = TargetPawn->GetVelocity();
		if (ANeonVehiclePawn* TargetVehicle = Cast<ANeonVehiclePawn>(TargetPawn))
		{
			TargetVel = TargetVehicle->GetVehicleVelocity();
		}
		TargetPos += TargetVel * 0.30f;
		DesiredYaw = NeonMath::YawTo(GetActorLocation(), TargetPos);
		const float Dist = FVector::Dist2D(GetActorLocation(), TargetPawn->GetActorLocation());
		const bool bPlayerOnFoot = (Sub->PlayerCharacter && TargetPawn == (APawn*)Sub->PlayerCharacter);
		if (Dist > 900.f)
		{
			TargetSpeed = 3900.f + GetWantedLevelSafe(Sub) * 120.f;
		}
		else if (Dist > 260.f)
		{
			TargetSpeed = 3450.f;
		}
		else if (bPlayerOnFoot)
		{
			TargetSpeed = Dist > 130.f ? 1500.f : 450.f;
		}
		else
		{
			TargetSpeed = Dist > 190.f ? 2600.f : 1350.f;
		}
		TurnRate = 118.f;
	}
	else
	{
		// traffic follows the road grid (also police patrol during menus)
		if (Health <= 0.f)
		{
			TargetSpeed = 0.f;
		}
		else
		{
			const FVector Waypoint = CurrentWaypoint();
			if (FVector::Dist2D(GetActorLocation(), Waypoint) < 380.f)
			{
				ChooseNextNode();
			}
			DesiredYaw = NeonMath::YawTo(GetActorLocation(), CurrentWaypoint());
			TargetSpeed = CruiseSpeed * (bPolice ? 0.75f : 1.f);

			// obstacle probe ahead
			const FVector Forward = NeonMath::HeadingFromYaw(Yaw);
			const FVector Probe = GetActorLocation() + Forward * (180.f + FMath::Abs(ForwardSpeed) * 0.28f);
			bool bBlocked = false;
			for (ANeonVehiclePawn* Other : Sub->Vehicles)
			{
				if (!IsValid(Other) || Other == this)
				{
					continue;
				}
				if (FVector::Dist2D(Probe, Other->GetActorLocation()) < 240.f)
				{
					bBlocked = true;
					break;
				}
			}
			if (!bBlocked)
			{
				for (ANeonPedestrian* Ped : Sub->Peds)
				{
					if (IsValid(Ped) && !Ped->IsDown() && FVector::Dist2D(Probe, Ped->GetActorLocation()) < 130.f)
					{
						bBlocked = true;
						break;
					}
				}
			}
			if (bBlocked)
			{
				TargetSpeed = 0.f;
				BlockedTimer += DeltaTime;
				HonkCooldown -= DeltaTime;
				if (BlockedTimer > 1.2f && HonkCooldown <= 0.f)
				{
					UNeonLibrary::PlaySoundAt(this, NeonAssets::SndHorn, GetActorLocation(), 0.55f, FMath::FRandRange(0.9f, 1.1f));
					HonkCooldown = FMath::FRandRange(2.5f, 6.f);
				}
			}
			else
			{
				BlockedTimer = 0.f;
				HonkCooldown -= DeltaTime;
			}
		}
	}

	// stuck detection -> reverse out
	const float Moved = FVector::Dist2D(GetActorLocation(), LastTickLocation);
	if (ReverseTimer > 0.f)
	{
		ReverseTimer -= DeltaTime;
		TargetSpeed = -720.f;
		DesiredYaw = Yaw + StuckSteerDir * 135.f;
	}
	else if (TargetSpeed > 400.f)
	{
		if (Moved < TargetSpeed * DeltaTime * 0.22f)
		{
			StuckTimer += DeltaTime;
			if (StuckTimer > 0.9f)
			{
				ReverseTimer = 0.65f;
				StuckTimer = 0.f;
				StuckSteerDir = (StuckSteerDir > 0.f ? -1.f : 1.f);
			}
		}
		else
		{
			StuckTimer = 0.f;
		}
	}

	const float SpeedFactor = 1.f / (1.f + FMath::Abs(ForwardSpeed) / 2600.f);
	Yaw = NeonMath::TurnTowardsDeg(Yaw, DesiredYaw, TurnRate * SpeedFactor * DeltaTime);
	SetActorRotation(FRotator(0.f, Yaw, 0.f));

	const float Rate = (TargetSpeed > ForwardSpeed) ? 1400.f : 2600.f;
	ForwardSpeed = MoveTowardFloat(ForwardSpeed, TargetSpeed, Rate * DeltaTime);
	Velocity = NeonMath::HeadingFromYaw(Yaw) * ForwardSpeed;

	MoveAndCollide(DeltaTime);

	if (SirenAudio)
	{
		float Volume = 0.f;
		if (bPolice && Sub->PlayerPawn)
		{
			const float Dist = FVector::Dist(GetActorLocation(), Sub->PlayerPawn->GetActorLocation());
			Volume = FMath::Clamp(1.f - Dist / 5200.f, 0.f, 1.f) * 0.5f;
			if (Sub->Phase != EGamePhase::Playing)
			{
				Volume *= 0.25f;
			}
		}
		SirenAudio->SetVolumeMultiplier(Volume);
	}
}

int32 ANeonVehiclePawn::GetWantedLevelSafe(UNeonWorldSubsystem* Sub) const
{
	return Sub ? Sub->GetWantedLevel() : 0;
}

void ANeonVehiclePawn::UpdateParked(float DeltaTime)
{
	Velocity *= FMath::Exp(-5.f * DeltaTime);
	if (Velocity.Size() < 5.f)
	{
		Velocity = FVector::ZeroVector;
	}
	ForwardSpeed = FVector::DotProduct(Velocity, NeonMath::HeadingFromYaw(GetActorRotation().Yaw));
	MoveAndCollide(DeltaTime);
}

void ANeonVehiclePawn::MoveAndCollide(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	FVector Desired = GetActorLocation() + Velocity * DeltaTime;
	Desired.Z = 0.f;

	if (Sub)
	{
		FVector Normal;
		FVector Resolved = Sub->ResolveCollisions(Desired, GetHalfWidth(), &Normal);
		Resolved = NeonCity::ClampToCity(Resolved, 220.f);
		Resolved.Z = 0.f;
		SetActorLocation(Resolved);

		if (!Normal.IsZero())
		{
			const float DotVel = FVector::DotProduct(Velocity, Normal);
			const float Impact = -DotVel;
			if (Impact > 0.f)
			{
				if (Impact > 240.f)
				{
					ApplyImpactDamage((Impact - 240.f) * 0.045f, Desired);
				}
				Velocity -= Normal * (DotVel * 1.25f);
				ForwardSpeed = FVector::DotProduct(Velocity, NeonMath::HeadingFromYaw(GetActorRotation().Yaw));
				if (!bPlayerDriven && VehicleKind == ENeonVehicleKind::Traffic && Impact > 300.f)
				{
					ForwardSpeed *= 0.4f;
					Velocity = NeonMath::HeadingFromYaw(GetActorRotation().Yaw) * ForwardSpeed;
				}
			}
		}
	}
	else
	{
		SetActorLocation(Desired);
	}
}

void ANeonVehiclePawn::UpdateWheelsAndLights(float DeltaTime)
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	const float Night = Sub ? Sub->NightFactor : 0.f;

	// wheel spin around the axle (local Z of the rotated cylinder)
	const float SpinDeg = (ForwardSpeed * DeltaTime / FMath::Max(WheelRadius, 1.f)) * 57.29578f;
	if (!FMath::IsNearlyZero(SpinDeg))
	{
		UStaticMeshComponent* Wheels[4] = { WheelFL, WheelFR, WheelRL, WheelRR };
		for (UStaticMeshComponent* Wheel : Wheels)
		{
			if (Wheel)
			{
				const FQuat Current = Wheel->GetRelativeRotation().Quaternion();
				const FQuat Spin(FVector(0.f, 0.f, 1.f), FMath::DegreesToRadians(SpinDeg));
				Wheel->SetRelativeRotation((Current * Spin).Rotator());
			}
		}
	}

	// headlights glow stronger at night
	if (HeadlightMID && FMath::Abs(Night - LastNightIntensity) > 0.02f)
	{
		LastNightIntensity = Night;
		HeadlightMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), 0.45f + Night * 2.4f);
	}
	if (bPlayerDriven && HeadlightBeam)
	{
		HeadlightBeam->SetIntensity(Night * 16000.f + 600.f);
	}
	else if (HeadlightBeam && HeadlightBeam->GetIntensity() > 0.f)
	{
		HeadlightBeam->SetIntensity(0.f);
	}

	// brake lights
	if (TaillightMID)
	{
		const float Brake = (bPlayerDriven && (InputThrottle < -0.05f || bHandbrakeHeld)) ? 3.2f : 0.9f;
		TaillightMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), Brake);
	}

	// police light bar strobe
	if (VehicleKind == ENeonVehicleKind::Police)
	{
		const float Phase = FMath::Frac(((GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f) * 0.85f) + SirenPhaseOffset);
		const bool bRedPhase = Phase < 0.5f;
		if (LightBarRedMID) { LightBarRedMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), bRedPhase ? 7.f : 0.15f); }
		if (LightBarBlueMID) { LightBarBlueMID->SetScalarParameterValue(FName(TEXT("EmissiveIntensity")), bRedPhase ? 0.15f : 7.f); }
	}

	// damage smoke / fire
	if (Health < 55.f && Sub && Sub->Director)
	{
		SmokeTimer -= DeltaTime;
		if (SmokeTimer <= 0.f)
		{
			SmokeTimer = Health < 22.f ? 0.07f : 0.22f;
			const FVector HoodPos = GetActorLocation() + NeonMath::HeadingFromYaw(GetActorRotation().Yaw) * (150.f * VehicleScale) + FVector(0.f, 0.f, 120.f);
			Sub->Director->SpawnDamagePuff(HoodPos, Health < 22.f);
		}
	}

	if (EngineAudio && bPlayerDriven)
	{
		EngineAudio->SetVolumeMultiplier(0.32f + FMath::Abs(InputThrottle) * 0.3f);
	}
}
