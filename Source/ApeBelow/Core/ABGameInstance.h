#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "ABGameInstance.generated.h"

/**
 * One per running game (client, listen server or dedicated server).
 * Survives map and server changes. Session handling lives in
 * UABSessionSubsystem (a GameInstance subsystem, Phase 2).
 */
UCLASS()
class APEBELOW_API UABGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;
};
