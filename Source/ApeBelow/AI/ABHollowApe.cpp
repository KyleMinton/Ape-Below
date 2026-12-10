#include "AI/ABHollowApe.h"
#include "Game/ABAssets.h"
#include "Game/ABGameContent.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Game/ABHuntGameMode.h"
#include "Player/ABVRPawn.h"
#include "ApeBelow.h"

#include "AIController.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Sound/SoundBase.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Matted near-black fur with a pale, bony face: reads as a silhouette with a mask in the dark.
	const FLinearColor SkinColor(0.045f, 0.04f, 0.042f);
	const FLinearColor FaceColor(0.42f, 0.38f, 0.33f);
	const FLinearColor MouthColor(0.08f, 0.0f, 0.0f);
	const FLinearColor EyeCalm(3.f, 0.25f, 0.05f);
	const FLinearColor EyeHunt(25.f, 0.6f, 0.1f);

	FVector HeadOf(const APawn* Pawn)
	{
		if (const AABVRPawn* VR = Cast<AABVRPawn>(Pawn))
		{
			return VR->GetEyeTransform().GetLocation();
		}
		return Pawn ? Pawn->GetPawnViewLocation() : FVector::ZeroVector;
	}
}

AABHollowApe::AABHollowApe()
{
	PrimaryActorTick.bCanEverTick = true;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 115.f);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = PatrolSpeed;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->MaxAcceleration = 1400.f;
	Move->BrakingDecelerationWalking = 1200.f;
	Move->NavAgentProps.AgentRadius = 42.f;
	Move->NavAgentProps.AgentHeight = 230.f;
	bUseControllerRotationYaw = false;

	BuildBody();

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetVisibility(false);
	CustomStaticBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CustomStaticBody"));
	CustomStaticBody->SetupAttachment(BodyRoot);
	CustomStaticBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CustomStaticBody->SetVisibility(false);

	EyeGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeGlow"));
	EyeGlow->SetupAttachment(Head);
	EyeGlow->SetRelativeLocation(FVector(60.f, 0.f, 10.f));
	EyeGlow->SetLightColor(FLinearColor(1.f, 0.15f, 0.05f));
	EyeGlow->SetIntensity(250.f);
	EyeGlow->SetAttenuationRadius(380.f);
	EyeGlow->SetCastShadows(false);

	BreathAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("BreathAudio"));
	BreathAudio->SetupAttachment(Head);
	BreathAudio->bAutoActivate = false;

	HeartbeatAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("HeartbeatAudio"));
	HeartbeatAudio->SetupAttachment(GetRootComponent());
	HeartbeatAudio->bAutoActivate = false;
	HeartbeatAudio->bAllowSpatialization = false;
	HeartbeatAudio->bIsUISound = false;
}

