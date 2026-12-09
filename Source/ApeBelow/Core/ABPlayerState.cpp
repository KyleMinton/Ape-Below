#include "Core/ABPlayerState.h"
#include "Core/ABNetDebug.h"
#include "ApeBelow.h"

void AABPlayerState::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogApeBelow, Log, TEXT("[%s] AABPlayerState::BeginPlay %s (role %s)"),
		*ABNetDebug::NetModeToString(GetWorld()),
		*GetPlayerName(),
		*ABNetDebug::RoleToString(GetLocalRole()));
}
