#include "Game/ABHuntGameMode.h"
#include "Game/ABAssets.h"
#include "Game/ABGameContent.h"
#include "Game/ABOrePickup.h"
#include "AI/ABHollowApe.h"
#include "Player/ABVRPawn.h"
#include "ApeBelow.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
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

	const UABGameContent& Content = UABGameContent::Get();
	AmbientSound = UABGameContent::Load(Content.CaveAmbience);
	WinSound = UABGameContent::Load(Content.WinSting);
	if (AmbientSound)
	{
		UGameplayStatics::SpawnSound2D(this, AmbientSound, Content.CaveAmbienceVolume);
	}

	UE_LOG(LogApeBelow, Log, TEXT("Hunt round started: %d glowstones to find"), OreRequired);

	// Once the runtime navmesh has built, check every goal is reachable (log only).
	FTimerHandle NavCheck;
	GetWorldTimerManager().SetTimer(NavCheck, this, &AABHuntGameMode::LogReachability, 10.f, false);

	// -ABHuntTest: automated smoke test. Wakes the Hollow fast, makes a noise at the player
	// and takes screenshots, so a headless run shows the whole hunt -> catch -> restart loop.
	if (FParse::Param(FCommandLine::Get(), TEXT("ABHuntWinTest")))
	{
		RunWinTest();
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("ABHuntTest")))
	{
		UE_LOG(LogApeBelow, Log, TEXT("ABHuntTest: smoke test mode"));
		for (TActorIterator<AABHollowApe> It(GetWorld()); It; ++It)
		{
			It->WakeDelay = 4.f;
		}
		FTimerHandle Shot1, Noise, Shot2;
		GetWorldTimerManager().SetTimer(Shot1, [this]() { if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->ConsoleCommand(TEXT("HighResShot 1280x720")); } }, 3.f, false);
		GetWorldTimerManager().SetTimer(Noise, [this]()
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (APawn* P = PC->GetPawn())
				{
					UE_LOG(LogApeBelow, Log, TEXT("ABHuntTest: loud noise at the player"));
					AABHollowApe::ReportNoise(this, P->GetActorLocation(), 100000.f);
				}
			}
		}, 8.f, false);
		GetWorldTimerManager().SetTimer(Shot2, [this]() { if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->ConsoleCommand(TEXT("HighResShot 1280x720")); } }, 4.f, true);
		FTimerHandle Trace;
		GetWorldTimerManager().SetTimer(Trace, [this]()
		{
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			for (TActorIterator<AABHollowApe> It(GetWorld()); It; ++It)
			{
				const float Dist = PC && PC->GetPawn() ? FVector::Dist(PC->GetPawn()->GetActorLocation(), It->GetActorLocation()) / 100.f : -1.f;
				UE_LOG(LogApeBelow, Log, TEXT("ABHuntTest: Hollow at %s, %s, speed %.0f, %.1f m from player"),
					*It->GetActorLocation().ToCompactString(), *UEnum::GetValueAsString(It->GetHollowState()), It->GetVelocity().Size(), Dist);
			}
		}, 2.f, true);
	}
}