void AABHollowApe::BuildBody()
{
	auto Part = [this](const TCHAR* Name, USceneComponent* Parent, const TCHAR* Shape, FVector Loc, FVector Scale, FRotator Rot = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetRelativeLocation(Loc);
		C->SetRelativeRotation(Rot);
		C->SetRelativeScale3D(Scale);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CylF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		C->SetStaticMesh(FCString::Strcmp(Shape, TEXT("Cylinder")) == 0 ? CylF.Object : SphereF.Object);
		return C;
	};

	// Capsule centre is the origin; feet are at Z = -115. X is forward.
	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(GetRootComponent());

	Torso = Part(TEXT("Torso"), BodyRoot, TEXT("Sphere"), FVector(5.f, 0.f, 15.f), FVector(0.85f, 0.75f, 1.25f), FRotator(-35.f, 0.f, 0.f));
	Head = Part(TEXT("Head"), BodyRoot, TEXT("Sphere"), FVector(48.f, 0.f, 62.f), FVector(0.55f, 0.5f, 0.55f));
	Muzzle = Part(TEXT("Muzzle"), Head, TEXT("Sphere"), FVector(45.f, 0.f, -20.f), FVector(0.65f, 0.7f, 0.5f));
	Jaw = Part(TEXT("Jaw"), Head, TEXT("Sphere"), FVector(35.f, 0.f, -48.f), FVector(0.55f, 0.6f, 0.3f));
	EyeL = Part(TEXT("EyeL"), Head, TEXT("Sphere"), FVector(42.f, -18.f, 12.f), FVector(0.14f));
	EyeR = Part(TEXT("EyeR"), Head, TEXT("Sphere"), FVector(42.f, 18.f, 12.f), FVector(0.14f));

	ShoulderL = CreateDefaultSubobject<USceneComponent>(TEXT("ShoulderL"));
	ShoulderL->SetupAttachment(BodyRoot);
	ShoulderL->SetRelativeLocation(FVector(30.f, -42.f, 45.f));
	ShoulderR = CreateDefaultSubobject<USceneComponent>(TEXT("ShoulderR"));
	ShoulderR->SetupAttachment(BodyRoot);
	ShoulderR->SetRelativeLocation(FVector(30.f, 42.f, 45.f));

	// Long knuckle-walking arms: 150 cm cylinders hanging from the shoulders.
	ArmL = Part(TEXT("ArmL"), ShoulderL, TEXT("Cylinder"), FVector(0.f, 0.f, -75.f), FVector(0.17f, 0.17f, 1.5f));
	ArmR = Part(TEXT("ArmR"), ShoulderR, TEXT("Cylinder"), FVector(0.f, 0.f, -75.f), FVector(0.17f, 0.17f, 1.5f));
	HandL = Part(TEXT("HandL"), ShoulderL, TEXT("Sphere"), FVector(5.f, 0.f, -150.f), FVector(0.32f, 0.26f, 0.2f));
	HandR = Part(TEXT("HandR"), ShoulderR, TEXT("Sphere"), FVector(5.f, 0.f, -150.f), FVector(0.32f, 0.26f, 0.2f));

	LegL = Part(TEXT("LegL"), BodyRoot, TEXT("Cylinder"), FVector(-30.f, -26.f, -78.f), FVector(0.26f, 0.26f, 0.75f), FRotator(0.f, 0.f, 0.f));
	LegR = Part(TEXT("LegR"), BodyRoot, TEXT("Cylinder"), FVector(-30.f, 26.f, -78.f), FVector(0.26f, 0.26f, 0.75f), FRotator(0.f, 0.f, 0.f));
}

void AABHollowApe::BeginPlay()
{
	Super::BeginPlay();

	LoadAssets();

	for (UStaticMeshComponent* C : { Torso.Get(), Head.Get(), ArmL.Get(), ArmR.Get(), HandL.Get(), HandR.Get(), LegL.Get(), LegR.Get() })
	{
		ABAssets::ApplyColor(C, SkinColor);
	}
	ABAssets::ApplyColor(Muzzle, FaceColor);
	ABAssets::ApplyColor(Jaw, MouthColor, FLinearColor(0.15f, 0.f, 0.f));
	EyeMaterial = ABAssets::ApplyColor(EyeL, FLinearColor::Black, EyeCalm);
	if (EyeMaterial)
	{
		EyeR->SetMaterial(0, EyeMaterial);
	}

	if (BreathAudio->Sound)
	{
		BreathAudio->AttenuationSettings = NearAttenuation;
		BreathAudio->Play();
	}
	if (HeartbeatAudio->Sound)
	{
		HeartbeatAudio->SetVolumeMultiplier(0.f);
		HeartbeatAudio->Play();
	}

	SetupCustomBody();

	SetState(EABHollowState::Dormant);
	UE_LOG(LogApeBelow, Log, TEXT("%s ready, wakes in %.0f s"), *GetName(), WakeDelay);
}

void AABHollowApe::LoadAssets()
{
	// Sounds (and the custom body below) come from DA_GameContent so they can be swapped without code.
	const UABGameContent& Content = UABGameContent::Get();
	HowlSound = UABGameContent::Load(Content.MonsterHowl);
	StepSound = UABGameContent::Load(Content.MonsterFootstep);
	ScreamSound = UABGameContent::Load(Content.Jumpscare);
	BreathAudio->SetSound(UABGameContent::Load(Content.MonsterBreathLoop));
	HeartbeatAudio->SetSound(UABGameContent::Load(Content.HeartbeatLoop));

	NearAttenuation = ABAssets::MakeAttenuation(this, 1800.f, 150.f);
	FarAttenuation = ABAssets::MakeAttenuation(this, 6000.f, 600.f);
}

