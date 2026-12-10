#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ABOrePickup.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USoundBase;

/**
 * A glowstone: a glowing crystal cluster the player takes by touching it with a hand.
 * Taking one makes a noise the Hollow can hear.
 */
UCLASS()
class APEBELOW_API AABOrePickup : public AActor
{
	GENERATED_BODY()

public:
	AABOrePickup();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Ape Below|Ore")
	bool IsCollected() const { return bCollected; }

	/** Hand (or head) distance that takes it, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Ore")
	float PickupRadius = 45.f;

	/** How far away the Hollow hears it being taken, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Ore")
	float NoiseRadius = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Ore")
	FLinearColor GlowColor = FLinearColor(0.2f, 0.85f, 1.f);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UPointLightComponent> Glow;

private:
	void Collect(APawn* By);

	UPROPERTY(Transient) TObjectPtr<USoundBase> PickupSound;
	bool bCollected = false;
	float Phase = 0.f;
};
