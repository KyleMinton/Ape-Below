#include "Core/ABGameMode.h"
#include "Core/ABGameState.h"
#include "Core/ABPlayerController.h"
#include "Core/ABPlayerState.h"
#include "Core/ABNetDebug.h"
#include "ApeBelow.h"

AABGameMode::AABGameMode()
{
	GameStateClass = AABGameState::StaticClass();
	PlayerStateClass = AABPlayerState::StaticClass();
	PlayerControllerClass = AABPlayerController::StaticClass();
	// DefaultPawnClass stays ADefaultPawn until AABVRPawn exists (milestone 6).
}

void AABGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	UE_LOG(LogApeBelow, Log, TEXT("[%s] PostLogin: %s (players now: %d)"),
		*ABNetDebug::NetModeToString(GetWorld()),
		*GetNameSafe(NewPlayer),
		GetNumPlayers());
}

void AABGameMode::Logout(AController* Exiting)
{
	UE_LOG(LogApeBelow, Log, TEXT("[%s] Logout: %s"),
		*ABNetDebug::NetModeToString(GetWorld()),
		*GetNameSafe(Exiting));
	Super::Logout(Exiting);
}
