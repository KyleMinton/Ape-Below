#include "Player/ABSimulatedTrackingSource.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

UABSimulatedTrackingSource::UABSimulatedTrackingSource()
{
	PrimaryComponentTick.bCanEverTick = false;
	ResetHands();
}

void UABSimulatedTrackingSource::ResetHands()
{
	LeftHandLocal = LeftHandRest;
	RightHandLocal = RightHandRest;
}

void UABSimulatedTrackingSource::UpdateSimulation(float DeltaTime)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Pawn->GetController<APlayerController>() : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	float MouseX = 0.f, MouseY = 0.f;
	PC->GetInputMouseDelta(MouseX, MouseY);

	const bool bLeft = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	const bool bRight = PC->IsInputKeyDown(EKeys::RightMouseButton);

	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		ResetHands();
	}

	if (!bLeft && !bRight)
	{
		HeadYaw += MouseX * LookSpeed;
		HeadPitch = FMath::Clamp(HeadPitch + MouseY * LookSpeed, -80.f, 80.f);
	}

	float Depth = 0.f;
	if (PC->IsInputKeyDown(EKeys::W)) { Depth += 1.f; }
	if (PC->IsInputKeyDown(EKeys::S)) { Depth -= 1.f; }

	const FVector Delta(Depth * HandDepthSpeed * DeltaTime, MouseX * HandMouseSpeed, MouseY * HandMouseSpeed);

	if (bLeft)
	{
		LeftHandLocal = (LeftHandLocal + Delta).GetClampedToMaxSize(MaxReach);
	}
	if (bRight)
	{
		RightHandLocal = (RightHandLocal + Delta).GetClampedToMaxSize(MaxReach);
	}
}

FTransform UABSimulatedTrackingSource::GetHeadTransform() const
{
	return FTransform(FRotator(HeadPitch, HeadYaw, 0.f), HeadLocation());
}

FTransform UABSimulatedTrackingSource::GetHandTransform(EABHand Hand) const
{
	const FVector& Local = (Hand == EABHand::Left) ? LeftHandLocal : RightHandLocal;
	return FTransform(YawOnly(), HeadLocation() + YawOnly().RotateVector(Local));
}
