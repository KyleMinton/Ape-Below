#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ABGibbonAvatarComponent.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/**
 * Draws the gibbon player avatar from head and hand positions, without a skeleton:
 * head follows the HMD, torso hangs under it facing the body's yaw, hands follow the
 * (surface-stopped) hand positions, and a stretchy arm segment joins shoulder to wrist.
 *
 * The parts are ordinary mesh components on BP_ABVRPawn (AvatarTorso, AvatarHead, AvatarHandL/R,
 * AvatarArmL/R), so they show in the Blueprint viewport in a standing rest pose and their mesh and
 * materials can be changed there. Pivots: torso at the neck, head at its centre, hands at the palm
 * with fingers along +X, arm 100 cm along +X. A part with no mesh is simply not drawn; with no hand
 * meshes the pawn shows its sphere hands instead.
 */
UCLASS(ClassGroup = (ApeBelow), meta = (BlueprintSpawnableComponent))
class APEBELOW_API UABGibbonAvatarComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UABGibbonAvatarComponent();

	/** Hand the component the mesh parts it drives. Any may be null. */
	void SetParts(UStaticMeshComponent* Torso, UStaticMeshComponent* Head, UStaticMeshComponent* HandL, UStaticMeshComponent* HandR, UStaticMeshComponent* ArmL, UStaticMeshComponent* ArmR);

	/** Pose the parts standing on this component's origin (the floor), for the Blueprint viewport. */
	void ApplyRestPose();

	/** Switch the parts to world-space placement for play. Call once at BeginPlay, before anything
	 *  moves them: how far each part was moved in the Blueprint is kept as an offset. */
	void StartTracking();

	/** Place the body for this frame. All inputs in world space. */
	void UpdateAvatar(const FTransform& Head, const FVector& LeftHandPos, const FQuat& LeftHandRot, const FVector& RightHandPos, const FQuat& RightHandRot, float DeltaSeconds);

	/** True when the hand meshes loaded (the pawn then hides its debug spheres). */
	bool HasHands() const { return bHasHands; }

	/** Scale of the whole avatar. 1 = the 1.8 m arm-span source model. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	float AvatarScale = 1.f;

	/** How far the neck sits below the eyes, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	float NeckDrop = 20.f;

	/** How far the head centre sits behind the eyes, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	float HeadBack = 7.f;

	/** Shoulder position relative to the neck (Y is half the shoulder width), cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	FVector ShoulderOffset = FVector(-2.f, 19.f, -10.f);

	/** Wrist position behind the palm along the hand's forward axis, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	float WristBack = 10.f;

	/** Extra rotation applied to the hand meshes on top of the controller rotation. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	FRotator LeftHandRotationOffset = FRotator(0.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	FRotator RightHandRotationOffset = FRotator(0.f, 0.f, 0.f);

	/** Eye height of the standing rest pose shown in the Blueprint viewport, cm above the floor. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	float RestEyeHeight = 150.f;

	/** The local player doesn't see their own head (it would fill the view). */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	bool bHideHeadForOwner = true;

private:
	/** Part order in the arrays below. */
	enum EPart { Torso, HeadPart, HandL, HandR, ArmL, ArmR, NumParts };

	/** Where each part goes for this head/hand pose (no Blueprint offsets applied). */
	void ComputePose(const FTransform& Head, const FVector& LeftHandPos, const FQuat& LeftHandRot, const FVector& RightHandPos, const FQuat& RightHandRot, const FQuat& BodyRot, FTransform (&Out)[NumParts]) const;
	void ComputeRestPose(FTransform (&Out)[NumParts]) const;
	UStaticMeshComponent* GetPart(int32 Index) const;

	/** How far each part was moved/turned/scaled from the rest pose in the Blueprint; kept in play. */
	FTransform PartOffsets[NumParts];

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TorsoMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> HandMeshL;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> HandMeshR;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ArmMeshL;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ArmMeshR;

	float BodyYaw = 0.f;
	bool bYawInitialised = false;
	bool bHasHands = false;
};
