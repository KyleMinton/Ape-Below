#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ABGameMode.generated.h"

/**
 * Server-only rules for the seamless world: spawning, area access,
 * rewards, rejoin-location validation (later phases).
 * Never exists on clients, so never put client-visible state here.
 */
UCLASS()
class APEBELOW_API AABGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AABGameMode();

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
};