void AABHollowApe::SetupCustomBody()
{
	const UABGameContent& Content = UABGameContent::Get();
	UMaterialInterface* MaterialOverride = UABGameContent::Load(Content.MonsterMaterial);

	if (USkeletalMesh* Skeletal = UABGameContent::Load(Content.MonsterSkeletalMesh))
	{
		USkeletalMeshComponent* Body = GetMesh();
		Body->SetSkeletalMesh(Skeletal);
		Body->SetRelativeTransform(Content.MonsterMeshTransform);
		Body->SetVisibility(true);
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		ABAssets::ApplyMaterials(Body, MaterialOverride, FLinearColor::White);
		if (UClass* AnimBP = UABGameContent::LoadClass(Content.MonsterAnimBlueprint))
		{
			Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			Body->SetAnimInstanceClass(AnimBP);
		}
		else
		{
			Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			IdleAnim = UABGameContent::Load(Content.MonsterIdleAnim);
			WalkAnim = UABGameContent::Load(Content.MonsterWalkAnim);
			RunAnim = UABGameContent::Load(Content.MonsterRunAnim);
			HowlAnim = UABGameContent::Load(Content.MonsterHowlAnim);
			CatchAnim = UABGameContent::Load(Content.MonsterCatchAnim);
			WalkAnimSpeed = FMath::Max(1.f, Content.MonsterWalkAnimSpeed);
			RunAnimSpeed = FMath::Max(1.f, Content.MonsterRunAnimSpeed);
			bSkeletalSlots = true;
		}
		bCustomBody = true;
	}
	else if (UStaticMesh* Static = UABGameContent::Load(Content.MonsterStaticMesh))
	{
		CustomStaticBody->SetStaticMesh(Static);
		CustomStaticBody->SetRelativeTransform(Content.MonsterMeshTransform);
		CustomStaticBody->SetVisibility(true);
		ABAssets::ApplyMaterials(CustomStaticBody, MaterialOverride, FLinearColor::White);
		bCustomBody = true;
	}

	if (bCustomBody)
	{
		// Hide the placeholder shapes; Head stays as an invisible marker for eyes, sight and grabbing.
		for (UStaticMeshComponent* C : { Torso.Get(), Head.Get(), Muzzle.Get(), Jaw.Get(), EyeL.Get(), EyeR.Get(),
			ArmL.Get(), ArmR.Get(), HandL.Get(), HandR.Get(), LegL.Get(), LegR.Get() })
		{
			C->SetVisibility(false);
		}
		EyeGlow->SetVisibility(Content.bKeepEyeGlowWithCustomMesh);
		UE_LOG(LogApeBelow, Log, TEXT("%s uses a custom %s body"), *GetName(), bSkeletalSlots || GetMesh()->GetSkeletalMeshAsset() ? TEXT("rigged") : TEXT("static"));
	}
}

void AABHollowApe::PlayOneShotAnim(UAnimSequence* Anim, bool bHoldLastFrame)
{
	if (!bSkeletalSlots || !Anim)
	{
		return;
	}
	GetMesh()->PlayAnimation(Anim, false);
	GetMesh()->SetPlayRate(1.f);
	CurrentLoopAnim = nullptr;
	OneShotUntil = bHoldLastFrame ? TNumericLimits<float>::Max() : GetWorld()->GetTimeSeconds() + Anim->GetPlayLength();
}

void AABHollowApe::UpdateCustomAnimation()
{
	if (!bSkeletalSlots || GetWorld()->GetTimeSeconds() < OneShotUntil)
	{
		return;
	}
	const float Speed = GetVelocity().Size2D();
	UAnimSequence* Want = nullptr;
	float Rate = 1.f;
	if (Speed < 40.f || State == EABHollowState::Dormant)
	{
		Want = IdleAnim ? IdleAnim.Get() : WalkAnim.Get();
		Rate = IdleAnim ? 1.f : 0.f;
	}
	else if (State == EABHollowState::Chase && RunAnim)
	{
		Want = RunAnim;
		Rate = Speed / RunAnimSpeed;
	}
	else
	{
		Want = WalkAnim ? WalkAnim.Get() : RunAnim.Get();
		Rate = Speed / (WalkAnim ? WalkAnimSpeed : RunAnimSpeed);
	}
	if (Want && Want != CurrentLoopAnim)
	{
		GetMesh()->PlayAnimation(Want, true);
		CurrentLoopAnim = Want;
	}
	GetMesh()->SetPlayRate(Rate == 0.f ? 0.f : FMath::Clamp(Rate, 0.4f, 2.5f));
}

