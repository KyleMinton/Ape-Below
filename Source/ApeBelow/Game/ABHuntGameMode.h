#pragma once

#include "CoreMinimal.h"
#include "Core/ABGameMode.h"
#include "ABHuntGameMode.generated.h"

class AABHollowApe;
class USoundBase;

UENUM(BlueprintType)
enum class EABRoundState : uint8
{
	Playing,
	Won,
	Lost
};

/**
 * Phase 1 horror loop for the cave test level:
 * collect every glowstone in the cave, get back to the lift, don't get caught by the Hollow.
 * Caught = round lost; back at the lift with all stones = round won. Either way the level restarts.
 */
UCLASS()
class APEBELOW_API AABHuntGameMode : public AABGameMode
{
	GENERATED_BODY()

public:
	AABHuntGameMode();

	virtual void BeginPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	void OnOreCollected(APawn* Collector);
	void OnPlayerAtExit(APawn* Player);
	void OnPlayerCaught(APawn* Victim, AABHollowApe* Hollow);

	UFUNCTION(BlueprintPure, Category = "Ape Below|Hunt")
	int32 GetOreCollected() const { return OreCollected; }

	UFUNCTION(BlueprintPure, Category = "Ape Below|Hunt")
	int32 GetOreRequired() const { return OreRequired; }

	UFUNCTION(BlueprintPure, Category = "Ape Below|Hunt")
	EABRoundState GetRoundState() const { return RoundState; }

	/** Seconds from a win or loss to the level restarting. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Hunt")
	float RestartDelay = 6.f;

private:
	void EndRound(EABRoundState Result, APawn* Player);
	void RestartRound();
	void Broadcast(const FString& Message, float Duration, const FLinearColor& Color);
	void PushObjective();
	void LogReachability();
	void RunWinTest();

	EABRoundState RoundState = EABRoundState::Playing;
	int32 OreCollected = 0;
	int32 OreRequired = 0;
	float LastExitNagTime = -100.f;

	UPROPERTY(Transient) TObjectPtr<USoundBase> AmbientSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> WinSound;

	FTimerHandle RestartTimer;
};
