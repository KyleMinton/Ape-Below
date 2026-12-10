#include "Player/ABGibbonAvatarComponent.h"
#include "Game/ABAssets.h"
#include "ApeBelow.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"

UABGibbonAvatarComponent::UABGibbonAvatarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UStaticMeshComponent* UABGibbonAvatarComponent::MakePart(const TCHAR* Name, UStaticMesh* Mesh)
{
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner(), Name);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(false);
	Part->SetupAttachment(this);
	Part->SetUsingAbsoluteLocation(true);
	Part->SetUsingAbsoluteRotation(true);
	Part->SetUsingAbsoluteScale(true);
	Part->RegisterComponent();
	// Vertex-coloured meshes: give them the master material if it exists.
	if (LoadObject<UMaterialInterface>(nullptr, ABAssets::MasterMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		ABAssets::ApplyColor(Part, FLinearColor::White);
	}
	return Part;
}

void UABGibbonAvatarComponent::BeginPlay()
{
	Super::BeginPlay();

	const TCHAR* Dir = TEXT("/Game/ApeBelow/Characters/Gibbon/");
	auto Load = [Dir](const TCHAR* Asset)
	{
		return ABAssets::LoadMesh(*FString::Printf(TEXT("%s%s.%s"), Dir, Asset, Asset));
	};

	TorsoMesh = MakePart(TEXT("AvatarTorso"), Load(TEXT("SM_GibbonTorso")));
	HeadMesh = MakePart(TEXT("AvatarHead"), Load(TEXT("SM_GibbonHead")));
	HandMeshL = MakePart(TEXT("AvatarHandL"), Load(TEXT("SM_GibbonHand_L")));
	HandMeshR = MakePart(TEXT("AvatarHandR"), Load(TEXT("SM_GibbonHand_R")));
	UStaticMesh* Arm = Load(TEXT("SM_GibbonArm"));
	ArmMeshL = MakePart(TEXT("AvatarArmL"), Arm);
	ArmMeshR = MakePart(TEXT("AvatarArmR"), Arm);

	if (HeadMesh && bHideHeadForOwner)
	{
		HeadMesh->SetOwnerNoSee(true);
	}
	bHasHands = HandMeshL && HandMeshR;
	UE_LOG(LogApeBelow, Log, TEXT("Gibbon avatar: torso %d head %d hands %d arms %d"),
		TorsoMesh != nullptr, HeadMesh != nullptr, bHasHands, ArmMeshL != nullptr);
}

void UABGibbonAvatarComponent::UpdateAvatar(const FTransform& Head, const FVector& LeftHandPos, const FQuat& LeftHandRot,
	const FVector& RightHandPos, const FQuat& RightHandRot, float DeltaSeconds)
{
	const FVector S(AvatarScale);
	const FVector HeadPos = Head.GetLocation();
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
	const FQuat BodyRot = FRotator(0.f, BodyYaw, 0.f).Quaternion();

	const FVector Neck = HeadPos - FVector(0.f, 0.f, NeckDrop * AvatarScale) - BodyRot.GetForwardVector() * 4.f * AvatarScale;
	if (TorsoMesh)
	{
		TorsoMesh->SetWorldLocationAndRotation(Neck, BodyRot);
		TorsoMesh->SetWorldScale3D(S);
	}
	if (HeadMesh)
	{
		HeadMesh->SetWorldLocationAndRotation(HeadPos - Head.GetRotation().GetForwardVector() * HeadBack * AvatarScale, Head.GetRotation());
		HeadMesh->SetWorldScale3D(S);
	}

	auto PlaceHand = [&](UStaticMeshComponent* HandMesh, UStaticMeshComponent* ArmMesh, const FVector& HandPos, const FQuat& HandRot, const FRotator& Offset, float Side)
	{
		const FQuat Rot = HandRot * Offset.Quaternion();
		if (HandMesh)
		{
			HandMesh->SetWorldLocationAndRotation(HandPos, Rot);
			HandMesh->SetWorldScale3D(S);
		}
		if (ArmMesh)
		{
			const FVector Shoulder = Neck + BodyRot.RotateVector(FVector(ShoulderOffset.X, ShoulderOffset.Y * Side, ShoulderOffset.Z) * AvatarScale);
			const FVector Wrist = HandPos - HandRot.GetForwardVector() * WristBack * AvatarScale;
			const FVector Span = Wrist - Shoulder;
			const float Length = FMath::Max(Span.Size(), 1.f);
			ArmMesh->SetWorldLocationAndRotation(Shoulder, FRotationMatrix::MakeFromXZ(Span, BodyRot.GetUpVector()).ToQuat());
			ArmMesh->SetWorldScale3D(FVector(Length / 100.f, AvatarScale, AvatarScale));
		}
	};
	PlaceHand(HandMeshL, ArmMeshL, LeftHandPos, LeftHandRot, LeftHandRotationOffset, -1.f);
	PlaceHand(HandMeshR, ArmMeshR, RightHandPos, RightHandRot, RightHandRotationOffset, 1.f);
}
