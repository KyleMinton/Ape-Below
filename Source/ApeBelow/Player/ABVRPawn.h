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

	void OnGripLeft(const FInputActionValue& Value);
	void OnGripRight(const FInputActionValue& Value);
	void OnTriggerLeft(const FInputActionValue& Value);
	void OnTriggerRight(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UABTrackingSource> ActiveSource;

	bool bUsingXR = false;
};
