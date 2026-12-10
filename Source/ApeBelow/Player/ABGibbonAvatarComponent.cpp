#include "Player/ABGibbonAvatarComponent.h"
#include "Game/ABAssets.h"
#include "ApeBelow.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

UABGibbonAvatarComponent::UABGibbonAvatarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UABGibbonAvatarComponent::SetParts(UStaticMeshComponent* Torso, UStaticMeshComponent* Head, UStaticMeshComponent* HandL,
	UStaticMeshComponent* HandR, UStaticMeshComponent* ArmL, UStaticMeshComponent* ArmR)
{
	TorsoMesh = Torso;
	HeadMesh = Head;
	HandMeshL = HandL;
	HandMeshR = HandR;
	ArmMeshL = ArmL;
	ArmMeshR = ArmR;
}

void UABGibbonAvatarComponent::ApplyRestPose()
{
	// Standing on this component's origin, looking down +X, hands reaching forward.
	const FTransform Head(FVector(0.f, 0.f, RestEyeHeight * AvatarScale));
	const float HandZ = (RestEyeHeight - 45.f) * AvatarScale;
	Pose(Head,
		FVector(38.f, -26.f, HandZ) * FVector(AvatarScale, AvatarScale, 1.f), FQuat::Identity,
		FVector(38.f, 26.f, HandZ) * FVector(AvatarScale, AvatarScale, 1.f), FQuat::Identity,
		FQuat::Identity, false);
}

void UABGibbonAvatarComponent::StartTracking()
{
	for (UStaticMeshComponent* Part : { TorsoMesh.Get(), HeadMesh.Get(), HandMeshL.Get(), HandMeshR.Get(), ArmMeshL.Get(), ArmMeshR.Get() })
	{
		if (!Part)
		{
			continue;
		}
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		// Keeps imported/assigned materials; only tints parts that have none.
		ABAssets::ApplyMaterials(Part, nullptr, FLinearColor::White);
	}
	if (HeadMesh && bHideHeadForOwner)
	{
		HeadMesh->SetOwnerNoSee(true);
	}
	bHasHands = HandMeshL && HandMeshR && HandMeshL->GetStaticMesh() && HandMeshR->GetStaticMesh();
	UE_LOG(LogApeBelow, Log, TEXT("Gibbon avatar: torso %d head %d hands %d arms %d"),
		TorsoMesh && TorsoMesh->GetStaticMesh(), HeadMesh && HeadMesh->GetStaticMesh(), bHasHands, ArmMeshL && ArmMeshL->GetStaticMesh());
}

void UABGibbonAvatarComponent::UpdateAvatar(const FTransform& Head, const FVector& LeftHandPos, const FQuat& LeftHandRot,
	const FVector& RightHandPos, const FQuat& RightHandRot, float DeltaSeconds)
{
	const FRotator HeadRot = Head.Rotator();

	// Body yaw lags the head, and catches up quickly when the head turns far.
	if (!bYawInitialised)
	{
		BodyYaw = HeadRot.Yaw;
		bYawInitialised = true;
	}
	const float YawDelta = FRotator::NormalizeAxis(HeadRot.Yaw - BodyYaw);
	const float Rate = FMath::Abs(YawDelta) > 50.f ? 8.f : 2.5f;
	BodyYaw = FRotator::NormalizeAxis(BodyYaw + YawDelta * FMath::Clamp(Rate * DeltaSeconds, 0.f, 1.f));

	Pose(Head, LeftHandPos, LeftHandRot, RightHandPos, RightHandRot, FRotator(0.f, BodyYaw, 0.f).Quaternion(), true);
}

void UABGibbonAvatarComponent::Pose(const FTransform& Head, const FVector& LeftHandPos, const FQuat& LeftHandRot,
	const FVector& RightHandPos, const FQuat& RightHandRot, const FQuat& BodyRot, bool bWorld)
{
	auto Place = [bWorld](UStaticMeshComponent* Part, const FVector& Location, const FQuat& Rotation, const FVector& Scale)
	{
		if (!Part)
		{
			return;
		}
		if (bWorld)
		{
			Part->SetWorldLocationAndRotation(Location, Rotation);
			Part->SetWorldScale3D(Scale);
		}
		else
		{
			Part->SetRelativeLocationAndRotation(Location, Rotation);
			Part->SetRelativeScale3D(Scale);
		}
	};

	const FVector S(AvatarScale);
	const FVector HeadPos = Head.GetLocation();
	const FVector Neck = HeadPos - FVector(0.f, 0.f, NeckDrop * AvatarScale) - BodyRot.GetForwardVector() * 4.f * AvatarScale;

	Place(TorsoMesh, Neck, BodyRot, S);
	Place(HeadMesh, HeadPos - Head.GetRotation().GetForwardVector() * HeadBack * AvatarScale, Head.GetRotation(), S);

	auto PlaceHand = [&](UStaticMeshComponent* HandMesh, UStaticMeshComponent* ArmMesh, const FVector& HandPos, const FQuat& HandRot, const FRotator& Offset, float Side)
	{
		Place(HandMesh, HandPos, HandRot * Offset.Quaternion(), S);
		const FVector Shoulder = Neck + BodyRot.RotateVector(FVector(ShoulderOffset.X, ShoulderOffset.Y * Side, ShoulderOffset.Z) * AvatarScale);
		const FVector Wrist = HandPos - HandRot.GetForwardVector() * WristBack * AvatarScale;
		const FVector Span = Wrist - Shoulder;
		const float Length = FMath::Max(Span.Size(), 1.f);
		Place(ArmMesh, Shoulder, FRotationMatrix::MakeFromXZ(Span, BodyRot.GetUpVector()).ToQuat(), FVector(Length / 100.f, AvatarScale, AvatarScale));
	};
	PlaceHand(HandMeshL, ArmMeshL, LeftHandPos, LeftHandRot, LeftHandRotationOffset, -1.f);
	PlaceHand(HandMeshR, ArmMeshR, RightHandPos, RightHandRot, RightHandRotationOffset, 1.f);
}
