#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Locomotion/ABLocomotionSolver.h"
#include "Locomotion/ABLocomotionTypes.h"
#include "Player/ABTrackingSource.h"
#include "ABPhysicalLocomotionComponent.generated.h"

class UABLocomotionSettings;

/**
 * Runs FABLocomotionSolver at a fixed step rate for the locally controlled pawn,
 * using Unreal collision for the sweeps, and interpolates the result for rendering.
 * Driven by AABVRPawn::Tick (does not tick on its own).
 */
UCLASS(ClassGroup = (ApeBelow), meta = (BlueprintSpawnableComponent))
class APEBELOW_API UABPhysicalLocomotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UABPhysicalLocomotionComponent();

	/** Advance the simulation by a frame. PlayspaceRotation = the pawn's rotation. */
	void Simulate(float DeltaSeconds, const UABTrackingSource& Source, const FQuat& PlayspaceRotation, const FVector& StartPlayspace);

	/** Forget all state (e.g. after a teleport). The next Simulate restarts at StartPlayspace. */
	UFUNCTION(BlueprintCallable, Category = "Ape Below|Locomotion")
	void ResetLocomotion() { Solver = FABLocomotionSolver(); Accumulator = 0.f; }

	const FABLocomotionParams& GetParams() const;

	/** Interpolated playspace origin for this frame (where the VR origin should be drawn). */
	UFUNCTION(BlueprintPure, Category = "Ape Below|Locomotion")
	FVector GetRenderPlayspace() const { return RenderPlayspace; }

	/** Interpolated world position where the hand should be drawn (stopped at surfaces). */
	UFUNCTION(BlueprintPure, Category = "Ape Below|Locomotion")
	FVector GetHandRenderPosition(EABHand Hand) const { return RenderHands[Hand == EABHand::Left ? 0 : 1]; }

	UFUNCTION(BlueprintPure, Category = "Ape Below|Locomotion")
	bool IsHandTouching(EABHand Hand) const { return Solver.Hands[Hand == EABHand::Left ? 0 : 1].bTouching; }

	UFUNCTION(BlueprintPure, Category = "Ape Below|Locomotion")
	bool IsHandClimbing(EABHand Hand) const { return Solver.Hands[Hand == EABHand::Left ? 0 : 1].bAnchored; }

	UFUNCTION(BlueprintPure, Category = "Ape Below|Locomotion")
	FVector GetVelocity() const { return Solver.Velocity; }

	UFUNCTION(BlueprintPure, Category = "Ape Below|Locomotion")
	FABBodyState GetBodyState() const;

	/** Tuning asset. If empty, DefaultParams below are used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ape Below|Locomotion")
	TObjectPtr<UABLocomotionSettings> Settings;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Locomotion")
	FABLocomotionParams DefaultParams;

	/** Draw real-hand ghosts, contact points and velocity. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Debug")
	bool bDrawDebug = true;

private:
	FABLocomotionInput BuildInput(const UABTrackingSource& Source, const FQuat& PlayspaceRotation) const;
	bool SweepSphere(const FVector& Start, const FVector& End, float Radius, FABSweepHit& OutHit) const;
	void DrawDebug() const;

	FABLocomotionSolver Solver;
	float Accumulator = 0.f;

	FVector PrevPlayspace = FVector::ZeroVector;
	FVector PrevHands[2];
	FVector RenderPlayspace = FVector::ZeroVector;
	FVector RenderHands[2];
};
