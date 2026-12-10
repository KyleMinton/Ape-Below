#include "Locomotion/ABLocomotionSolver.h"

namespace
{
	constexpr float Skin = 0.1f; // cm kept between shapes and surfaces
}

FVector FABLocomotionSolver::ToWorld(const FABLocomotionInput& Input, const FVector& Local) const
{
	return Playspace + Input.PlayspaceRotation.RotateVector(Local);
}

FVector FABLocomotionSolver::HandTarget(int32 Index, const FABLocomotionInput& Input, const FABLocomotionParams& Params) const
{
	const FVector Target = ToWorld(Input, Input.HandLocal[Index]);
	const FVector FromHead = Target - BodyCenter;
	if (FromHead.SizeSquared() > FMath::Square(Params.MaxArmLength))
	{
		return BodyCenter + FromHead.GetSafeNormal() * Params.MaxArmLength;
	}
	return Target;
}

void FABLocomotionSolver::Reset(const FVector& PlayspaceOrigin, const FABLocomotionInput& Input, const FABLocomotionParams& Params)
{
	Playspace = PlayspaceOrigin;
	Velocity = FVector::ZeroVector;
	BodyCenter = ToWorld(Input, Input.HeadLocal);
	for (int32 i = 0; i < 2; ++i)
	{
		Hands[i] = FABSolverHand();
		Hands[i].Target = Hands[i].Position = ToWorld(Input, Input.HandLocal[i]);
	}
	VelocityHistory.Reset();
	HistoryNext = 0;
	bTouching = bWasTouching = false;
	bInitialized = true;
}

FVector FABLocomotionSolver::MoveBody(const FVector& Delta, const FABLocomotionParams& Params, const FABSweepFunction& Sweep, FVector* OutLastNormal)
{
	// The body is a vertical capsule hanging from the head: sweep its centre, track the head.
	const float Length = FMath::Max(0.f, Params.BodyHeight);
	const FVector ToCentre(0.f, 0.f, -Length * 0.5f);
	const float HalfHeight = Length * 0.5f + Params.BodyRadius;

	FVector Start = BodyCenter;
	FVector Remaining = Delta;

	for (int32 Iter = 0; Iter < Params.MaxSlideIterations && !Remaining.IsNearlyZero(0.001f); ++Iter)
	{
		FABSweepHit Hit;
		if (!Sweep(Start + ToCentre, Start + Remaining + ToCentre, Params.BodyRadius, HalfHeight, Hit))
		{
			Start += Remaining;
			Remaining = FVector::ZeroVector;
			break;
		}

		if (OutLastNormal)
		{
			*OutLastNormal = Hit.Normal;
		}

		if (Hit.bStartPenetrating)
		{
			// Already inside something: push out along the normal, then keep sliding.
			Start += Hit.Normal * (Hit.PenetrationDepth + Skin);
			Remaining = FVector::VectorPlaneProject(Remaining, Hit.Normal);
			continue;
		}

		const FVector Reached = Hit.Location - ToCentre + Hit.Normal * Skin;
		const FVector Leftover = (Start + Remaining) - Reached;
		Start = Reached;
		Remaining = FVector::VectorPlaneProject(Leftover, Hit.Normal);
	}

	const FVector Moved = Start - BodyCenter;
	BodyCenter = Start;
	return Moved;
}

void FABLocomotionSolver::UpdateHand(int32 Index, const FABLocomotionInput& Input, const FABLocomotionParams& Params,
	const FABSweepFunction& Sweep, FVector& OutPush)
{
	FABSolverHand& Hand = Hands[Index];
	OutPush = FVector::ZeroVector;

	const FVector Head = BodyCenter;
	const FVector Target = HandTarget(Index, Input, Params);
	Hand.Target = Target;

	// If the drawn hand drifted too far from the real one, start again from the head.
	FVector From = Hand.Position;
	if (FVector::DistSquared(From, Target) > FMath::Square(Params.UnstickDistance))
	{
		From = Head;
	}

	FABSweepHit Hit;
	const FVector Move = Target - From;
	const bool bHit = Sweep(From, Target, Params.HandRadius, 0.f, Hit);

	// A hand touching a surface and moving away from it is free.
	const bool bMovingAway = Hit.bStartPenetrating && FVector::DotProduct(Move, Hit.Normal) > 0.f;

	if (bHit && !bMovingAway)
	{
		Hand.Position = Hit.bStartPenetrating
			? From + Hit.Normal * (Hit.PenetrationDepth + Skin)
			: Hit.Location + Hit.Normal * Skin;
		Hand.bTouching = true;
		OutPush = Hand.Position - Target;
	}
	else
	{
		Hand.Position = Target;
		Hand.bTouching = false;
	}
}

