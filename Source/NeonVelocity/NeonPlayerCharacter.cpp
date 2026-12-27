#include "NeonPlayerCharacter.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "NeonVehiclePawn.h"
#include "NeonPedestrian.h"
#include "NeonCityDirector.h"
#include "NeonPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ANeonPlayerCharacter::ANeonPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// hero outfit: hot-pink jacket, white tee, dark jeans, cyan cap accent
	SetOutfitColors(FLinearColor(0.95f, 0.18f, 0.45f), FLinearColor(0.10f, 0.11f, 0.20f),
		FLinearColor(0.88f, 0.64f, 0.46f), FLinearColor(0.10f, 0.85f, 0.95f));

	GetCharacterMovement()->MaxWalkSpeed = 360.f;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 360.f;

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(GetCapsuleComponent());
	CameraArm->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	CameraArm->TargetArmLength = 760.f;
	CameraArm->bUsePawnControlRotation = true;
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->CameraLagSpeed = 9.f;
	CameraArm->CameraLagMaxDistance = 300.f;
	CameraArm->SetMobility(EComponentMobility::Movable);

	PlayerCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("PlayerCamera"));
	PlayerCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
	PlayerCamera->FieldOfView = 72.f;

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(GetCapsuleComponent());
	MuzzleLight->SetRelativeLocation(FVector(60.f, 0.f, 55.f));
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetAttenuationRadius(600.f);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.65f, 0.25f));
	MuzzleLight->SetCastShadows(false);
	MuzzleLight->SetMobility(EComponentMobility::Movable);
}

void ANeonPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!PlayerInputComponent)
	{
		return;
	}
	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ANeonPlayerCharacter::OnMoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ANeonPlayerCharacter::OnMoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), &APawn::AddControllerYawInput);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), &APawn::AddControllerPitchInput);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ACharacter::Jump);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ACharacter::StopJumping);
	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &ANeonPlayerCharacter::OnSprintPressed);
	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &ANeonPlayerCharacter::OnSprintReleased);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &ANeonPlayerCharacter::OnFirePressed);
	PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &ANeonPlayerCharacter::OnFireReleased);
	PlayerInputComponent->BindAction(TEXT("Reload"), IE_Pressed, this, &ANeonPlayerCharacter::OnReloadPressed);
	PlayerInputComponent->BindAction(TEXT("EnterExit"), IE_Pressed, this, &ANeonPlayerCharacter::OnEnterExitPressed);
}

void ANeonPlayerCharacter::OnEnterExitPressed()
{
	if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetController()))
	{
		PC->RequestToggleVehicleInteraction();
	}
}

void ANeonPlayerCharacter::OnReloadPressed()
{
	if (Ammo < MaxAmmo)
	{
		StartReload();
	}
}

void ANeonPlayerCharacter::StartReload()
{
	if (ReloadTimer > 0.f)
	{
		return;
	}
	ReloadTimer = 0.9f;
}

void ANeonPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	const bool bPlaying = Sub && Sub->Phase == EGamePhase::Playing && !IsDowned();

	GetCharacterMovement()->MaxWalkSpeed = (bSprintHeld && bPlaying) ? 580.f : 360.f;

	FireCooldown = FMath::Max(0.f, FireCooldown - DeltaTime);
	CrashDamageCooldown = FMath::Max(0.f, CrashDamageCooldown - DeltaTime);
	if (ReloadTimer > 0.f)
	{
		ReloadTimer -= DeltaTime;
		if (ReloadTimer <= 0.f)
		{
			Ammo = MaxAmmo;
		}
	}
	if (MuzzleLightTime > 0.f)
	{
		MuzzleLightTime -= DeltaTime;
		if (MuzzleLight && MuzzleLightTime <= 0.f)
		{
			MuzzleLight->SetIntensity(0.f);
		}
	}

	if (!bPlaying)
	{
		return;
	}

	// camera-basis movement (classic third-person template math)
	{
		const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
		const FVector ForwardVec = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
		const FVector RightVec = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
		if (!FMath::IsNearlyZero(InputForward))
		{
			AddMovementInput(ForwardVec, InputForward);
		}
		if (!FMath::IsNearlyZero(InputRight))
		{
			AddMovementInput(RightVec, InputRight);
		}
	}

	if (bFireHeld && FireCooldown <= 0.f && ReloadTimer <= 0.f && !IsDowned())
	{
		if (Ammo > 0)
		{
			FireWeapon();
		}
		else
		{
			StartReload();
		}
	}
}