void AABHollowApe::WakeUp()
{
	if (State == EABHollowState::Dormant && !bFrozen)
	{
		PlayOneShot(HowlSound, 1.f, 0.9f);
		PlayOneShotAnim(HowlAnim, false);
		LastHowlTime = GetWorld()->GetTimeSeconds();
		SetState(EABHollowState::Patrol);
	}
}

void AABHollowApe::Freeze()
{
	bFrozen = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
}

void AABHollowApe::ReportNoise(const UObject* WorldContext, FVector Location, float Radius)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	for (TActorIterator<AABHollowApe> It(World); It; ++It)
	{
		It->HearNoise(Location, Radius);
	}
}

void AABHollowApe::HearNoise(const FVector& Location, float Radius)
{
	if (bFrozen || State == EABHollowState::Kill || State == EABHollowState::Chase)
	{
		return;
	}
	if (FVector::Dist(Location, GetActorLocation()) > Radius)
	{
		return;
	}
	if (State == EABHollowState::Dormant)
	{
		// Loud enough to wake it early.
		WakeUp();
	}
	LastKnownLocation = Location;
	SetState(EABHollowState::Investigate);
	if (bDebugState)
	{
		DrawDebugSphere(GetWorld(), Location, 40.f, 8, FColor::Orange, false, 2.f);
	}
}

void AABHollowApe::SetState(EABHollowState NewState)
{
	if (State != NewState)
	{
		UE_LOG(LogApeBelow, Log, TEXT("Hollow: %s -> %s"),
			*UEnum::GetValueAsString(State), *UEnum::GetValueAsString(NewState));
	}
	State = NewState;
	StateTime = 0.f;
	RepathTimer = 0.f;
	bHasMoveGoal = false;
	StuckTime = 0.f;
	LookAroundUntil = 0.f;
	InvestigateRetries = 0;

	if (EyeMaterial)
	{
		EyeMaterial->SetVectorParameterValue(TEXT("Emissive"), NewState == EABHollowState::Chase || NewState == EABHollowState::Kill ? EyeHunt : EyeCalm);
	}
	EyeGlow->SetIntensity(NewState == EABHollowState::Chase ? 900.f : (NewState == EABHollowState::Dormant ? 60.f : 250.f));
}

void AABHollowApe::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateTime += DeltaSeconds;

	if (HasAuthority() && !bFrozen)
	{
		if (State == EABHollowState::Dormant)
		{
			if (StateTime >= WakeDelay)
			{
				WakeUp();
			}
		}
		else if (State != EABHollowState::Kill)
		{
			SenseTimer -= DeltaSeconds;
			if (SenseTimer <= 0.f)
			{
				SenseTimer = 0.15f;
				ThinkSenses();
			}
			UpdateMovement(DeltaSeconds);
		}
	}

	UpdateAnimation(DeltaSeconds);
	UpdateCustomAnimation();
	UpdateLocalAudio();

	if (bDebugState && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(9100, 0.f, FColor::Red, FString::Printf(TEXT("Hollow: %s  speed %.0f"),
			*UEnum::GetValueAsString(State), GetVelocity().Size()));
	}
}

bool AABHollowApe::CanSee(const APawn* Candidate, FVector& OutHead) const
{
	OutHead = HeadOf(Candidate);
	const FVector Eye = Head->GetComponentLocation();
	const FVector ToTarget = OutHead - Eye;
	const float Dist = ToTarget.Size();
	if (Dist > SightRange)
	{
		return false;
	}

	const bool bInCone = FVector::DotProduct(GetActorForwardVector(), ToTarget.GetSafeNormal()) >= FMath::Cos(FMath::DegreesToRadians(SightHalfAngle));
	if (!bInCone && Dist > SenseRange)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(HollowSight), false, this);
	Params.AddIgnoredActor(Candidate);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, OutHead, ECC_Visibility, Params);
}

