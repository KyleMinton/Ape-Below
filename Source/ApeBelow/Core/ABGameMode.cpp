#include "Core/ABGameMode.h"
#include "Core/ABGameState.h"
#include "Core/ABPlayerController.h"
#include "Core/ABPlayerState.h"
#include "Core/ABNetDebug.h"
#include "Player/ABVRPawn.h"
#include "ApeBelow.h"

AABGameMode::AABGameMode()
{
	GameStateClass = AABGameState::StaticClass();
	PlayerStateClass = AABPlayerState::StaticClass();
	PlayerControllerClass = AABPlayerController::StaticClass();
	// Use BP_ABGameMode (a Blueprint child) to swap in BP_ABVRPawn with input assets assigned.
	DefaultPawnClass = AABVRPawn::StaticClass();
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
