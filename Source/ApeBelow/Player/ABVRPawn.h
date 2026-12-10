#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Player/ABTrackingSource.h"
#include "ABVRPawn.generated.h"

class USphereComponent;
class USceneComponent;
class UCameraComponent;
class UMotionControllerComponent;
class UStaticMeshComponent;
class UInputMappingContext;
class UInputAction;
class UABXRTrackingSource;
class UABSimulatedTrackingSource;
class UABPhysicalLocomotionComponent;
class UABGibbonAvatarComponent;
class UPointLightComponent;
class USpotLightComponent;
class UTextRenderComponent;
class USoundBase;
struct FInputActionValue;

/**
 * The player's body: head, two hands, body collision.
 * Reads head/hand data only through the active UABTrackingSource
 * (OpenXR when a headset is active, simulated otherwise).
 * Make a Blueprint child (BP_ABVRPawn) to assign input assets and meshes.
 */
UCLASS()
class APEBELOW_API AABVRPawn : public APawn
{
	GENERATED_BODY()

public:
	AABVRPawn();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

	UFUNCTION(BlueprintPure, Category = "Ape Below|Tracking")
	UABTrackingSource* GetTrackingSource() const { return ActiveSource; }

	/** Head and hand transforms in world space (tracking space placed at the VR origin). */
	UFUNCTION(BlueprintPure, Category = "Ape Below|Tracking")
	FTransform GetHeadWorldTransform() const;

	UFUNCTION(BlueprintPure, Category = "Ape Below|Tracking")
	FTransform GetHandWorldTransform(EABHand Hand) const;

	USceneComponent* GetVROrigin() const { return VROrigin; }

	/** The rendered eye position and view direction (camera), world space. */
	UFUNCTION(BlueprintPure, Category = "Ape Below|Tracking")
	FTransform GetEyeTransform() const;

	/** Where the hand is drawn this frame (stopped at surfaces), world space. */
	UFUNCTION(BlueprintPure, Category = "Ape Below|Tracking")
	FVector GetRenderedHandLocation(EABHand Hand) const;

	/** Floating text in front of the eyes, e.g. round start / caught / escaped. */
	UFUNCTION(BlueprintCallable, Category = "Ape Below|UI")
	void ShowMessage(const FString& Message, float Duration, FLinearColor Color);

	/** Glowstone counter shown above the left wrist. */
	UFUNCTION(BlueprintCallable, Category = "Ape Below|UI")
	void SetObjective(int32 Collected, int32 Required);

protected:
	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> BodyCollision;

	/** Tracking-space origin. Sits on the floor under the player. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> VROrigin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMotionControllerComponent> LeftController;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMotionControllerComponent> RightController;

	/** Rendered hands. Placeholder spheres until the monkey hand meshes exist. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LeftHandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> RightHandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UABXRTrackingSource> XRTrackingSource;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UABSimulatedTrackingSource> SimulatedTrackingSource;

	/** Arm locomotion. Assign DA_LocomotionSettings to its Settings in BP_ABVRPawn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UABPhysicalLocomotionComponent> Locomotion;

	/** Gibbon body drawn from head and hands (meshes load at BeginPlay). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UABGibbonAvatarComponent> Avatar;

	// Gibbon body parts, driven by Avatar from head and hand tracking. Change their mesh or
	// materials here in the Blueprint; the viewport shows them in a standing rest pose.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Avatar")
	TObjectPtr<UStaticMeshComponent> AvatarTorso;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Avatar")
	TObjectPtr<UStaticMeshComponent> AvatarHead;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Avatar")
	TObjectPtr<UStaticMeshComponent> AvatarHandL;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Avatar")
	TObjectPtr<UStaticMeshComponent> AvatarHandR;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Avatar")
	TObjectPtr<UStaticMeshComponent> AvatarArmL;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Avatar")
	TObjectPtr<UStaticMeshComponent> AvatarArmR;

	/** Head torch: a cone of light where the player looks (sits at the eyes, so it never lights its own head). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpotLightComponent> HeadLamp;

	/** Faint glow around the hands and body so the player can always see their own arms. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> BodyGlow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UTextRenderComponent> MessageText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UTextRenderComponent> WristText;

	// --- Noise ---

	/** Hand speed (cm/s) at contact below which a touch is silent. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Noise")
	float QuietSlapSpeed = 150.f;

	/** Hand speed (cm/s) at contact that makes the loudest slap. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Noise")
	float LoudSlapSpeed = 900.f;

	/** How far the Hollow hears a quiet / loud slap, cm. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Noise")
	FVector2D SlapHearingRange = FVector2D(350.f, 2400.f);

	// --- Settings ---

	/** Where the floor (VR origin) starts relative to the spawn point, cm. Player Starts sit ~90 cm above the floor. */
	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Body")
	float FloorOffset = -90.f;

	/** Use the simulated source even if a headset is connected. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Debug")
	bool bForceSimulatedTracking = false;

	/** Show grip/trigger/hand positions on screen. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Debug")
	bool bShowTrackingDebug = true;

	// --- Input (assign in BP_ABVRPawn) ---

	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Input")
	TObjectPtr<UInputMappingContext> VRMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Input")
	TObjectPtr<UInputAction> GripLeftAction;

	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Input")
	TObjectPtr<UInputAction> GripRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Input")
	TObjectPtr<UInputAction> TriggerLeftAction;

	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Input")
	TObjectPtr<UInputAction> TriggerRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Ape Below|Input")
	TObjectPtr<UInputAction> MenuAction;

private:
	void ChooseTrackingSource();
	void ApplyLocomotion();
	void DrawTrackingDebug() const;
	void UpdateSlaps(float DeltaSeconds);
	void UpdateUI(float DeltaSeconds);

	void OnGripLeft(const FInputActionValue& Value);
	void OnGripRight(const FInputActionValue& Value);
	void OnTriggerLeft(const FInputActionValue& Value);
	void OnTriggerRight(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UABTrackingSource> ActiveSource;

	bool bUsingXR = false;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> SlapSound;

	FVector PrevHandPos[2];
	bool bPrevTouching[2] = { false, false };
	float SlapCooldown[2] = { 0.5f, 0.5f };
	float MessageTimeLeft = 0.f;
};