void AABHollowApe::ThinkSenses()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// Pick the closest visible player.
	APawn* Best = nullptr;
	FVector BestHead = FVector::ZeroVector;
	float BestDist = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr;
		FVector HeadLoc;
		if (P && CanSee(P, HeadLoc))
		{
			const float D = FVector::Dist(HeadLoc, GetActorLocation());
			if (D < BestDist)
			{
				Best = P;
				BestHead = HeadLoc;
				BestDist = D;
			}
		}
	}

	if (Best)
	{
		Target = Best;
		LastSeenTime = Now;
		LastKnownLocation = BestHead;
		if (State != EABHollowState::Chase)
		{
			SetState(EABHollowState::Chase);
			if (Now - LastHowlTime > 8.f)
			{
				LastHowlTime = Now;
				PlayOneShot(HowlSound, 1.f, FMath::FRandRange(0.95f, 1.1f));
				PlayOneShotAnim(HowlAnim, false);
			}
		}
	}
	else if (State == EABHollowState::Chase && Now - LastSeenTime > LoseSightTime)
	{
		// Lost it: search where it was last seen.
		SetState(EABHollowState::Investigate);
	}

	// Catch check (also when it can't quite see, e.g. head inside a wall edge).
	if (State == EABHollowState::Chase && Target)
	{
		const FVector TargetHead = HeadOf(Target);
		// Long arms: anything within reach around it counts, wherever it faces.
		const bool bInReach = FVector::Dist2D(TargetHead, GetActorLocation()) <= CatchRadius + 40.f && FMath::Abs(TargetHead.Z - GetActorLocation().Z) < 250.f;
		if (bInReach || FVector::Dist(TargetHead, GetGrabPoint()) <= CatchRadius)
		{
			SetState(EABHollowState::Kill);
			PlayOneShotAnim(CatchAnim, true);
			if (AAIController* AI = Cast<AAIController>(GetController()))
			{
				AI->StopMovement();
			}
			// Jumpscare: put its face right in front of the player's eyes, wherever they were looking.
			FVector ViewDir = (GetActorLocation() - TargetHead).GetSafeNormal2D();
			if (const AABVRPawn* VR = Cast<AABVRPawn>(Target))
			{
				ViewDir = VR->GetEyeTransform().GetRotation().GetForwardVector().GetSafeNormal2D();
			}
			// Its head sits ~48 cm ahead of and ~87 cm above its centre when it rears up.
			// Keep its feet on its own floor height so it never sinks into the ground.
			const FVector Spot = TargetHead + ViewDir * (70.f + 48.f);
			SetActorLocation(FVector(Spot.X, Spot.Y, GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			SetActorRotation((-ViewDir).Rotation());
			UE_LOG(LogApeBelow, Log, TEXT("Hollow jumpscare: player head %s, view %s, hollow now %s (head %s)"),
				*TargetHead.ToCompactString(), *ViewDir.ToCompactString(), *GetActorLocation().ToCompactString(), *Head->GetComponentLocation().ToCompactString());
			PlayOneShot(ScreamSound, 1.f);
			UE_LOG(LogApeBelow, Log, TEXT("Hollow caught %s"), *GetNameSafe(Target));
			if (AABHuntGameMode* GM = GetWorld()->GetAuthGameMode<AABHuntGameMode>())
			{
				GM->OnPlayerCaught(Target, this);
			}
		}
	}
}

FVector AABHollowApe::GetGrabPoint() const
{
	return Head->GetComponentLocation() + GetActorForwardVector() * 40.f;
}

bool AABHollowApe::MoveTo(const FVector& Location, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return false;
	}

	FVector Goal = Location;
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Projected;
		if (Nav->ProjectPointToNavigation(Location, Projected, FVector(400.f, 400.f, 800.f)))
		{
			Goal = Projected.Location;
		}
	}

	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Goal, 60.f, true, true, false, false, nullptr, true);
	MoveGoal = Goal;
	bHasMoveGoal = Result != EPathFollowingRequestResult::Failed;
	return bHasMoveGoal;
}

