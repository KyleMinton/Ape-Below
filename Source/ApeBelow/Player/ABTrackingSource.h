#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ABTrackingSource.generated.h"

UENUM(BlueprintType)
enum class EABHand : uint8
{
	Left,
	Right
};

USTRUCT(BlueprintType)
struct FABHandInput
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Tracking")
	float Grip = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Tracking")
	float Trigger = 0.f;
};

/**
 * Where the head and hands are, independent of where the data comes from.
 * Locomotion and interaction read ONLY from this, never from the headset
 * directly, so they can run with a simulated source (no headset) or in tests.
 *
 * All transforms are in tracking space: relative to the pawn's VR origin,
 * which sits on the floor.
 */
UCLASS(Abstract, ClassGroup = (ApeBelow))
class APEBELOW_API UABTrackingSource : public UActorComponent
{
	GENERATED_BODY()

public:
	UABTrackingSource();

	virtual FTransform GetHeadTransform() const PURE_VIRTUAL(UABTrackingSource::GetHeadTransform, return FTransform::Identity;);
	virtual FTransform GetHandTransform(EABHand Hand) const PURE_VIRTUAL(UABTrackingSource::GetHandTransform, return FTransform::Identity;);

	/** False when a controller has lost tracking (e.g. out of camera view). */
	virtual bool IsHandTracked(EABHand Hand) const { return true; }

	float GetGrip(EABHand Hand) const { return GetInput(Hand).Grip; }
	float GetTrigger(EABHand Hand) const { return GetInput(Hand).Trigger; }

	void SetGrip(EABHand Hand, float Value) { GetInput(Hand).Grip = FMath::Clamp(Value, 0.f, 1.f); }
	void SetTrigger(EABHand Hand, float Value) { GetInput(Hand).Trigger = FMath::Clamp(Value, 0.f, 1.f); }

protected:
	const FABHandInput& GetInput(EABHand Hand) const { return Hand == EABHand::Left ? LeftInput : RightInput; }
	FABHandInput& GetInput(EABHand Hand) { return Hand == EABHand::Left ? LeftInput : RightInput; }

	UPROPERTY(VisibleInstanceOnly, Category = "Tracking")
	FABHandInput LeftInput;

	UPROPERTY(VisibleInstanceOnly, Category = "Tracking")
	FABHandInput RightInput;
};
