#include "Core/ABPlayerController.h"
#include "Core/ABNetDebug.h"
#include "ApeBelow.h"

void AABPlayerController::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogApeBelow, Log, TEXT("[%s] AABPlayerController::BeginPlay %s (role %s, local %s)"),
		*ABNetDebug::NetModeToString(GetWorld()),
		*GetName(),
		*ABNetDebug::RoleToString(GetLocalRole()),
		IsLocalController() ? TEXT("yes") : TEXT("no"));
}
