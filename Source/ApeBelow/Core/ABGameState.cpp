#include "Core/ABGameState.h"
#include "Core/ABNetDebug.h"
#include "ApeBelow.h"

void AABGameState::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogApeBelow, Log, TEXT("[%s] AABGameState::BeginPlay (role %s)"),
		*ABNetDebug::NetModeToString(GetWorld()),
		*ABNetDebug::RoleToString(GetLocalRole()));
}
