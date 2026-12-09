#pragma once

#include "CoreMinimal.h"
#include "Player/ABTrackingSource.h"
#include "ABSimulatedTrackingSource.generated.h"

/**
 * Developer test harness: fakes a head and two hands with mouse and keyboard
 * so locomotion can be tested without a headset. NOT a player movement mode.
 *
 * Controls (Play In Editor, click into the viewport first):
 *   Mouse (no button)          look around
 *   Hold LMB / RMB + mouse     move left / right hand up-down and left-right
 *   Hold LMB / RMB + W / S     move that hand forward / back
 *   Hold LMB / RMB + G         grip that hand while G is held
 *   R                          reset both hands
 */
UCLASS(ClassGroup = (ApeBelow), meta = (BlueprintSpawnableComponent))
class APEBELOW_API UABSimulatedTrackingSource : public UABTrackingSource
{
	GENERATED_BODY()

public:
	UABSimulatedTrackingSource();

	/** Read mouse/keyboard and update the fake head and hands. Called by AABVRPawn::Tick. */
	void UpdateSimulation(float DeltaTime);

	virtual FTransform GetHeadTransform() const override;
	virtual FTransform GetHandTransform(EABHand Hand) const override;

	UFUNCTION(BlueprintCallable, Category = "Tracking")
	void ResetHands();

	/** Standing eye height above the floor, cm. */
	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	float HeadHeight = 160.f;

	/** Hand rest positions relative to the head, in the head's yaw frame (X forward, Y right, Z up), cm. */
	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	FVector LeftHandRest = FVector(35.f, -25.f, -45.f);

	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	FVector RightHandRest = FVector(35.f, 25.f, -45.f);

	/** cm moved per unit of mouse delta. */
	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	float HandMouseSpeed = 1.0f;

	/** cm per second for W/S forward/back. */
	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	float HandDepthSpeed = 100.f;

	/** Degrees per unit of mouse delta. */
	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	float LookSpeed = 1.5f;

	/** Hands can't go farther than this from the head, cm. */
	UPROPERTY(EditAnywhere, Category = "Simulated Tracking")
	float MaxReach = 90.f;

private:
	FVector HeadLocation() const { return FVector(0.f, 0.f, HeadHeight); }
	FRotator YawOnly() const { return FRotator(0.f, HeadYaw, 0.f); }

	float HeadYaw = 0.f;
	float HeadPitch = 0.f;
	FVector LeftHandLocal = FVector::ZeroVector;
	FVector RightHandLocal = FVector::ZeroVector;
};
