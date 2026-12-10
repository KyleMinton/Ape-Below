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
 * Meshes come from ArtSource/GibbonAvatar (split by tools/split_avatar.py):
 * SM_GibbonTorso (origin at neck), SM_GibbonHead (origin at head centre),
 * SM_GibbonHand_L/R (origin at palm, fingers +X), SM_GibbonArm (100 cm along +X).
 * If they are missing the component draws nothing and the pawn keeps its sphere hands.
 */
UCLASS(ClassGroup = (ApeBelow), meta = (BlueprintSpawnableComponent))
class APEBELOW_API UABGibbonAvatarComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UABGibbonAvatarComponent();

	virtual void BeginPlay() override;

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

	/** The local player doesn't see their own head (it would fill the view). */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Avatar")
	bool bHideHeadForOwner = true;

private:
	UStaticMeshComponent* MakePart(const TCHAR* Name, UStaticMesh* Mesh);

	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> AvatarMaterialOverride;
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
