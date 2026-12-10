#include "Game/ABHuntGameMode.h"
#include "Game/ABAssets.h"
#include "Game/ABOrePickup.h"
#include "AI/ABHollowApe.h"
#include "Player/ABVRPawn.h"
#include "ApeBelow.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AABHuntGameMode::AABHuntGameMode()
{
	// Use the Blueprint pawn (it has the input assets and locomotion settings assigned).
	static ConstructorHelpers::FClassFinder<APawn> PawnBP(TEXT("/Game/ApeBelow/Core/BP_ABVRPawn"));
	if (PawnBP.Succeeded())
	{
		DefaultPawnClass = PawnBP.Class;
	}
}

void AABHuntGameMode::BeginPlay()
{
	Super::BeginPlay();

	OreRequired = 0;
	for (TActorIterator<AABOrePickup> It(GetWorld()); It; ++It)
	{
		++OreRequired;
	}

	AmbientSound = ABAssets::LoadSound(TEXT("/Game/ApeBelow/Audio/S_CaveAmbience.S_CaveAmbience"));
	WinSound = ABAssets::LoadSound(TEXT("/Game/ApeBelow/Audio/S_Win.S_Win"));
	if (AmbientSound)
	{
		UGameplayStatics::SpawnSound2D(this, AmbientSound, 0.6f);
	}

	UE_LOG(LogApeBelow, Log, TEXT("Hunt round started: %d glowstones to find"), OreRequired);
}

void AABHuntGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	if (NewPlayer)
	{
		NewPlayer->ClientSetCameraFade(true, FColor::Black, FVector2D(1.f, 0.f), 2.5f);
	}

	FTimerHandle Intro;
	GetWorldTimerManager().SetTimer(Intro, [this]()
	{
		Broadcast(FString::Printf(TEXT("Find the %d glowstones.\nTouch them to take them.\nSlapping hard is LOUD.\nSomething down here listens."), OreRequired), 9.f, FLinearColor(0.85f, 0.9f, 1.f));
		PushObjective();
	}, 1.f, false);
}

void AABHuntGameMode::OnOreCollected(APawn* Collector)
{
	if (RoundState != EABRoundState::Playing)
	{
		return;
	}
	++OreCollected;
	PushObjective();
	UE_LOG(LogApeBelow, Log, TEXT("Glowstone %d/%d"), OreCollected, OreRequired);

	if (OreCollected >= OreRequired)
	{
		Broadcast(TEXT("That's all of them.\nGet back to the lift!"), 6.f, FLinearColor(0.4f, 1.f, 0.6f));
		// The cave answers: wake the Hollow and send it toward the player.
		for (TActorIterator<AABHollowApe> It(GetWorld()); It; ++It)
		{
			It->WakeUp();
		}
		if (Collector)
		{
			AABHollowApe::ReportNoise(this, Collector->GetActorLocation(), 100000.f);
		}
	}
	else
	{
		Broadcast(FString::Printf(TEXT("Glowstone %d / %d"), OreCollected, OreRequired), 2.5f, FLinearColor(0.4f, 0.9f, 1.f));
	}
}

void AABHuntGameMode::OnPlayerAtExit(APawn* Player)
{
	if (RoundState != EABRoundState::Playing)
	{
		return;
	}
	if (OreCollected >= OreRequired)
	{
		EndRound(EABRoundState::Won, Player);
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastExitNagTime > 8.f)
	{
		LastExitNagTime = Now;
		Broadcast(FString::Printf(TEXT("The lift won't move.\n%d glowstones still out there."), OreRequired - OreCollected), 3.f, FLinearColor(1.f, 0.8f, 0.4f));
	}
}

void AABHuntGameMode::OnPlayerCaught(APawn* Victim, AABHollowApe* Hollow)
{
	if (RoundState == EABRoundState::Playing)
	{
		EndRound(EABRoundState::Lost, Victim);
	}
}

void AABHuntGameMode::EndRound(EABRoundState Result, APawn* Player)
{
	RoundState = Result;
	UE_LOG(LogApeBelow, Log, TEXT("Round over: %s"), Result == EABRoundState::Won ? TEXT("WON") : TEXT("LOST"));

	for (TActorIterator<AABHollowApe> It(GetWorld()); It; ++It)
	{
		if (Result == EABRoundState::Won)
		{
			It->Freeze();
		}
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			const FColor FadeTo = Result == EABRoundState::Won ? FColor(200, 230, 255) : FColor::Black;
			// Let the jumpscare land for a moment before the screen goes.
			PC->ClientSetCameraFade(true, FadeTo, FVector2D(0.f, 1.f), Result == EABRoundState::Won ? 4.f : 2.f);
		}
	}

	if (Result == EABRoundState::Won)
	{
		if (WinSound)
		{
			UGameplayStatics::SpawnSound2D(this, WinSound);
		}
		Broadcast(TEXT("YOU ESCAPED\nwith every glowstone."), RestartDelay, FLinearColor(0.5f, 1.f, 0.6f));
	}
	else
	{
		Broadcast(FString::Printf(TEXT("THE HOLLOW GOT YOU\n%d / %d glowstones"), OreCollected, OreRequired), RestartDelay, FLinearColor(1.f, 0.15f, 0.1f));
	}

	GetWorldTimerManager().SetTimer(RestartTimer, this, &AABHuntGameMode::RestartRound, RestartDelay, false);
}

void AABHuntGameMode::RestartRound()
{
	UE_LOG(LogApeBelow, Log, TEXT("Restarting hunt level"));
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void AABHuntGameMode::Broadcast(const FString& Message, float Duration, const FLinearColor& Color)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AABVRPawn* Pawn = It->Get() ? Cast<AABVRPawn>(It->Get()->GetPawn()) : nullptr)
		{
			Pawn->ShowMessage(Message, Duration, Color);
		}
	}
}

void AABHuntGameMode::PushObjective()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AABVRPawn* Pawn = It->Get() ? Cast<AABVRPawn>(It->Get()->GetPawn()) : nullptr)
		{
			Pawn->SetObjective(OreCollected, OreRequired);
		}
	}
}