void ANeonPlayerCharacter::FireWeapon()
{
	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || !PlayerCamera)
	{
		return;
	}
	FireCooldown = 0.16f;
	Ammo--;

	const FVector CamLocation = PlayerCamera->GetWorldLocation();
	const FVector AimDir = PlayerCamera->GetWorldRotation().Vector();
	const float MaxRange = 5200.f;

	float BestDist = MaxRange;
	FVector BestHit = CamLocation + AimDir * MaxRange;
	ANeonPedestrian* HitPed = nullptr;
	ANeonVehiclePawn* HitVehicle = nullptr;

	// buildings via slab test
	FVector BuildingHit;
	if (Sub->TraceBuildings(CamLocation, AimDir, MaxRange, BuildingHit))
	{
		BestDist = FVector::Dist(CamLocation, BuildingHit);
		BestHit = BuildingHit;
	}

	auto RayPointScore = [&](const FVector& Point) -> float
	{
		const FVector ToPoint = Point - CamLocation;
		const float Proj = FVector::DotProduct(ToPoint, AimDir);
		if (Proj < 0.f || Proj >= BestDist)
		{
			return -1.f;
		}
		const float Perp = (ToPoint - AimDir * Proj).Size();
		return Perp;
	};

	// pedestrians: chest point, generous radius for game feel
	for (ANeonPedestrian* Ped : Sub->Peds)
	{
		if (!IsValid(Ped) || Ped->IsDown())
		{
			continue;
		}
		const FVector Chest = Ped->GetActorLocation() + FVector(0.f, 0.f, 100.f);
		const float Perp = RayPointScore(Chest);
		if (Perp >= 0.f && Perp < 70.f)
		{
			const float Proj = FVector::DotProduct(Chest - CamLocation, AimDir);
			BestDist = Proj;
			BestHit = Chest;
			HitPed = Ped;
			HitVehicle = nullptr;
		}
	}

	// vehicles: sample along the body
	for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
	{
		if (!IsValid(Vehicle))
		{
			continue;
		}
		const float Length = Vehicle->GetLength();
		const float Offsets[3] = { -Length * 0.33f, 0.f, Length * 0.33f };
		bool bVehicleHit = false;
		float VehicleProj = 0.f;
		FVector VehiclePoint = FVector::ZeroVector;
		for (float Off : Offsets)
		{
			const FVector Point = Vehicle->GetActorLocation() +
				NeonMath::HeadingFromYaw(Vehicle->GetActorRotation().Yaw) * Off + FVector(0.f, 0.f, 80.f);
			const float Perp = RayPointScore(Point);
			if (Perp >= 0.f && Perp < 150.f)
			{
				VehicleProj = FVector::DotProduct(Point - CamLocation, AimDir);
				VehiclePoint = Point;
				bVehicleHit = true;
				break;
			}
		}
		if (bVehicleHit)
		{
			BestDist = VehicleProj;
			BestHit = VehiclePoint;
			HitVehicle = Vehicle;
			HitPed = nullptr;
		}
	}

	// face the aim direction
	if (GetController())
	{
		const float AimYaw = GetController()->GetControlRotation().Yaw;
		SetActorRotation(FRotator(0.f, AimYaw, 0.f));
	}

	const FVector MuzzlePos = GetActorLocation() + GetActorForwardVector() * 70.f + FVector(0.f, 0.f, 135.f);
	if (MuzzleLight)
	{
		MuzzleLight->SetIntensity(6500.f);
		MuzzleLightTime = 0.05f;
	}
	UNeonLibrary::PlaySoundAt(this, NeonAssets::SndGunshot, MuzzlePos, 0.9f, FMath::FRandRange(0.95f, 1.08f));

	Sub->NotifyGunshot(GetActorLocation());

	if (HitPed)
	{
		const bool bDownedNow = HitPed->ApplyPedDamage(60.f, GetActorLocation(), true);
		if (bDownedNow)
		{
			Sub->AddCrime(26.f, GetActorLocation());
		}
		else
		{
			Sub->AddCrime(7.f, GetActorLocation());
		}
	}
	else if (HitVehicle)
	{
		HitVehicle->ApplyImpactDamage(14.f, BestHit);
		if (HitVehicle->GetVehicleKind() == ENeonVehicleKind::Police)
		{
			Sub->AddCrime(12.f, GetActorLocation());
		}
		else
		{
			Sub->AddCrime(4.f, GetActorLocation());
		}
	}
	else
	{
		Sub->AddCrime(1.5f, GetActorLocation());
	}

	if (Sub->Director)
	{
		Sub->Director->SpawnTracer(MuzzlePos, BestHit);
		if (!HitPed && !HitVehicle)
		{
			Sub->Director->SpawnImpactSparks(BestHit, 4.f);
		}
	}

	if (Ammo <= 0)
	{
		StartReload();
	}
}

void ANeonPlayerCharacter::HitByVehicle(float Speed, const FVector& Direction, ANeonVehiclePawn* SourceVehicle)
{
	if (IsDowned() || CrashDamageCooldown > 0.f)
	{
		return;
	}
	CrashDamageCooldown = 0.35f;
	const bool bDied = ApplyHealthDamage(FMath::Clamp(Speed * 0.045f, 18.f, 85.f));
	if (bDied)
	{
		if (ANeonPlayerController* PC = Cast<ANeonPlayerController>(GetController()))
		{
			PC->OnPlayerWasted();
		}
	}
	(void)Direction;
	(void)SourceVehicle;
}
