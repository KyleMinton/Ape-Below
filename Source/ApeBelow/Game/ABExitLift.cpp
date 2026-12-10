#include "Game/ABExitLift.h"
#include "Game/ABAssets.h"
#include "Game/ABHuntGameMode.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

AABExitLift::AABExitLift()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Wooden platform the player can stand and push on (blocks like the cave).
	Platform = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Platform"));
	Platform->SetupAttachment(Root);
	Platform->SetStaticMesh(CylF.Object);
	Platform->SetRelativeScale3D(FVector(3.f, 3.f, 0.15f));
	Platform->SetRelativeLocation(FVector(0.f, 0.f, 7.5f));
	Platform->SetCollisionProfileName(TEXT("BlockAll"));

	auto MakeRope = [&](const TCHAR* Name, float Y)
	{
		UStaticMeshComponent* Rope = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Rope->SetupAttachment(Root);
		Rope->SetStaticMesh(CylF.Object);
		Rope->SetRelativeScale3D(FVector(0.04f, 0.04f, 8.f));
		Rope->SetRelativeLocation(FVector(0.f, Y, 400.f));
		Rope->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Rope;
	};
	RopeL = MakeRope(TEXT("RopeL"), -130.f);
	RopeR = MakeRope(TEXT("RopeR"), 130.f);

	Lantern = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lantern"));
	Lantern->SetupAttachment(Root);
	Lantern->SetStaticMesh(SphereF.Object);
	Lantern->SetRelativeScale3D(FVector(0.25f));
	Lantern->SetRelativeLocation(FVector(0.f, 0.f, 330.f));
	Lantern->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lantern->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Lantern);
	Light->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	Light->SetIntensity(5000.f);
	Light->SetAttenuationRadius(1400.f);
	Light->SetCastShadows(false);

	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 260.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetWorldSize(32.f);
	Sign->SetTextRenderColor(FColor(255, 190, 120));
	Sign->SetText(FText::FromString(TEXT("LIFT")));
}

void AABExitLift::BeginPlay()
{
	Super::BeginPlay();
	ABAssets::ApplyColor(Platform, FLinearColor(0.22f, 0.13f, 0.07f));
	ABAssets::ApplyColor(RopeL, FLinearColor(0.35f, 0.27f, 0.15f));
	ABAssets::ApplyColor(RopeR, FLinearColor(0.35f, 0.27f, 0.15f));
	ABAssets::ApplyColor(Lantern, FLinearColor(1.f, 0.6f, 0.25f), FLinearColor(12.f, 6.f, 2.f));
}

void AABExitLift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Phase += DeltaSeconds;
	Light->SetIntensity(4500.f + 600.f * FMath::Sin(Phase * 7.f) * FMath::Sin(Phase * 2.3f)); // lantern flicker

	// The sign turns to face the player.
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const FVector ToCam = PC->PlayerCameraManager->GetCameraLocation() - Sign->GetComponentLocation();
			Sign->SetWorldRotation(FRotator(0.f, ToCam.Rotation().Yaw, 0.f));
		}
	}

	if (!HasAuthority())
	{
		return;
	}
	AABHuntGameMode* GM = GetWorld()->GetAuthGameMode<AABHuntGameMode>();
	if (!GM)
	{
		return;
	}
	const FVector Base = GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const FVector P = Pawn->GetActorLocation();
		if (FVector::Dist2D(P, Base) < Radius && P.Z > Base.Z - 20.f && P.Z < Base.Z + Height)
		{
			GM->OnPlayerAtExit(Pawn);
		}
	}
}
