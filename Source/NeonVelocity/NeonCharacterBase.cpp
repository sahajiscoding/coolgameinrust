#include "NeonCharacterBase.h"
#include "NeonLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"

namespace
{
	UStaticMeshComponent* MakePart(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh,
		const FVector& RelativeLocation, const FVector& SizeCm, FName Name)
	{
		UStaticMeshComponent* Comp = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetRelativeLocation(RelativeLocation);
		if (Mesh)
		{
			Comp->SetStaticMesh(Mesh);
		}
		Comp->SetRelativeScale3D(FVector(SizeCm.X / 100.f, SizeCm.Y / 100.f, SizeCm.Z / 100.f));
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->CastShadow = true;
		return Comp;
	}
}

ANeonCharacterBase::ANeonCharacterBase()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->SetCapsuleSize(42.f, 93.f);
	GetCharacterMovement()->MaxWalkSpeed = 360.f;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->JumpZVelocity = 520.f;

	if (GetMesh())
	{
		GetMesh()->SetVisibility(false);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetCapsuleComponent());
	BodyRoot->SetRelativeLocation(FVector::ZeroVector);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(NeonAssets::MeshCube);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(NeonAssets::MeshSphere);
	UStaticMesh* Cube = CubeFinder.Object;
	UStaticMesh* Sphere = SphereFinder.Object;

	// All body parts are positioned relative to BodyRoot (capsule center).
	TorsoMesh = MakePart(this, BodyRoot, Cube, FVector(0.f, 0.f, 14.f), FVector(38.f, 52.f, 62.f), TEXT("Torso"));
	ShirtMesh = MakePart(this, TorsoMesh, Cube, FVector(20.f, 0.f, 2.f), FVector(6.f, 36.f, 42.f), TEXT("ShirtFront"));
	HeadMesh = MakePart(this, BodyRoot, Sphere, FVector(0.f, 0.f, 70.f), FVector(46.f, 44.f, 50.f), TEXT("Head"));
	HairMesh = MakePart(this, HeadMesh, Sphere, FVector(-5.f, 0.f, 11.f), FVector(48.f, 46.f, 30.f), TEXT("Hair"));
	CapBrimMesh = MakePart(this, HeadMesh, Cube, FVector(25.f, 0.f, 12.f), FVector(26.f, 38.f, 6.f), TEXT("CapBrim"));

	ArmLMesh = MakePart(this, BodyRoot, Cube, FVector(0.f, 33.f, 12.f), FVector(24.f, 15.f, 58.f), TEXT("ArmL"));
	ArmRMesh = MakePart(this, BodyRoot, Cube, FVector(0.f, -33.f, 12.f), FVector(24.f, 15.f, 58.f), TEXT("ArmR"));
	HandLMesh = MakePart(this, ArmLMesh, Sphere, FVector(0.f, 0.f, -34.f), FVector(22.f, 20.f, 22.f), TEXT("HandL"));
	HandRMesh = MakePart(this, ArmRMesh, Sphere, FVector(0.f, 0.f, -34.f), FVector(22.f, 20.f, 22.f), TEXT("HandR"));

	LegLMesh = MakePart(this, BodyRoot, Cube, FVector(0.f, 13.f, -56.f), FVector(30.f, 18.f, 72.f), TEXT("LegL"));
	LegRMesh = MakePart(this, BodyRoot, Cube, FVector(0.f, -13.f, -56.f), FVector(30.f, 18.f, 72.f), TEXT("LegR"));
	ShoeLMesh = MakePart(this, LegLMesh, Cube, FVector(6.f, 0.f, -37.f), FVector(40.f, 17.f, 11.f), TEXT("ShoeL"));
	ShoeRMesh = MakePart(this, LegRMesh, Cube, FVector(6.f, 0.f, -37.f), FVector(40.f, 17.f, 11.f), TEXT("ShoeR"));

	SetOutfitColors(FLinearColor(0.16f, 0.22f, 0.42f), FLinearColor(0.12f, 0.12f, 0.16f),
		FLinearColor(0.85f, 0.62f, 0.45f), FLinearColor(0.9f, 0.9f, 0.92f));
}

