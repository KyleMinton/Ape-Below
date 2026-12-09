#include "Core/ABGameInstance.h"
#include "ApeBelow.h"

void UABGameInstance::Init()
{
	Super::Init();
	UE_LOG(LogApeBelow, Log, TEXT("UABGameInstance::Init"));
}

void UABGameInstance::Shutdown()
{
	UE_LOG(LogApeBelow, Log, TEXT("UABGameInstance::Shutdown"));
	Super::Shutdown();
}