void AABHuntGameMode::RunWinTest()
{
	// -ABHuntWinTest: look at the avatar from outside, then take every glowstone and step onto the lift.
	UE_LOG(LogApeBelow, Log, TEXT("ABHuntWinTest: start"));
	for (TActorIterator<AABHollowApe> It(GetWorld()); It; ++It)
	{
		It->Freeze();
	}
	FTimerHandle Cam, Shot, Collect, Exit, Shot2;
	GetWorldTimerManager().SetTimer(Cam, [this]()
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		AABVRPawn* Pawn = PC ? Cast<AABVRPawn>(PC->GetPawn()) : nullptr;
		if (!Pawn)
		{
			return;
		}
		const FTransform Eye = Pawn->GetEyeTransform();
		const FVector Fwd = Eye.GetRotation().GetForwardVector().GetSafeNormal2D();
		const FVector CamLoc = Eye.GetLocation() + Fwd * 160.f + FVector(0.f, 0.f, 10.f);
		ACameraActor* CamActor = GetWorld()->SpawnActor<ACameraActor>(CamLoc, (Eye.GetLocation() - FVector(0.f, 0.f, 25.f) - CamLoc).Rotation());
		PC->SetViewTarget(CamActor);
		UE_LOG(LogApeBelow, Log, TEXT("ABHuntWinTest: outside view of the avatar"));
	}, 2.f, false);
	GetWorldTimerManager().SetTimer(Shot, [this]() { if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->ConsoleCommand(TEXT("HighResShot 1280x720")); } }, 3.f, false);
	GetWorldTimerManager().SetTimer(Collect, [this]()
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (PC)
		{
			PC->SetViewTarget(PC->GetPawn());
		}
		for (TActorIterator<AABOrePickup> It(GetWorld()); It; ++It)
		{
			OnOreCollected(PC ? PC->GetPawn() : nullptr);
		}
	}, 4.f, false);
	GetWorldTimerManager().SetTimer(Exit, [this]()
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		OnPlayerAtExit(PC ? PC->GetPawn() : nullptr);
	}, 6.f, false);
	GetWorldTimerManager().SetTimer(Shot2, [this]() { if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->ConsoleCommand(TEXT("HighResShot 1280x720")); } }, 7.f, false);
}

void AABHuntGameMode::LogReachability()
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Nav || !PC || !PC->GetPawn())
	{
		UE_LOG(LogApeBelow, Warning, TEXT("Reachability: no navigation system or player"));
		return;
	}
	FVector From = PC->GetPawn()->GetActorLocation();
	FNavLocation Projected;
	if (Nav->ProjectPointToNavigation(From, Projected, FVector(300.f, 300.f, 400.f)))
	{
		From = Projected.Location;
	}
	else
	{
		UE_LOG(LogApeBelow, Warning, TEXT("Reachability: player start is not on the navmesh (navmesh built: %s)"),
			Nav->GetDefaultNavDataInstance() ? TEXT("yes") : TEXT("no"));
	}
	auto Check = [&](const AActor* Goal)
	{
		UNavigationPath* Path = Nav->FindPathToLocationSynchronously(GetWorld(), From, Goal->GetActorLocation());
		const bool bOk = Path && Path->IsValid() && !Path->IsPartial();
		UE_LOG(LogApeBelow, Log, TEXT("Reachability: %s %s (%.0f m)"), *Goal->GetActorNameOrLabel(),
			bOk ? TEXT("OK") : TEXT("UNREACHABLE"), Path ? Path->GetPathLength() / 100.f : -1.f);
	};
	for (TActorIterator<AABOrePickup> It(GetWorld()); It; ++It) { Check(*It); }
	for (TActorIterator<AABHollowApe> It(GetWorld()); It; ++It) { Check(*It); }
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
		if (FParse::Param(FCommandLine::Get(), TEXT("ABHuntTest")))
		{
			FTimerHandle Shot;
			GetWorldTimerManager().SetTimer(Shot, [this]() { if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->ConsoleCommand(TEXT("HighResShot 1280x720")); } }, 0.25f, false);
		}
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

	// Fade most of the way (not fully) so the result text stays readable in the headset.
	auto FadeAll = [this](const FColor& To, float Alpha, float Time)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				PC->ClientSetCameraFade(true, To, FVector2D(0.f, Alpha), Time);
			}
		}
	};

	if (Result == EABRoundState::Won)
	{
		if (WinSound)
		{
			UGameplayStatics::SpawnSound2D(this, WinSound);
		}
		FadeAll(FColor(170, 200, 230), 0.75f, 3.f);
		Broadcast(TEXT("YOU ESCAPED\nwith every glowstone."), RestartDelay, FLinearColor(0.2f, 0.6f, 0.25f));
	}
	else
	{
		// Let the jumpscare land before the screen goes.
		const int32 Got = OreCollected;
		FTimerHandle After;
		GetWorldTimerManager().SetTimer(After, [this, FadeAll, Got]()
		{
			FadeAll(FColor(20, 0, 0), 0.9f, 1.f);
			Broadcast(FString::Printf(TEXT("THE HOLLOW GOT YOU\n%d / %d glowstones"), Got, OreRequired), RestartDelay, FLinearColor(1.f, 0.15f, 0.1f));
		}, 1.4f, false);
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
