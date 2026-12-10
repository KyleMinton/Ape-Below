#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ABExitLift.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;

/**
 * The way out: a lit platform under a shaft. Standing on it with every glowstone wins the round.
 */
UCLASS()
class APEBELOW_API AABExitLift : public AActor
{
	GENERATED_BODY()

public:
	AABExitLift();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Horizontal radius of the trigger area, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Exit")
	float Radius = 170.f;

	/** Height of the trigger area above the platform, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Exit")
	float Height = 350.f;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> Platform;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> RopeL;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> RopeR;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> Lantern;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UTextRenderComponent> Sign;

private:
	float Phase = 0.f;
};