void FABLocomotionSolver::Step(const FABLocomotionInput& Input, const FABLocomotionParams& Params, float Dt, const FABSweepFunction& Sweep)
{
	if (!bInitialized || Dt <= 0.f)
	{
		return;
	}

	// 1. Room-scale head movement. Head goes where the player's real head is, unless blocked.
	{
		const FVector DesiredHead = ToWorld(Input, Input.HeadLocal);
		MoveBody(DesiredHead - BodyCenter, Params, Sweep, nullptr);
		// Whatever the body could not follow is taken off the playspace, so the head stays out of walls.
		const FVector Blocked = DesiredHead - BodyCenter;
		Playspace -= Blocked;
	}

	const FVector PlayspaceBefore = Playspace;

	// 2. Velocity and gravity.
	Velocity.Z -= Params.Gravity * Dt;
	Velocity *= FMath::Max(0.f, 1.f - Params.AirDrag * Dt);
	{
		FVector Normal = FVector::ZeroVector;
		const FVector Moved = MoveBody(Velocity * Dt, Params, Sweep, &Normal);
		Playspace += Moved;
		bOnGround = !Normal.IsZero() && Normal.Z >= Params.WalkableFloorZ;
		if (!Normal.IsZero())
		{
			// Hit something: lose the velocity into the surface (slide along it).
			Velocity = FVector::VectorPlaneProject(Velocity, Normal);
		}
		if (bOnGround)
		{
			// Resting on the ground: friction stops horizontal sliding.
			FVector Horizontal(Velocity.X, Velocity.Y, 0.f);
			Horizontal *= FMath::Max(0.f, 1.f - Params.GroundFriction * Dt);
			if (Horizontal.SizeSquared() < FMath::Square(Params.GroundStopSpeed))
			{
				Horizontal = FVector::ZeroVector;
			}
			Velocity = FVector(Horizontal.X, Horizontal.Y, FMath::Max(Velocity.Z, 0.f));
		}
	}

	// 3. Hands.
	FVector Push[2];
	int32 Touching = 0;
	FVector TotalPush = FVector::ZeroVector;
	for (int32 i = 0; i < 2; ++i)
	{
		UpdateHand(i, Input, Params, Sweep, Push[i]);
		if (Hands[i].bTouching)
		{
			++Touching;
			TotalPush += Push[i];
		}
	}
	bTouching = Touching > 0;

	// 4. Move the body opposite to the push.
	if (bTouching)
	{
		const FVector Moved = MoveBody(TotalPush / Touching, Params, Sweep, nullptr);
		Playspace += Moved;
	}

	// Free hands follow the moved body.
	for (int32 i = 0; i < 2; ++i)
	{
		if (!Hands[i].bTouching)
		{
			Hands[i].Position = Hands[i].Target = HandTarget(i, Input, Params);
		}
	}

	// 5. Velocity: hands in control, or launch on release.
	const FVector StepVelocity = (Playspace - PlayspaceBefore) / Dt;
	PushHistory(StepVelocity, Params.VelocityHistorySteps);

	if (bTouching)
	{
		// Touching a surface cancels existing velocity; fast pushes replace it with
		// averaged push velocity * multiplier, which carries on once the hands leave.
		const FVector Average = AverageHistory();
		Velocity = Average.Size() > Params.VelocityLimit
			? (Average * Params.JumpMultiplier).GetClampedToMaxSize(Params.MaxJumpSpeed)
			: FVector::ZeroVector;
	}
	bWasTouching = bTouching;
}

void FABLocomotionSolver::PushHistory(const FVector& StepVelocity, int32 MaxSize)
{
	MaxSize = FMath::Max(1, MaxSize);
	if (VelocityHistory.Num() != MaxSize)
	{
		VelocityHistory.Init(StepVelocity, MaxSize);
		HistoryNext = 0;
	}
	VelocityHistory[HistoryNext] = StepVelocity;
	HistoryNext = (HistoryNext + 1) % MaxSize;
}

FVector FABLocomotionSolver::AverageHistory() const
{
	if (VelocityHistory.Num() == 0)
	{
		return FVector::ZeroVector;
	}
	FVector Sum = FVector::ZeroVector;
	for (const FVector& V : VelocityHistory)
	{
		Sum += V;
	}
	return Sum / VelocityHistory.Num();
}
