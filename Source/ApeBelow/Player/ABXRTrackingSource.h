#pragma once

#include "CoreMinimal.h"
#include "Player/ABTrackingSource.h"
#include "ABXRTrackingSource.generated.h"

class UCameraComponent;
class UMotionControllerComponent;

/** Tracking from a real headset through OpenXR (camera + motion controllers). */
UCLASS(ClassGroup = (ApeBelow), meta = (BlueprintSpawnableComponent))
class APEBELOW_API UABXRTrackingSource : public UABTrackingSource
{
	GENERATED_BODY()

public:
	void Initialize(UCameraComponent* InCamera, UMotionControllerComponent* InLeft, UMotionControllerComponent* InRight);

	virtual FTransform GetHeadTransform() const override;
	virtual FTransform GetHandTransform(EABHand Hand) const override;
	virtual bool IsHandTracked(EABHand Hand) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UMotionControllerComponent> LeftController;

	UPROPERTY(Transient)
	TObjectPtr<UMotionControllerComponent> RightController;
};
