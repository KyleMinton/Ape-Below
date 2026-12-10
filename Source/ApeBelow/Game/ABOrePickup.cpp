#include "Game/ABOrePickup.h"
#include "Game/ABAssets.h"
#include "Game/ABHuntGameMode.h"
#include "AI/ABHollowApe.h"
#include "Player/ABVRPawn.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AABOrePickup::AABOrePickup()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Crystal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crystal"));
	Crystal->SetupAttachment(Root);
	Crystal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crystal->SetCastShadow(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	Glow->SetIntensity(1800.f);
	Glow->SetAttenuationRadius(700.f);
	Glow->SetCastShadows(false);
}

void AABOrePickup::BeginPlay()
{
	Super::BeginPlay();

	if (!Crystal->GetStaticMesh())
	{
		UStaticMesh* Mesh = ABAssets::LoadMesh(TEXT("/Game/ApeBelow/Environment/SM_Glowstone.SM_Glowstone"));
		if (!Mesh)
		{
			Mesh = ABAssets::BasicShape(TEXT("Cone"));
			Crystal->SetRelativeScale3D(FVector(0.3f, 0.3f, 0.6f));
			Crystal->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
		}
		Crystal->SetStaticMesh(Mesh);
	}
	ABAssets::ApplyColor(Crystal, GlowColor * 0.3f, GlowColor * 4.f);
	Glow->SetLightColor(GlowColor);
	PickupSound = ABAssets::LoadSound(TEXT("/Game/ApeBelow/Audio/S_OrePickup.S_OrePickup"));
	Phase = FMath::FRand() * 10.f;
}

void AABOrePickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bCollected)
	{
		return;
	}

	// Slow pulse so it reads as alive in the dark.
	Phase += DeltaSeconds;
	Glow->SetIntensity(1500.f + 700.f * FMath::Sin(Phase * 2.2f));

	if (!HasAuthority())
	{
		return;
	}

	const FVector Here = Crystal->Bounds.Origin;
	const float Reach = PickupRadius + Crystal->Bounds.SphereRadius * 0.6f;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AABVRPawn* Pawn = It->Get() ? Cast<AABVRPawn>(It->Get()->GetPawn()) : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const bool bTouch =
			FVector::Dist(Pawn->GetRenderedHandLocation(EABHand::Left), Here) < Reach ||
			FVector::Dist(Pawn->GetRenderedHandLocation(EABHand::Right), Here) < Reach ||
			FVector::Dist(Pawn->GetHeadWorldTransform().GetLocation(), Here) < Reach;
		if (bTouch)
		{
			Collect(Pawn);
			return;
		}
	}
}

void AABOrePickup::Collect(APawn* By)
{
	bCollected = true;
	Crystal->SetVisibility(false);
	Glow->SetVisibility(false);
	SetActorTickEnabled(false);

	if (PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}
	AABHollowApe::ReportNoise(this, GetActorLocation(), NoiseRadius);

	if (AABHuntGameMode* GM = GetWorld()->GetAuthGameMode<AABHuntGameMode>())
	{
		GM->OnOreCollected(By);
	}
}
