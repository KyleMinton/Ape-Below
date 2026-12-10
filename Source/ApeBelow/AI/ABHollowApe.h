#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ABHollowApe.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class USoundBase;
class USoundAttenuation;
class AAIController;
class APawn;

UENUM(BlueprintType)
enum class EABHollowState : uint8
{
	Dormant,     // asleep in its lair until the wake delay runs out
	Patrol,      // wandering the cave
	Investigate, // walking to the last noise it heard
	Chase,       // sees a player
	Kill         // caught someone; the round is over
};

/**
 * The Hollow: a tall, pale cave ape that hunts by sound and sight.
 * Placeholder body built from engine shapes. Server-authoritative brain,
 * driven by AAIController MoveTo on the level's navmesh.
 *
 * Players make noise by slapping surfaces hard (see AABVRPawn),
 * so moving fast is loud and gets it coming.
 */
UCLASS()
class APEBELOW_API AABHollowApe : public ACharacter
{
	GENERATED_BODY()

public:
	AABHollowApe();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Any gameplay noise: every Hollow within Radius may come to look. */
	UFUNCTION(BlueprintCallable, Category = "Ape Below|Hollow", meta = (WorldContext = "WorldContext"))
	static void ReportNoise(const UObject* WorldContext, FVector Location, float Radius);

	/** Ends Dormant early (the game mode wakes it after its grace period). */
	UFUNCTION(BlueprintCallable, Category = "Ape Below|Hollow")
	void WakeUp();

	/** Stops hunting (used when the round ends). */
	UFUNCTION(BlueprintCallable, Category = "Ape Below|Hollow")
	void Freeze();

	UFUNCTION(BlueprintPure, Category = "Ape Below|Hollow")
	EABHollowState GetHollowState() const { return State; }

	// --- Tuning ---

	/** Seconds after the round starts before it wakes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ape Below|Hollow")
	float WakeDelay = 20.f;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float PatrolSpeed = 230.f;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float InvestigateSpeed = 380.f;

	/** Arm-locomotion players burst to ~6-7 m/s, so a good runner can still escape. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float ChaseSpeed = 520.f;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float SightRange = 2600.f;

	/** Half-angle of its vision cone, degrees. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float SightHalfAngle = 65.f;

	/** Inside this range it notices a player in any direction (smell / breath). */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float SenseRange = 450.f;

	/** Seconds without seeing the player before a chase becomes a search. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float LoseSightTime = 3.5f;

	/** Distance from its grabbing point to the player's head that counts as caught. */
	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float CatchRadius = 140.f;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Hollow")
	float PatrolRadius = 3500.f;

	UPROPERTY(EditAnywhere, Category = "Ape Below|Debug")
	bool bDebugState = false;

protected:
	// --- Body (placeholder shapes) ---
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<USceneComponent> BodyRoot;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> Torso;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> Muzzle;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> Jaw;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> EyeL;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> EyeR;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<USceneComponent> ShoulderL;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<USceneComponent> ShoulderR;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> ArmL;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> ArmR;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> HandL;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> HandR;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> LegL;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> LegR;
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UPointLightComponent> EyeGlow;

	/** Unrigged custom body from DA_GameContent (the rigged one uses the Character's Mesh). */
	UPROPERTY(VisibleAnywhere, Category = "Body") TObjectPtr<UStaticMeshComponent> CustomStaticBody;

	// --- Sound ---
	UPROPERTY(VisibleAnywhere, Category = "Sound") TObjectPtr<UAudioComponent> BreathAudio;
	UPROPERTY(VisibleAnywhere, Category = "Sound") TObjectPtr<UAudioComponent> HeartbeatAudio;

private:
	void BuildBody();
	void LoadAssets();
	void SetState(EABHollowState NewState);
	void ThinkSenses();
	void UpdateMovement(float DeltaSeconds);
	void UpdateAnimation(float DeltaSeconds);
	void UpdateLocalAudio();
	bool CanSee(const APawn* Target, FVector& OutHeadLocation) const;
	void HearNoise(const FVector& Location, float Radius);
	bool MoveTo(const FVector& Location, float Speed);
	FVector GetGrabPoint() const;
	void PlayOneShot(USoundBase* Sound, float Volume = 1.f, float Pitch = 1.f);
	void SetupCustomBody();
	void UpdateCustomAnimation();
	void PlayOneShotAnim(class UAnimSequence* Anim, bool bHoldLastFrame);

	UPROPERTY(Transient) TObjectPtr<USoundBase> HowlSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> StepSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> ScreamSound;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> NearAttenuation;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> FarAttenuation;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> EyeMaterial;

	UPROPERTY(Transient) TObjectPtr<APawn> Target;

	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> IdleAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> WalkAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> RunAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> HowlAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> CatchAnim;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequence> CurrentLoopAnim;
	bool bCustomBody = false;
	bool bSkeletalSlots = false; // skeletal mesh driven by the animation slots (not an Anim Blueprint)
	float OneShotUntil = 0.f;
	float WalkAnimSpeed = 230.f;
	float RunAnimSpeed = 520.f;

	EABHollowState State = EABHollowState::Dormant;
	float StateTime = 0.f;
	float SenseTimer = 0.f;
	float RepathTimer = 0.f;
	float LastSeenTime = -1000.f;
	float LastHowlTime = -1000.f;
	float StuckTime = 0.f;
	float WalkPhase = 0.f;
	float LastStepPhase = 0.f;
	float LookAroundUntil = 0.f;
	/** Times the current search has re-planned after its path stopped short. */
	int32 InvestigateRetries = 0;
	FVector LastKnownLocation = FVector::ZeroVector;
	FVector MoveGoal = FVector::ZeroVector;
	bool bHasMoveGoal = false;
	bool bFrozen = false;
};
