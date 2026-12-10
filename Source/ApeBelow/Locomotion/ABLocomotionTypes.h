#pragma once

#include "CoreMinimal.h"
#include "ABLocomotionTypes.generated.h"

/** Every tunable locomotion number. Lives inside UABLocomotionSettings; units are cm, seconds. */
USTRUCT(BlueprintType)
struct FABLocomotionParams
{
	GENERATED_BODY()

	/** Simulation steps per second. Fixed so jumps are identical at 72, 90 and 120 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation", meta = (ClampMin = "60", ClampMax = "240"))
	float StepRate = 120.f;

	/** Max steps per frame (prevents a spiral after a hitch). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxStepsPerFrame = 4;

	/** Radius of the body collision: a capsule whose top is centred on the head. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (ClampMin = "5"))
	float BodyRadius = 20.f;

	/**
	 * How far the body capsule reaches below the head centre (cm, to the centre of its bottom sphere).
	 * The body rests on the ground with the head this high plus BodyRadius, so the avatar's torso
	 * stands on the floor instead of sinking into it. 0 = head-only sphere (old behaviour).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (ClampMin = "0", ClampMax = "200"))
	float BodyHeight = 60.f;

	/** Hand collision sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hands", meta = (ClampMin = "1"))
	float HandRadius = 5.f;

	/** Hands are clamped to this distance from the head. Genre standard: 150. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hands", meta = (ClampMin = "20"))
	float MaxArmLength = 150.f;

	/** A hand held at a surface farther than this from its real position lets go. Genre standard: 100. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hands", meta = (ClampMin = "1"))
	float UnstickDistance = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air")
	float Gravity = 981.f;

	/** Fraction of velocity lost per second in the air. Genre standard: 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air", meta = (ClampMin = "0", ClampMax = "5"))
	float AirDrag = 0.f;

	/** How fast the body stops sliding when it rests on the ground with no hands touching (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ground", meta = (ClampMin = "0"))
	float GroundFriction = 12.f;

	/** Below this horizontal speed on the ground, the body stops completely (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ground", meta = (ClampMin = "0"))
	float GroundStopSpeed = 10.f;

	/** Surfaces whose normal Z is at least this count as ground (0.7 = up to ~45 degree slopes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ground", meta = (ClampMin = "0", ClampMax = "1"))
	float WalkableFloorZ = 0.7f;

	/**
	 * While a hand touches, if the averaged recent speed exceeds VelocityLimit, the body is given
	 * velocity = average * JumpMultiplier (capped at MaxJumpSpeed). That velocity carries on after release.
	 * Genre standard: 1.1.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "0"))
	float JumpMultiplier = 1.1f;

	/** Averaged speed (cm/s) needed before pushes start adding momentum. Genre standard: 30. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "0"))
	float VelocityLimit = 30.f;

	/** Speed cap (cm/s) for momentum from pushes. Genre standard: 650. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "0"))
	float MaxJumpSpeed = 650.f;

	/** Steps averaged for push velocity (10 steps at 120 Hz = about 8 frames at 90 Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "1", ClampMax = "32"))
	int32 VelocityHistorySteps = 10;

	/** Max slide iterations when the body hits something. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation", meta = (ClampMin = "1", ClampMax = "6"))
	int32 MaxSlideIterations = 3;
};

/** Compact snapshot of a player's movement. Sent to the server in Phase 2. */
USTRUCT(BlueprintType)
struct FABBodyState
{
	GENERATED_BODY()

	/** World position of tracking-space origin (the floor under the player's real room). */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	FVector PlayspaceOrigin = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	FVector HeadLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	FVector LeftHandLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	FVector RightHandLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bLeftHandTouching = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bRightHandTouching = false;
};

/** Result of one sphere sweep, independent of Unreal's FHitResult so the solver can be tested. */
struct FABSweepHit
{
	bool bHit = false;
	bool bStartPenetrating = false;
	FVector Location = FVector::ZeroVector;   // sphere centre at impact
	FVector Normal = FVector::UpVector;
	float PenetrationDepth = 0.f;
};

/**
 * Sweep a vertical capsule (HalfHeight > Radius) or a sphere (HalfHeight <= Radius) from Start to End.
 * Start/End/OutHit.Location are the shape's centre. Returns true and fills OutHit on a blocking hit.
 */
using FABSweepFunction = TFunction<bool(const FVector& Start, const FVector& End, float Radius, float HalfHeight, FABSweepHit& OutHit)>;
