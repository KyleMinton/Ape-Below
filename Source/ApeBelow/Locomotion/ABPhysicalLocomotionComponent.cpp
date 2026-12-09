#include "Locomotion/ABPhysicalLocomotionComponent.h"
#include "Locomotion/ABLocomotionSettings.h"
#include "Locomotion/ABPhysicalMaterial.h"

#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UABPhysicalLocomotionComponent::UABPhysicalLocomotionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	PrevHands[0] = PrevHands[1] = FVector::ZeroVector;
	RenderHands[0] = RenderHands[1] = FVector::ZeroVector;
}

const FABLocomotionParams& UABPhysicalLocomotionComponent::GetParams() const
{
	return Settings ? Settings->Params : DefaultParams;
}

FABLocomotionInput UABPhysicalLocomotionComponent::BuildInput(const UABTrackingSource& Source, const FQuat& PlayspaceRotation) const
{
	FABLocomotionInput Input;
	Input.PlayspaceRotation = PlayspaceRotation;
	Input.HeadLocal = Source.GetHeadTransform().GetLocation();
	Input.HandLocal[0] = Source.GetHandTransform(EABHand::Left).GetLocation();
	Input.HandLocal[1] = Source.GetHandTransform(EABHand::Right).GetLocation();
	Input.Grip[0] = Source.GetGrip(EABHand::Left);
	Input.Grip[1] = Source.GetGrip(EABHand::Right);
	return Input;
}

bool UABPhysicalLocomotionComponent::SweepSphere(const FVector& Start, const FVector& End, float Radius, FABSweepHit& OutHit) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ABLocomotionSweep), false, GetOwner());
	Params.bReturnPhysicalMaterial = true;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FHitResult Hit;
	if (!World->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(Radius), Params))
	{
		return false;
	}

	OutHit.bHit = true;
	OutHit.bStartPenetrating = Hit.bStartPenetrating;
	OutHit.Location = Hit.Location;
	OutHit.Normal = Hit.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	OutHit.PenetrationDepth = Hit.PenetrationDepth;
	OutHit.PhysMaterial = Hit.PhysMaterial;
	return true;
}

void UABPhysicalLocomotionComponent::Simulate(float DeltaSeconds, const UABTrackingSource& Source, const FQuat& PlayspaceRotation, const FVector& StartPlayspace)
{
	const FABLocomotionParams& P = GetParams();
	const FABLocomotionInput Input = BuildInput(Source, PlayspaceRotation);

	if (!Solver.IsInitialized())
	{
		Solver.Reset(StartPlayspace, Input, P);
		PrevPlayspace = RenderPlayspace = Solver.Playspace;
		for (int32 i = 0; i < 2; ++i)
		{
			PrevHands[i] = RenderHands[i] = Solver.Hands[i].Position;
		}
	}

	const FABSweepFunction Sweep = [this](const FVector& Start, const FVector& End, float Radius, FABSweepHit& OutHit)
	{
		return SweepSphere(Start, End, Radius, OutHit);
	};
	const FABClimbableFunction IsClimbable = [](const FABSweepHit& Hit)
	{
		const UABPhysicalMaterial* Mat = Cast<UABPhysicalMaterial>(Hit.PhysMaterial.Get());
		return Mat && Mat->bClimbable;
	};

	const float StepDt = 1.f / FMath::Max(1.f, P.StepRate);
	Accumulator = FMath::Min(Accumulator + DeltaSeconds, StepDt * P.MaxStepsPerFrame);

	while (Accumulator >= StepDt)
	{
		PrevPlayspace = Solver.Playspace;
		PrevHands[0] = Solver.Hands[0].Position;
		PrevHands[1] = Solver.Hands[1].Position;

		Solver.Step(Input, P, StepDt, Sweep, IsClimbable);
		Accumulator -= StepDt;
	}

	// Blend between the last two steps so the camera moves smoothly at any frame rate.
	const float Alpha = FMath::Clamp(Accumulator / StepDt, 0.f, 1.f);
	RenderPlayspace = FMath::Lerp(PrevPlayspace, Solver.Playspace, Alpha);
	for (int32 i = 0; i < 2; ++i)
	{
		RenderHands[i] = FMath::Lerp(PrevHands[i], Solver.Hands[i].Position, Alpha);
	}

	if (bDrawDebug)
	{
		DrawDebug();
	}
}

FABBodyState UABPhysicalLocomotionComponent::GetBodyState() const
{
	FABBodyState State;
	State.PlayspaceOrigin = Solver.Playspace;
	State.Velocity = Solver.Velocity;
	State.HeadLocation = Solver.BodyCenter;
	State.LeftHandLocation = Solver.Hands[0].Position;
	State.RightHandLocation = Solver.Hands[1].Position;
	State.bLeftHandTouching = Solver.Hands[0].bTouching;
	State.bRightHandTouching = Solver.Hands[1].bTouching;
	return State;
}

void UABPhysicalLocomotionComponent::DrawDebug() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FABLocomotionParams& P = GetParams();

	for (int32 i = 0; i < 2; ++i)
	{
		const FABSolverHand& Hand = Solver.Hands[i];
		const FColor Color = Hand.bAnchored ? FColor::Orange : (Hand.bTouching ? FColor::Red : FColor::White);
		// Ghost = where the real hand is.
		DrawDebugSphere(World, Hand.Target, P.HandRadius, 8, FColor(120, 120, 120), false, -1.f, 0, 0.3f);
		if (Hand.bTouching)
		{
			DrawDebugLine(World, Hand.Position, Hand.Target, Color, false, -1.f, 0, 0.5f);
		}
	}
	DrawDebugSphere(World, Solver.BodyCenter, P.BodyRadius, 12, Solver.bTouching ? FColor::Green : FColor::Blue, false, -1.f, 0, 0.3f);
	DrawDebugDirectionalArrow(World, Solver.BodyCenter, Solver.BodyCenter + Solver.Velocity * 0.1f, 5.f, FColor::Yellow, false, -1.f, 0, 0.5f);
}
