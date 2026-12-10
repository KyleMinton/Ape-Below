#include "Player/ABVRPawn.h"
#include "Player/ABXRTrackingSource.h"
#include "Player/ABSimulatedTrackingSource.h"
#include "Locomotion/ABPhysicalLocomotionComponent.h"
#include "Player/ABGibbonAvatarComponent.h"
#include "AI/ABHollowApe.h"
#include "Game/ABAssets.h"
#include "Game/ABGameContent.h"
#include "ApeBelow.h"

#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Kismet/GameplayStatics.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "MotionControllerComponent.h"
#include "UObject/ConstructorHelpers.h"

AABVRPawn::AABVRPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// Movement is simulated by the owning client. Until Phase 2 sends it to the server,
	// don't let the server's copy overwrite the client's position.
	SetReplicatingMovement(false);
	AutoPossessAI = EAutoPossessAI::Disabled;

	BodyCollision = CreateDefaultSubobject<USphereComponent>(TEXT("BodyCollision"));
	BodyCollision->InitSphereRadius(20.f);
	BodyCollision->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	RootComponent = BodyCollision;

	VROrigin = CreateDefaultSubobject<USceneComponent>(TEXT("VROrigin"));
	VROrigin->SetupAttachment(BodyCollision);
	VROrigin->SetRelativeLocation(FVector(0.f, 0.f, FloorOffset));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(VROrigin);
	Camera->bLockToHmd = true;

	LeftController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("LeftController"));
	LeftController->SetupAttachment(VROrigin);
	LeftController->SetTrackingMotionSource(FName(TEXT("Left")));

	RightController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("RightController"));
	RightController->SetupAttachment(VROrigin);
	RightController->SetTrackingMotionSource(FName(TEXT("Right")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	auto MakeHand = [this](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(VROrigin);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetRelativeScale3D(FVector(0.08f)); // engine sphere is 100 cm -> 8 cm hand
		return Mesh;
	};
	LeftHandMesh = MakeHand(TEXT("LeftHandMesh"));
	RightHandMesh = MakeHand(TEXT("RightHandMesh"));
	if (SphereMesh.Succeeded())
	{
		LeftHandMesh->SetStaticMesh(SphereMesh.Object);
		RightHandMesh->SetStaticMesh(SphereMesh.Object);
	}

	XRTrackingSource = CreateDefaultSubobject<UABXRTrackingSource>(TEXT("XRTrackingSource"));
	SimulatedTrackingSource = CreateDefaultSubobject<UABSimulatedTrackingSource>(TEXT("SimulatedTrackingSource"));
	Locomotion = CreateDefaultSubobject<UABPhysicalLocomotionComponent>(TEXT("Locomotion"));

	Avatar = CreateDefaultSubobject<UABGibbonAvatarComponent>(TEXT("Avatar"));
	Avatar->SetupAttachment(VROrigin);

	// The gibbon parts are real components so they show (and can be swapped) in the Blueprint.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TorsoAsset(TEXT("/Game/ApeBelow/Characters/Gibbon/SM_GibbonTorso.SM_GibbonTorso"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HeadAsset(TEXT("/Game/ApeBelow/Characters/Gibbon/SM_GibbonHead.SM_GibbonHead"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HandLAsset(TEXT("/Game/ApeBelow/Characters/Gibbon/SM_GibbonHand_L.SM_GibbonHand_L"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HandRAsset(TEXT("/Game/ApeBelow/Characters/Gibbon/SM_GibbonHand_R.SM_GibbonHand_R"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArmAsset(TEXT("/Game/ApeBelow/Characters/Gibbon/SM_GibbonArm.SM_GibbonArm"));
	auto MakePart = [this](const TCHAR* Name, UStaticMesh* PartMesh) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Avatar);
		Part->SetStaticMesh(PartMesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		return Part;
	};
	AvatarTorso = MakePart(TEXT("AvatarTorso"), TorsoAsset.Object);
	AvatarHead = MakePart(TEXT("AvatarHead"), HeadAsset.Object);
	AvatarHandL = MakePart(TEXT("AvatarHandL"), HandLAsset.Object);
	AvatarHandR = MakePart(TEXT("AvatarHandR"), HandRAsset.Object);
	AvatarArmL = MakePart(TEXT("AvatarArmL"), ArmAsset.Object);
	AvatarArmR = MakePart(TEXT("AvatarArmR"), ArmAsset.Object);
	Avatar->SetParts(AvatarTorso, AvatarHead, AvatarHandL, AvatarHandR, AvatarArmL, AvatarArmR);
	Avatar->ApplyRestPose();

	HeadLamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadLamp"));
	HeadLamp->SetupAttachment(Camera);
	HeadLamp->SetRelativeLocation(FVector(2.f, 0.f, 0.f));
	HeadLamp->SetLightColor(FLinearColor(0.85f, 0.88f, 1.f));
	HeadLamp->SetIntensity(9000.f);
	HeadLamp->SetAttenuationRadius(2200.f);
	HeadLamp->SetInnerConeAngle(18.f);
	HeadLamp->SetOuterConeAngle(42.f);
	HeadLamp->SetCastShadows(false);

	BodyGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("BodyGlow"));
	BodyGlow->SetupAttachment(Camera);
	BodyGlow->SetRelativeLocation(FVector(45.f, 0.f, -45.f));
	BodyGlow->SetLightColor(FLinearColor(0.7f, 0.75f, 1.f));
	BodyGlow->SetIntensity(350.f);
	BodyGlow->SetAttenuationRadius(450.f);
	BodyGlow->SetCastShadows(false);

	// Text faces -X by default, so turn it to face the camera.
	MessageText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MessageText"));
	MessageText->SetupAttachment(Camera);
	MessageText->SetRelativeLocation(FVector(90.f, 0.f, 0.f));
	MessageText->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	MessageText->SetHorizontalAlignment(EHTA_Center);
	MessageText->SetVerticalAlignment(EVRTA_TextCenter);
	MessageText->SetWorldSize(4.5f);
	MessageText->SetText(FText::GetEmpty());
	MessageText->SetCastShadow(false);
	MessageText->SetOnlyOwnerSee(true);

	WristText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("WristText"));
	WristText->SetupAttachment(VROrigin);
	WristText->SetUsingAbsoluteRotation(true);
	WristText->SetHorizontalAlignment(EHTA_Center);
	WristText->SetVerticalAlignment(EVRTA_TextBottom);
	WristText->SetWorldSize(4.f);
	WristText->SetTextRenderColor(FColor(110, 220, 255));
	WristText->SetText(FText::GetEmpty());
	WristText->SetCastShadow(false);
	WristText->SetOnlyOwnerSee(true);
}