void ANeonCharacterBase::SetOutfitColors(const FLinearColor& Jacket, const FLinearColor& Pants,
	const FLinearColor& Skin, const FLinearColor& Accent)
{
	UMaterialInterface* Solid = UNeonLibrary::GetMaterial(NeonAssets::MatSolid);
	auto Apply = [this, Solid](UStaticMeshComponent* Comp, const FLinearColor& Color, float Roughness)
	{
		if (Comp)
		{
			UMaterialInstanceDynamic* MID = UNeonLibrary::MakeTinted(this, Solid, Color, Roughness, 0.f, 0.f);
			if (MID)
			{
				Comp->SetMaterial(0, MID);
			}
		}
	};
	Apply(TorsoMesh, Jacket, 0.8f);
	Apply(ArmLMesh, Jacket, 0.8f);
	Apply(ArmRMesh, Jacket, 0.8f);
	Apply(ShirtMesh, Accent, 0.7f);
	Apply(CapBrimMesh, Accent, 0.7f);
	Apply(LegLMesh, Pants, 0.85f);
	Apply(LegRMesh, Pants, 0.85f);
	Apply(HeadMesh, Skin, 0.65f);
	Apply(HandLMesh, Skin, 0.65f);
	Apply(HandRMesh, Skin, 0.65f);
	Apply(HairMesh, FLinearColor(0.10f, 0.08f, 0.07f), 0.9f);
	Apply(ShoeLMesh, FLinearColor(0.92f, 0.92f, 0.94f), 0.6f);
	Apply(ShoeRMesh, FLinearColor(0.92f, 0.92f, 0.94f), 0.6f);
}

bool ANeonCharacterBase::ApplyHealthDamage(float Amount)
{
	if (bDowned || Amount <= 0.f)
	{
		return false;
	}
	Health = FMath::Clamp(Health - Amount, 0.f, 100.f);
	if (GetWorld())
	{
		LastDamageTime = GetWorld()->GetTimeSeconds();
	}
	if (Health <= 0.f)
	{
		SetBodyFall(true);
		return true;
	}
	return false;
}

void ANeonCharacterBase::Revive()
{
	Health = 100.f;
	bDowned = false;
	SetBodyFall(false);
}

void ANeonCharacterBase::SetBodyFall(bool bDown)
{
	bDowned = bDown;
	if (BodyRoot)
	{
		BodyRoot->SetRelativeRotation(FRotator(0.f, 0.f, bDown ? -84.f : 0.f));
		if (!bDown)
		{
			BodyRoot->SetRelativeLocation(FVector::ZeroVector);
		}
	}
}

void ANeonCharacterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// slow regen after 8s without damage (arcade health)
	if (!bDowned && Health > 0.f && Health < 100.f && GetWorld() &&
		GetWorld()->GetTimeSeconds() - LastDamageTime > 8.f)
	{
		Health = FMath::Min(100.f, Health + 2.5f * DeltaTime);
	}

	UpdateWalkAnimation(DeltaTime);
}

void ANeonCharacterBase::UpdateWalkAnimation(float DeltaTime)
{
	if (!BodyRoot)
	{
		return;
	}
	if (bDowned)
	{
		BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -52.f));
		return;
	}

	const float Speed = GetVelocity().Size2D();
	const float TargetAmp = Speed > 15.f ? FMath::Clamp(Speed / 300.f, 0.35f, 1.35f) : 0.f;
	AnimAmplitude = FMath::FInterpTo(AnimAmplitude, TargetAmp, DeltaTime, 10.f);
	if (Speed > 15.f)
	{
		WalkPhase += DeltaTime * Speed * 0.05f;
	}
	const float Swing = FMath::Sin(WalkPhase) * 15.f * AnimAmplitude;
	const float SwingOpp = -Swing;

	if (LegLMesh) { LegLMesh->SetRelativeLocation(FVector(Swing, 13.f, -56.f)); }
	if (LegRMesh) { LegRMesh->SetRelativeLocation(FVector(SwingOpp, -13.f, -56.f)); }
	if (ArmLMesh) { ArmLMesh->SetRelativeLocation(FVector(SwingOpp, 33.f, 12.f)); }
	if (ArmRMesh) { ArmRMesh->SetRelativeLocation(FVector(Swing, -33.f, 12.f)); }
	if (HandLMesh) { HandLMesh->SetRelativeLocation(FVector(SwingOpp, 33.f, -22.f)); }
	if (HandRMesh) { HandRMesh->SetRelativeLocation(FVector(Swing, -33.f, -22.f)); }
	if (ShoeLMesh) { ShoeLMesh->SetRelativeLocation(FVector(Swing + 6.f, 13.f, -93.f)); }
	if (ShoeRMesh) { ShoeRMesh->SetRelativeLocation(FVector(SwingOpp + 6.f, -13.f, -93.f)); }

	const float Bob = FMath::Abs(FMath::Sin(WalkPhase)) * 3.5f * AnimAmplitude;
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, Bob));
}
