#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ABGameState.generated.h"

/**
 * Shared world state, written by the server and replicated to everyone:
 * power per area, active world events, timers (later phases).
 */
UCLASS()
class APEBELOW_API AABGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
};
