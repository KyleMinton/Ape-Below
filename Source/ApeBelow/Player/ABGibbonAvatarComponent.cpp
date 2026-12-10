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

UStaticMeshComponent* UABGibbonAvatarComponent::GetPart(int32 Index) const
{
	switch (Index)
	{
	case Torso: return TorsoMesh;
	case HeadPart: return HeadMesh;
	case HandL: return HandMeshL;
	case HandR: return HandMeshR;
	case ArmL: return ArmMeshL;
	case ArmR: return ArmMeshR;
	default: return nullptr;
	}
}

void UABGibbonAvatarComponent::ComputeRestPose(FTransform (&Out)[NumParts]) const
{
	// Standing on this component's origin, looking down +X, hands reaching forward.
	const FTransform Head(FVector(0.f, 0.f, RestEyeHeight * AvatarScale));
	const float HandZ = (RestEyeHeight - 45.f) * AvatarScale;
	ComputePose(Head,
		FVector(38.f * AvatarScale, -26.f * AvatarScale, HandZ), FQuat::Identity,
		FVector(38.f * AvatarScale, 26.f * AvatarScale, HandZ), FQuat::Identity,
		FQuat::Identity, Out);
}

void UABGibbonAvatarComponent::ApplyRestPose()
{
	FTransform Rest[NumParts];
	ComputeRestPose(Rest);
	for (int32 i = 0; i < NumParts; ++i)
	{
		if (UStaticMeshComponent* Part = GetPart(i))
		{
			Part->SetRelativeTransform(Rest[i]);
		}
	}
}

void UABGibbonAvatarComponent::StartTracking()
{
	// The parts start where the Blueprint put them. Compare with the rest pose built from the
	// C++ defaults (what the parts were created at) to get each part's hand-placed offset.
	FTransform Rest[NumParts];
	GetDefault<UABGibbonAvatarComponent>()->ComputeRestPose(Rest);
	for (int32 i = 0; i < NumParts; ++i)
	{
		UStaticMeshComponent* Part = GetPart(i);
		if (!Part)
		{
			continue;
		}
		PartOffsets[i] = Part->GetRelativeTransform().GetRelativeTransform(Rest[i]);
		PartOffsets[i].NormalizeRotation();
		if (!PartOffsets[i].Equals(FTransform::Identity, 0.01f))
		{
			UE_LOG(LogApeBelow, Log, TEXT("Gibbon avatar: %s offset from rest %s"), *Part->GetName(), *PartOffsets[i].ToHumanReadableString());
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

	FTransform Pose[NumParts];
	ComputePose(Head, LeftHandPos, LeftHandRot, RightHandPos, RightHandRot, FRotator(0.f, BodyYaw, 0.f).Quaternion(), Pose);
	for (int32 i = 0; i < NumParts; ++i)
	{
		if (UStaticMeshComponent* Part = GetPart(i))
		{
			Part->SetWorldTransform(PartOffsets[i] * Pose[i]);
		}
	}
}

void UABGibbonAvatarComponent::ComputePose(const FTransform& Head, const FVector& LeftHandPos, const FQuat& LeftHandRot,
	const FVector& RightHandPos, const FQuat& RightHandRot, const FQuat& BodyRot, FTransform (&Out)[NumParts]) const
{
	const FVector S(AvatarScale);
	const FVector HeadPos = Head.GetLocation();
	const FVector Neck = HeadPos - FVector(0.f, 0.f, NeckDrop * AvatarScale) - BodyRot.GetForwardVector() * 4.f * AvatarScale;

	Out[Torso] = FTransform(BodyRot, Neck, S);
	Out[HeadPart] = FTransform(Head.GetRotation(), HeadPos - Head.GetRotation().GetForwardVector() * HeadBack * AvatarScale, S);

	auto PlaceHand = [&](int32 HandIndex, int32 ArmIndex, const FVector& HandPos, const FQuat& HandRot, const FRotator& Offset, float Side)
	{
		Out[HandIndex] = FTransform(HandRot * Offset.Quaternion(), HandPos, S);
		const FVector Shoulder = Neck + BodyRot.RotateVector(FVector(ShoulderOffset.X, ShoulderOffset.Y * Side, ShoulderOffset.Z) * AvatarScale);
		const FVector Wrist = HandPos - HandRot.GetForwardVector() * WristBack * AvatarScale;
		const FVector Span = Wrist - Shoulder;
		const float Length = FMath::Max(Span.Size(), 1.f);
		Out[ArmIndex] = FTransform(FRotationMatrix::MakeFromXZ(Span, BodyRot.GetUpVector()).ToQuat(), Shoulder, FVector(Length / 100.f, AvatarScale, AvatarScale));
	};
	PlaceHand(HandL, ArmL, LeftHandPos, LeftHandRot, LeftHandRotationOffset, -1.f);
	PlaceHand(HandR, ArmR, RightHandPos, RightHandRot, RightHandRotationOffset, 1.f);
}
