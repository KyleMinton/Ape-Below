#pragma once

#include "CoreMinimal.h"
#include "Locomotion/ABLocomotionTypes.h"

/** Per-frame input to the solver, in world space where noted. */
struct FABLocomotionInput
{
	/** Rotation of tracking space in the world (the pawn's rotation). */
	FQuat PlayspaceRotation = FQuat::Identity;

	/** Head and hand positions in tracking space (relative to the floor origin). */
	FVector HeadLocal = FVector::ZeroVector;
	FVector HandLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };

	float Grip[2] = { 0.f, 0.f };
};

/** State of one simulated hand. */
struct FABSolverHand
{
	FVector Position = FVector::ZeroVector;   // world, where the hand is drawn
	FVector Target = FVector::ZeroVector;     // world, where the real hand is
	bool bTouching = false;
	bool bAnchored = false;                   // latched onto a climbable surface
	FVector Anchor = FVector::ZeroVector;
};

/**
 * Arm locomotion solver. Plain C++ (no UObject, no headset), so it can be unit-tested.
 *
 * Each fixed step:
 *  1. Room-scale: the body sphere follows the real head; if the head walks into a wall,
 *     the playspace is pushed back instead.
 *  2. Velocity + gravity move the body (sweep and slide).
 *  3. Each hand sweeps toward its real position. A hand that hits a surface stays there;
 *     the difference to the real hand is how far the player pushed.
 *  4. The body moves by the opposite of that push (average of touching hands).
 *  5. On letting go of all surfaces, the body launches with the averaged recent velocity.
 */
class APEBELOW_API FABLocomotionSolver
{
public:
	void Reset(const FVector& PlayspaceOrigin, const FABLocomotionInput& Input, const FABLocomotionParams& Params);
	void Step(const FABLocomotionInput& Input, const FABLocomotionParams& Params, float Dt,
		const FABSweepFunction& Sweep, const FABClimbableFunction& IsClimbable);

	bool IsInitialized() const { return bInitialized; }

	FVector Playspace = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector BodyCenter = FVector::ZeroVector;
	FABSolverHand Hands[2];
	bool bTouching = false;

private:
	FVector ToWorld(const FABLocomotionInput& Input, const FVector& Local) const;

	/** Moves the body sphere by Delta with sliding; returns the movement actually made. */
	FVector MoveBody(const FVector& Delta, const FABLocomotionParams& Params, const FABSweepFunction& Sweep, FVector* OutLastNormal);

	void UpdateHand(int32 Index, const FABLocomotionInput& Input, const FABLocomotionParams& Params,
		const FABSweepFunction& Sweep, const FABClimbableFunction& IsClimbable, FVector& OutPush);

	void PushHistory(const FVector& StepVelocity, int32 MaxSize);
	FVector AverageHistory() const;

	TArray<FVector> VelocityHistory;
	int32 HistoryNext = 0;
	bool bWasTouching = false;
	bool bInitialized = false;
};
