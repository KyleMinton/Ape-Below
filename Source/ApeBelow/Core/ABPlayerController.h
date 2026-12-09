#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ABPlayerController.generated.h"

/**
 * Exists on the server and on its owning client only.
 * Routes input, owns UI, and sends client-to-server requests.
 */
UCLASS()
class APEBELOW_API AABPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
};
