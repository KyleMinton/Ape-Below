#include "Player/ABVRPawn.h"
#include "Player/ABXRTrackingSource.h"
#include "Player/ABSimulatedTrackingSource.h"
#include "ApeBelow.h"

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
	AutoPossessAI = EAutoPossessAI::Disabled;

	BodyCollision = CreateDefaultSubobject<USphereComponent>(TEXT("BodyCollision"));
	BodyCollision->InitSphereRadius(BodyRadius);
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
}

void AABVRPawn::BeginPlay()
{
	Super::BeginPlay();

	BodyCollision->SetSphereRadius(BodyRadius);
	VROrigin->SetRelativeLocation(FVector(0.f, 0.f, FloorOffset));
	XRTrackingSource->Initialize(Camera, LeftController, RightController);

	ChooseTrackingSource();
}

void AABVRPawn::ChooseTrackingSource()
{
	bUsingXR = !bForceSimulatedTracking && UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();

	// Floor-level tracking origin is set in BP_ABVRPawn BeginPlay ("Set Tracking Origin" = Local Floor).
	ActiveSource = bUsingXR ? static_cast<UABTrackingSource*>(XRTrackingSource) : static_cast<UABTrackingSource*>(SimulatedTrackingSource);

	// Only the simulated source needs to tick (it reads mouse/keyboard).
	SimulatedTrackingSource->SetComponentTickEnabled(!bUsingXR && IsLocallyControlled());

	UE_LOG(LogApeBelow, Log, TEXT("%s tracking source: %s"), *GetName(), bUsingXR ? TEXT("OpenXR") : TEXT("Simulated"));
}

void AABVRPawn::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// Possession can happen after BeginPlay; re-check whether we should simulate.
	if (SimulatedTrackingSource)
	{
		SimulatedTrackingSource->SetComponentTickEnabled(!bUsingXR && IsLocallyControlled());
	}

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

	// Without a headset, drive the camera from the simulated head.
	if (!bUsingXR)
	{
		Camera->SetRelativeTransform(ActiveSource->GetHeadTransform());
	}

	UpdateHandVisuals();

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

void AABVRPawn::UpdateHandVisuals()
{
	// Milestone 7 replaces this: hands will be drawn where the locomotion solver
	// stops them (at surfaces), not where the controllers are.
	LeftHandMesh->SetRelativeLocationAndRotation(
		ActiveSource->GetHandTransform(EABHand::Left).GetLocation(),
		ActiveSource->GetHandTransform(EABHand::Left).GetRotation());
	RightHandMesh->SetRelativeLocationAndRotation(
		ActiveSource->GetHandTransform(EABHand::Right).GetLocation(),
		ActiveSource->GetHandTransform(EABHand::Right).GetRotation());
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
		TEXT("Source: %s | Head %s"),
		bUsingXR ? TEXT("OpenXR") : TEXT("Simulated"),
		*ActiveSource->GetHeadTransform().GetLocation().ToCompactString()));
	GEngine->AddOnScreenDebugMessage(9002, 0.f, FColor::Green, FString::Printf(
		TEXT("Left  grip %.2f trig %.2f tracked %d | %s"),
		ActiveSource->GetGrip(EABHand::Left), ActiveSource->GetTrigger(EABHand::Left),
		ActiveSource->IsHandTracked(EABHand::Left) ? 1 : 0, *L.ToCompactString()));
	GEngine->AddOnScreenDebugMessage(9003, 0.f, FColor::Yellow, FString::Printf(
		TEXT("Right grip %.2f trig %.2f tracked %d | %s"),
		ActiveSource->GetGrip(EABHand::Right), ActiveSource->GetTrigger(EABHand::Right),
		ActiveSource->IsHandTracked(EABHand::Right) ? 1 : 0, *R.ToCompactString()));
}
