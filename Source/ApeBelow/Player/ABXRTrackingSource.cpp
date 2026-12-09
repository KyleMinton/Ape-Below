#include "Player/ABXRTrackingSource.h"
#include "Camera/CameraComponent.h"
#include "MotionControllerComponent.h"

void UABXRTrackingSource::Initialize(UCameraComponent* InCamera, UMotionControllerComponent* InLeft, UMotionControllerComponent* InRight)
{
	Camera = InCamera;
	LeftController = InLeft;
	RightController = InRight;
}

FTransform UABXRTrackingSource::GetHeadTransform() const
{
	// The camera is attached to the VR origin, so its relative transform is tracking space.
	return Camera ? Camera->GetRelativeTransform() : FTransform::Identity;
}

FTransform UABXRTrackingSource::GetHandTransform(EABHand Hand) const
{
	const UMotionControllerComponent* Controller = (Hand == EABHand::Left) ? LeftController.Get() : RightController.Get();
	return Controller ? Controller->GetRelativeTransform() : FTransform::Identity;
}

bool UABXRTrackingSource::IsHandTracked(EABHand Hand) const
{
	const UMotionControllerComponent* Controller = (Hand == EABHand::Left) ? LeftController.Get() : RightController.Get();
	return Controller && Controller->IsTracked();
}