void AABVRPawn::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Re-pose after Blueprint edits (scale, rest height, new meshes) so the viewport stays right.
	Avatar->SetParts(AvatarTorso, AvatarHead, AvatarHandL, AvatarHandR, AvatarArmL, AvatarArmR);
	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		Avatar->ApplyRestPose();
	}
}

void AABVRPawn::BeginPlay()
{
	Super::BeginPlay();

	BodyCollision->SetSphereRadius(Locomotion->GetParams().BodyRadius);
	VROrigin->SetRelativeLocation(FVector(0.f, 0.f, FloorOffset));
	XRTrackingSource->Initialize(Camera, LeftController, RightController);

	ChooseTrackingSource();

	SlapSound = UABGameContent::Load(UABGameContent::Get().HandSlap);
	Avatar->SetParts(AvatarTorso, AvatarHead, AvatarHandL, AvatarHandR, AvatarArmL, AvatarArmR);
	Avatar->StartTracking();
	if (Avatar->HasHands())
	{
		LeftHandMesh->SetVisibility(false);
		RightHandMesh->SetVisibility(false);
	}
}

void AABVRPawn::ChooseTrackingSource()
{
	bUsingXR = !bForceSimulatedTracking && UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();

	// Floor-level tracking origin is set in BP_ABVRPawn BeginPlay ("Set Tracking Origin" = Local Floor).
	ActiveSource = bUsingXR ? static_cast<UABTrackingSource*>(XRTrackingSource) : static_cast<UABTrackingSource*>(SimulatedTrackingSource);

	UE_LOG(LogApeBelow, Log, TEXT("%s tracking source: %s"), *GetName(), bUsingXR ? TEXT("OpenXR") : TEXT("Simulated"));
}

void AABVRPawn::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (VRMappingContext)
			{
				Subsystem->AddMappingContext(VRMappingContext, 0);
			}
		}
	}
}

void AABVRPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogApeBelow, Warning, TEXT("AABVRPawn needs the Enhanced Input component (check DefaultInput.ini)."));
		return;
	}

	// Triggered fires every frame the value is non-zero; Completed fires when it returns to zero.
	auto BindAxis = [this, Input](UInputAction* Action, void (AABVRPawn::*Handler)(const FInputActionValue&))
	{
		if (Action)
		{
			Input->BindAction(Action, ETriggerEvent::Triggered, this, Handler);
			Input->BindAction(Action, ETriggerEvent::Completed, this, Handler);
		}
	};
	BindAxis(GripLeftAction, &AABVRPawn::OnGripLeft);
	BindAxis(GripRightAction, &AABVRPawn::OnGripRight);
	BindAxis(TriggerLeftAction, &AABVRPawn::OnTriggerLeft);
	BindAxis(TriggerRightAction, &AABVRPawn::OnTriggerRight);

	if (MenuAction)
	{
		Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AABVRPawn::OnMenu);
	}
}

void AABVRPawn::OnGripLeft(const FInputActionValue& Value)     { if (bUsingXR) { XRTrackingSource->SetGrip(EABHand::Left, Value.Get<float>()); } }
void AABVRPawn::OnGripRight(const FInputActionValue& Value)    { if (bUsingXR) { XRTrackingSource->SetGrip(EABHand::Right, Value.Get<float>()); } }
void AABVRPawn::OnTriggerLeft(const FInputActionValue& Value)  { if (bUsingXR) { XRTrackingSource->SetTrigger(EABHand::Left, Value.Get<float>()); } }
void AABVRPawn::OnTriggerRight(const FInputActionValue& Value) { if (bUsingXR) { XRTrackingSource->SetTrigger(EABHand::Right, Value.Get<float>()); } }

void AABVRPawn::OnMenu(const FInputActionValue& Value)
{
	UE_LOG(LogApeBelow, Log, TEXT("Menu pressed"));
}

void AABVRPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsLocallyControlled() || !ActiveSource)
	{
		return; // Remote pawns are driven by replicated state from Phase 2.
	}

	// Without a headset, update the fake head/hands and drive the camera from them.
	if (!bUsingXR)
	{
		SimulatedTrackingSource->UpdateSimulation(DeltaSeconds);
		Camera->SetRelativeTransform(ActiveSource->GetHeadTransform());
	}

	Locomotion->Simulate(DeltaSeconds, *ActiveSource, GetActorQuat(), VROrigin->GetComponentLocation());
	ApplyLocomotion();
	UpdateSlaps(DeltaSeconds);
	UpdateUI(DeltaSeconds);

	if (bShowTrackingDebug)
	{
		DrawTrackingDebug();
	}
}

FTransform AABVRPawn::GetHeadWorldTransform() const
{
	return ActiveSource ? ActiveSource->GetHeadTransform() * VROrigin->GetComponentTransform() : GetActorTransform();
}

FTransform AABVRPawn::GetHandWorldTransform(EABHand Hand) const
{
	return ActiveSource ? ActiveSource->GetHandTransform(Hand) * VROrigin->GetComponentTransform() : GetActorTransform();
}

void AABVRPawn::ApplyLocomotion()
{
	// The actor (body sphere) sits at the head; the VR origin sits at the simulated playspace.
	const FVector Playspace = Locomotion->GetRenderPlayspace();
	const FVector HeadWorld = Playspace + GetActorQuat().RotateVector(ActiveSource->GetHeadTransform().GetLocation());
	SetActorLocation(HeadWorld);
	VROrigin->SetWorldLocation(Playspace);

	// Hands are drawn where the solver stopped them, rotated like the real hands.
	const FQuat OriginRot = VROrigin->GetComponentQuat();
	LeftHandMesh->SetWorldLocationAndRotation(
		Locomotion->GetHandRenderPosition(EABHand::Left),
		OriginRot * ActiveSource->GetHandTransform(EABHand::Left).GetRotation());
	RightHandMesh->SetWorldLocationAndRotation(
		Locomotion->GetHandRenderPosition(EABHand::Right),
		OriginRot * ActiveSource->GetHandTransform(EABHand::Right).GetRotation());

	// The camera follows the HMD on its own; use it for the avatar head so they never disagree.
	const FTransform CameraWorld = Camera->GetComponentTransform();
	Avatar->UpdateAvatar(CameraWorld,
		LeftHandMesh->GetComponentLocation(), LeftHandMesh->GetComponentQuat(),
		RightHandMesh->GetComponentLocation(), RightHandMesh->GetComponentQuat(),
		GetWorld()->GetDeltaSeconds());
}

FTransform AABVRPawn::GetEyeTransform() const
{
	return Camera ? Camera->GetComponentTransform() : GetActorTransform();
}

FVector AABVRPawn::GetRenderedHandLocation(EABHand Hand) const
{
	return Locomotion ? Locomotion->GetHandRenderPosition(Hand) : GetActorLocation();
}

