#include "NeonPedestrian.h"
#include "NeonLibrary.h"
#include "NeonWorldSubsystem.h"
#include "NeonVehiclePawn.h"
#include "NeonCityDirector.h"
#include "GameFramework/CharacterMovementComponent.h"

ANeonPedestrian::ANeonPedestrian()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void ANeonPedestrian::BeginPlay()
{
	Super::BeginPlay();
	RandomStream.Initialize(FMath::Rand() ^ GetUniqueID());

	if (bRandomizeOutfit)
	{
		static const FLinearColor Jackets[] = {
			FLinearColor(0.75f, 0.25f, 0.55f), FLinearColor(0.15f, 0.5f, 0.75f),
			FLinearColor(0.85f, 0.55f, 0.15f), FLinearColor(0.25f, 0.65f, 0.35f),
			FLinearColor(0.75f, 0.75f, 0.78f), FLinearColor(0.45f, 0.2f, 0.7f),
			FLinearColor(0.8f, 0.3f, 0.2f), FLinearColor(0.2f, 0.7f, 0.7f)
		};
		static const FLinearColor Pants[] = {
			FLinearColor(0.13f, 0.13f, 0.18f), FLinearColor(0.25f, 0.22f, 0.2f),
			FLinearColor(0.16f, 0.2f, 0.32f), FLinearColor(0.3f, 0.28f, 0.24f)
		};
		static const FLinearColor Skins[] = {
			FLinearColor(0.92f, 0.72f, 0.55f), FLinearColor(0.8f, 0.58f, 0.42f),
			FLinearColor(0.6f, 0.42f, 0.3f), FLinearColor(0.42f, 0.3f, 0.22f)
		};
		const FLinearColor Jacket = Jackets[RandomStream.RandRange(0, 7)];
		const FLinearColor PantsC = Pants[RandomStream.RandRange(0, 3)];
		const FLinearColor Skin = Skins[RandomStream.RandRange(0, 3)];
		SetOutfitColors(Jacket, PantsC, Skin, FLinearColor(0.92f, 0.92f, 0.94f));
	}
	else
	{
		SetOutfitColors(JacketColor, PantsColor, FLinearColor(0.85f, 0.62f, 0.45f),
			FLinearColor(0.92f, 0.92f, 0.94f));
	}
	WalkSpeed = RandomStream.FRandRange(120.f, 190.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->RegisterPed(this);
	}
	ChooseWanderTarget();
}

void ANeonPedestrian::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		Sub->UnregisterPed(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ANeonPedestrian::ChooseWanderTarget()
{
	WanderTarget = NeonCity::RandomSidewalkPoint(RandomStream);
	WanderTimer = RandomStream.FRandRange(8.f, 20.f);
}

void ANeonPedestrian::NotifyThreat(const FVector& ThreatFrom)
{
	if (State == EPedState::Down)
	{
		return;
	}
	State = EPedState::Fleeing;
	ThreatLocation = ThreatFrom;
	FleeTimer = 2.5f;
}

bool ANeonPedestrian::ApplyPedDamage(float Amount, const FVector& HitLocation, bool bCausedByPlayer)
{
	if (State == EPedState::Down)
	{
		return false;
	}
	NotifyThreat(HitLocation);
	const bool bDied = ApplyHealthDamage(Amount);
	if (bDied)
	{
		GoDown(bCausedByPlayer);
		return true;
	}
	return false;
}

void ANeonPedestrian::HitByVehicle(float Speed, const FVector& Direction, bool bCausedByPlayer)
{
	if (State == EPedState::Down)
	{
		return;
	}
	const bool bDied = ApplyHealthDamage(FMath::Clamp(Speed * 0.05f, 25.f, 100.f));
	if (bDied)
	{
		GoDown(bCausedByPlayer);
	}
	(void)Direction;
}

void ANeonPedestrian::GoDown(bool bCausedByPlayer)
{
	State = EPedState::Down;
	bDownCausedByPlayer = bCausedByPlayer;
	DownTimer = 7.f;
	bDroppedCash = false;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 0.f;
	}
	if (UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this))
	{
		if (Sub->Director)
		{
			Sub->Director->OnPedDown(this, bCausedByPlayer);
		}
	}
}

void ANeonPedestrian::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UNeonWorldSubsystem* Sub = UNeonLibrary::GetNeonSubsystem(this);
	if (!Sub || Sub->Phase == EGamePhase::Paused)
	{
		return;
	}

	if (State == EPedState::Down)
	{
		DownTimer -= DeltaTime;
		if (DownTimer <= 0.f)
		{
			State = EPedState::Walking;
			bDroppedCash = true; // won't drop cash twice for the same fall
			SetHealth(FMath::Max(GetHealth(), 40.f));
			SetBodyFall(false);
			GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
			ChooseWanderTarget();
		}
		return;
	}

	// react to gunshots
	if (Sub->GunshotTimer > 0.f &&
		FVector::Dist2D(GetActorLocation(), Sub->LastGunshotLocation) < 900.f)
	{
		NotifyThreat(Sub->LastGunshotLocation);
	}

	// react to fast vehicles bearing down on us
	if (State != EPedState::Fleeing)
	{
		for (ANeonVehiclePawn* Vehicle : Sub->Vehicles)
		{
			if (!IsValid(Vehicle))
			{
				continue;
			}
			const float Speed = Vehicle->GetForwardSpeed();
			if (FMath::Abs(Speed) < 1200.f)
			{
				continue;
			}
			const FVector ToMe = GetActorLocation() - Vehicle->GetActorLocation();
			const float Dist = ToMe.Size2D();
			if (Dist > 500.f)
			{
				continue;
			}
			if (FVector::DotProduct(Vehicle->GetActorForwardVector(), ToMe.GetSafeNormal2D()) > 0.55f)
			{
				NotifyThreat(Vehicle->GetActorLocation());
				break;
			}
		}
	}

	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (State == EPedState::Fleeing)
	{
		FleeTimer -= DeltaTime;
		if (FleeTimer <= 0.f)
		{
			State = EPedState::Walking;
			Move->MaxWalkSpeed = WalkSpeed;
			ChooseWanderTarget();
		}
		else
		{
			Move->MaxWalkSpeed = RunSpeed;
			FVector Away = GetActorLocation() - ThreatLocation;
			Away.Z = 0.f;
			Away = Away.GetSafeNormal2D();
			// weave a little while sprinting away
			const float Weave = FMath::Sin(GetWorld() ? GetWorld()->GetTimeSeconds() * 7.f : 0.f) * 0.35f;
			FVector Dir = (Away + FVector(-Away.Y, Away.X, 0.f) * Weave).GetSafeNormal2D();
			AddMovementInput(Dir, 1.f);
		}
		return;
	}

	// wander
	Move->MaxWalkSpeed = WalkSpeed;
	WanderTimer -= DeltaTime;
	const FVector ToTarget = WanderTarget - GetActorLocation();
	if (ToTarget.Size2D() < 80.f || WanderTimer <= 0.f)
	{
		ChooseWanderTarget();
	}
	else
	{
		AddMovementInput(ToTarget.GetSafeNormal2D(), 1.f);
	}
}