void AABHollowApe::UpdateMovement(float DeltaSeconds)
{
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return;
	}
	const bool bIdle = AI->GetMoveStatus() == EPathFollowingStatus::Idle;
	const float Now = GetWorld()->GetTimeSeconds();

	// Unstick: if it should be walking but isn't, give up on this goal.
	if (bHasMoveGoal && !bIdle && GetVelocity().Size2D() < 20.f)
	{
		StuckTime += DeltaSeconds;
	}
	else
	{
		StuckTime = 0.f;
	}
	const bool bStuck = StuckTime > 2.5f;

	switch (State)
	{
	case EABHollowState::Patrol:
	{
		if (bIdle || bStuck || !bHasMoveGoal)
		{
			if (LookAroundUntil == 0.f && bHasMoveGoal && !bStuck)
			{
				LookAroundUntil = Now + FMath::FRandRange(1.f, 3.f); // pause and listen
			}
			if (Now >= LookAroundUntil)
			{
				LookAroundUntil = 0.f;
				FNavLocation Point;
				UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
				// Bias wandering toward the players so the cave never goes quiet for long.
				FVector Center = GetActorLocation();
				if (FMath::FRand() < 0.45f)
				{
					if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
					{
						if (PC->GetPawn())
						{
							Center = PC->GetPawn()->GetActorLocation();
						}
					}
				}
				if (Nav && Nav->GetRandomReachablePointInRadius(Center, PatrolRadius, Point))
				{
					MoveTo(Point.Location, PatrolSpeed);
				}
				else
				{
					bHasMoveGoal = false;
				}
			}
		}
		break;
	}
	case EABHollowState::Investigate:
	{
		if (!bHasMoveGoal && StateTime < 0.5f)
		{
			MoveTo(LastKnownLocation, InvestigateSpeed);
		}
		else if ((bIdle || bStuck) && InvestigateRetries < 3 && FVector::Dist2D(GetActorLocation(), LastKnownLocation) > 400.f)
		{
			// The path stopped short (navmesh still building, or a partial path): plan again.
			++InvestigateRetries;
			MoveTo(LastKnownLocation, InvestigateSpeed);
		}
		else if (bIdle || bStuck)
		{
			if (LookAroundUntil == 0.f)
			{
				LookAroundUntil = Now + 3.f;
			}
			// Sniff around, turning slowly.
			AddActorWorldRotation(FRotator(0.f, 70.f * DeltaSeconds, 0.f));
			if (Now >= LookAroundUntil)
			{
				SetState(EABHollowState::Patrol);
			}
		}
		break;
	}
	case EABHollowState::Chase:
	{
		if (!Target)
		{
			break;
		}
		const FVector TargetHead = HeadOf(Target);
		const FVector ToTarget = TargetHead - GetActorLocation();
		if (Now - LastSeenTime < 0.5f && ToTarget.Size2D() < 400.f)
		{
			// Close and in sight: lunge straight at it (the player may be off the navmesh, on a rock or ledge).
			if (bHasMoveGoal)
			{
				AI->StopMovement();
				bHasMoveGoal = false;
			}
			GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
			AddMovementInput(ToTarget.GetSafeNormal2D(), 1.f);
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, ToTarget.Rotation().Yaw, 0.f), DeltaSeconds, 10.f));
			RepathTimer = 0.f;
			break;
		}
		RepathTimer -= DeltaSeconds;
		if (RepathTimer <= 0.f)
		{
			RepathTimer = 0.25f;
			MoveTo(Now - LastSeenTime < 0.5f ? TargetHead : LastKnownLocation, ChaseSpeed);
		}
		break;
	}
	default:
		break;
	}
}

