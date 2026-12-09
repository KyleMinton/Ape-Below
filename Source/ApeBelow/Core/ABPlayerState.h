#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ABPlayerState.generated.h"

/**
 * Public per-player state, replicated to everyone. Will own the
 * inventory and progression components (server writes only).
 */
UCLASS()
class APEBELOW_API AABPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
};
