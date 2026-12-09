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

	/** Body collision sphere, centred on the head. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (ClampMin = "5"))
	float BodyRadius = 20.f;

	/** Hand collision sphere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hands", meta = (ClampMin = "1"))
	float HandRadius = 5.f;

	/** Hands are clamped to this distance from the head. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hands", meta = (ClampMin = "20"))
	float MaxArmLength = 85.f;

	/** A hand held at a surface farther than this from its real position lets go. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hands", meta = (ClampMin = "1"))
	float UnstickDistance = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air")
	float Gravity = 980.f;

	/** Fraction of velocity lost per second in the air. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air", meta = (ClampMin = "0", ClampMax = "5"))
	float AirDrag = 0.1f;

	/** How fast the body stops sliding when it rests on the ground with no hands touching (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ground", meta = (ClampMin = "0"))
	float GroundFriction = 12.f;

	/** Below this horizontal speed on the ground, the body stops completely (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ground", meta = (ClampMin = "0"))
	float GroundStopSpeed = 10.f;

	/** Surfaces whose normal Z is at least this count as ground (0.7 = up to ~45 degree slopes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ground", meta = (ClampMin = "0", ClampMax = "1"))
	float WalkableFloorZ = 0.7f;

	/** Launch velocity = averaged push velocity * this, on releasing a surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "0"))
	float JumpMultiplier = 1.5f;

	/** Below this release speed you just let go, no multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "0"))
	float MinJumpSpeed = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "0"))
	float MaxJumpSpeed = 650.f;

	/** How many recent steps are averaged to compute release velocity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jump", meta = (ClampMin = "1", ClampMax = "32"))
	int32 VelocityHistorySteps = 8;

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

/** Sweep a sphere of Radius from Start to End. Returns true and fills OutHit on a blocking hit. */
using FABSweepFunction = TFunction<bool(const FVector& Start, const FVector& End, float Radius, FABSweepHit& OutHit)>;