void AABHollowApe::UpdateAnimation(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	const float Time = GetWorld()->GetTimeSeconds();

	// Knuckle-walk: arms swing opposite each other, body bobs, faster when running.
	WalkPhase += DeltaSeconds * (1.5f + Speed / 70.f);
	const float Swing = FMath::Clamp(Speed / 400.f, 0.f, 1.f);
	const float S = FMath::Sin(WalkPhase);
	ShoulderL->SetRelativeRotation(FRotator(35.f * S * Swing + 10.f * Swing, 0.f, -8.f));
	ShoulderR->SetRelativeRotation(FRotator(-35.f * S * Swing + 10.f * Swing, 0.f, 8.f));
	LegL->SetRelativeRotation(FRotator(-20.f * S * Swing, 0.f, 0.f));
	LegR->SetRelativeRotation(FRotator(20.f * S * Swing, 0.f, 0.f));

	const float Breath = FMath::Sin(Time * (State == EABHollowState::Chase ? 7.f : 1.6f));
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, FMath::Abs(FMath::Cos(WalkPhase)) * 8.f * Swing + Breath * 1.5f));
	Torso->SetRelativeScale3D(FVector(0.85f, 0.75f + Breath * 0.02f, 1.25f));

	// Dormant: curled low. Kill: rears up with its jaw open.
	const float Crouch = State == EABHollowState::Dormant ? -35.f : 0.f;
	BodyRoot->AddRelativeLocation(FVector(0.f, 0.f, Crouch));
	const bool bScreaming = State == EABHollowState::Kill || (State == EABHollowState::Chase && Time - LastHowlTime < 1.5f);
	Jaw->SetRelativeLocation(FVector(35.f, 0.f, bScreaming ? -70.f : -48.f));
	if (State == EABHollowState::Kill)
	{
		BodyRoot->AddRelativeLocation(FVector(0.f, 0.f, 25.f));
		ShoulderL->SetRelativeRotation(FRotator(110.f, 0.f, -25.f));
		ShoulderR->SetRelativeRotation(FRotator(110.f, 0.f, 25.f));
	}

	// Head tracks the target while hunting.
	FRotator HeadRot = FRotator::ZeroRotator;
	if (Target && (State == EABHollowState::Chase || State == EABHollowState::Kill))
	{
		const FVector Local = GetActorTransform().InverseTransformPosition(HeadOf(Target));
		HeadRot = Local.Rotation();
		HeadRot.Yaw = FMath::Clamp(HeadRot.Yaw, -70.f, 70.f);
		HeadRot.Pitch = FMath::Clamp(HeadRot.Pitch, -40.f, 50.f);
		HeadRot.Roll = 0.f;
	}
	else if (State == EABHollowState::Investigate)
	{
		HeadRot = FRotator(FMath::Sin(Time * 1.3f) * 10.f, FMath::Sin(Time * 0.9f) * 50.f, FMath::Sin(Time * 2.1f) * 12.f);
	}
	Head->SetRelativeRotation(FMath::RInterpTo(Head->GetRelativeRotation(), HeadRot, DeltaSeconds, 6.f));

	// Heavy footfalls.
	if (Speed > 60.f && FMath::Sin(WalkPhase) * FMath::Sin(LastStepPhase) <= 0.f && WalkPhase != LastStepPhase)
	{
		PlayOneShot(StepSound, FMath::Clamp(Speed / 400.f, 0.35f, 1.f), FMath::FRandRange(0.85f, 1.05f));
	}
	LastStepPhase = WalkPhase;
}

void AABHollowApe::UpdateLocalAudio()
{
	// Heartbeat for the local player, louder as it gets close.
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!HeartbeatAudio->Sound || !PC || !PC->IsLocalController() || !PC->GetPawn())
	{
		return;
	}
	const float Dist = FVector::Dist(HeadOf(PC->GetPawn()), GetActorLocation());
	float Volume = FMath::GetMappedRangeValueClamped(FVector2D(2200.f, 300.f), FVector2D(0.f, 1.f), Dist);
	if (State == EABHollowState::Dormant || bFrozen)
	{
		Volume *= 0.3f;
	}
	if (State == EABHollowState::Chase)
	{
		Volume = FMath::Max(Volume, 0.5f);
	}
	HeartbeatAudio->SetVolumeMultiplier(FMath::Max(Volume, 0.001f));
	HeartbeatAudio->SetPitchMultiplier(State == EABHollowState::Chase ? 1.35f : 1.f);
}

void AABHollowApe::PlayOneShot(USoundBase* Sound, float Volume, float Pitch)
{
	if (Sound)
	{
		USoundAttenuation* Att = Sound == HowlSound || Sound == ScreamSound ? FarAttenuation : NearAttenuation;
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Head->GetComponentLocation(), Volume, Pitch, 0.f, Att);
	}
}