void AABVRPawn::UpdateSlaps(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	for (int32 i = 0; i < 2; ++i)
	{
		const EABHand Hand = i == 0 ? EABHand::Left : EABHand::Right;
		const FVector Pos = GetRenderedHandLocation(Hand);
		const bool bTouching = Locomotion->IsHandTouching(Hand);
		SlapCooldown[i] -= DeltaSeconds;

		if (bTouching && !bPrevTouching[i] && SlapCooldown[i] <= 0.f)
		{
			// Speed of the hand coming in (relative to the world, so running into a wall counts).
			const float Speed = FVector::Dist(Pos, PrevHandPos[i]) / DeltaSeconds;
			if (Speed > QuietSlapSpeed)
			{
				const float Loud = FMath::Clamp((Speed - QuietSlapSpeed) / FMath::Max(LoudSlapSpeed - QuietSlapSpeed, 1.f), 0.f, 1.f);
				if (SlapSound)
				{
					UGameplayStatics::PlaySoundAtLocation(this, SlapSound, Pos, FMath::Lerp(0.25f, 1.f, Loud), FMath::FRandRange(0.9f, 1.15f));
				}
				AABHollowApe::ReportNoise(this, Pos, FMath::Lerp(SlapHearingRange.X, SlapHearingRange.Y, Loud));
				SlapCooldown[i] = 0.12f;
			}
		}
		bPrevTouching[i] = bTouching;
		PrevHandPos[i] = Pos;
	}
}

void AABVRPawn::ShowMessage(const FString& Message, float Duration, FLinearColor Color)
{
	MessageText->SetText(FText::FromString(Message));
	MessageText->SetTextRenderColor(Color.ToFColor(true));
	MessageTimeLeft = Duration;
}

void AABVRPawn::SetObjective(int32 Collected, int32 Required)
{
	WristText->SetText(FText::FromString(FString::Printf(TEXT("GLOWSTONES %d/%d"), Collected, Required)));
}

void AABVRPawn::UpdateUI(float DeltaSeconds)
{
	if (MessageTimeLeft > 0.f)
	{
		MessageTimeLeft -= DeltaSeconds;
		if (MessageTimeLeft <= 0.f)
		{
			MessageText->SetText(FText::GetEmpty());
		}
	}

	// Counter floats just above the left wrist, turned toward the eyes.
	const FVector Hand = GetRenderedHandLocation(EABHand::Left);
	const FVector TextPos = Hand + FVector(0.f, 0.f, 12.f);
	const FVector ToEye = Camera->GetComponentLocation() - TextPos;
	WristText->SetWorldLocationAndRotation(TextPos, FRotator(0.f, ToEye.Rotation().Yaw, 0.f));
}

void AABVRPawn::DrawTrackingDebug() const
{
	if (!GEngine)
	{
		return;
	}

	const FVector L = ActiveSource->GetHandTransform(EABHand::Left).GetLocation();
	const FVector R = ActiveSource->GetHandTransform(EABHand::Right).GetLocation();

	GEngine->AddOnScreenDebugMessage(9001, 0.f, FColor::Cyan, FString::Printf(
		TEXT("Source: %s | Head %s | Speed %.0f cm/s | Touch L%d R%d"),
		bUsingXR ? TEXT("OpenXR") : TEXT("Simulated"),
		*ActiveSource->GetHeadTransform().GetLocation().ToCompactString(),
		Locomotion->GetVelocity().Size(),
		Locomotion->IsHandTouching(EABHand::Left) ? 1 : 0, Locomotion->IsHandTouching(EABHand::Right) ? 1 : 0));
	GEngine->AddOnScreenDebugMessage(9002, 0.f, FColor::Green, FString::Printf(
		TEXT("Left  grip %.2f trig %.2f tracked %d | %s"),
		ActiveSource->GetGrip(EABHand::Left), ActiveSource->GetTrigger(EABHand::Left),
		ActiveSource->IsHandTracked(EABHand::Left) ? 1 : 0, *L.ToCompactString()));
	GEngine->AddOnScreenDebugMessage(9003, 0.f, FColor::Yellow, FString::Printf(
		TEXT("Right grip %.2f trig %.2f tracked %d | %s"),
		ActiveSource->GetGrip(EABHand::Right), ActiveSource->GetTrigger(EABHand::Right),
		ActiveSource->IsHandTracked(EABHand::Right) ? 1 : 0, *R.ToCompactString()));
}
