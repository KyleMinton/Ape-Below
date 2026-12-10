#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ABGameContent.generated.h"

class UStaticMesh;
class USkeletalMesh;
class UAnimSequence;
class UAnimInstance;
class UMaterialInterface;
class USoundBase;

/**
 * ONE place to swap the game's models, materials (textures) and sounds.
 *
 * Open Content/ApeBelow/Data/DA_GameContent and drag your own assets into any slot.
 * Clear a slot to fall back to the built-in placeholder. Changes apply the next time you press Play.
 *
 * Materials: a slot left empty keeps the material your model was imported with (so imported
 * textures just work). Our own vertex-coloured placeholders use the M_AB_Master material
 * instances (MI_*), which have a BaseTexture slot you can fill.
 */
UCLASS(BlueprintType)
class APEBELOW_API UABGameContent : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UABGameContent();

	/** The DA_GameContent asset if it exists, otherwise the built-in defaults. Never null. */
	static const UABGameContent& Get();

	// ---------------------------------------------------------------- Player avatar
	// Unrigged parts placed from head and hand tracking. Pivots: torso at the neck, head at its
	// centre, hands at the palm with fingers along +X. Fine-tune placement on BP_ABVRPawn > Avatar.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1 Player Avatar")
	TSoftObjectPtr<UStaticMesh> AvatarTorso;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1 Player Avatar")
	TSoftObjectPtr<UStaticMesh> AvatarHead;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1 Player Avatar")
	TSoftObjectPtr<UStaticMesh> AvatarHandLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1 Player Avatar")
	TSoftObjectPtr<UStaticMesh> AvatarHandRight;

	/** Stretched from shoulder to wrist; model it 100 cm long along +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1 Player Avatar")
	TSoftObjectPtr<UStaticMesh> AvatarArm;

	/** Optional: used on every avatar part instead of their own materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1 Player Avatar")
	TSoftObjectPtr<UMaterialInterface> AvatarMaterial;

	// ---------------------------------------------------------------- Monster
	// Leave both meshes empty to use the built-in placeholder body.

	/** A rigged monster. Takes priority over the static mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2 Monster")
	TSoftObjectPtr<USkeletalMesh> MonsterSkeletalMesh;

	// ---------------------------------------------------------------- Monster animations
	// Import an FBX animation onto the monster's skeleton, then drop it in a slot. Any slot can be
	// empty (it falls back to the next sensible one). Looping slots loop; one-shots play once.

	/** Standing / sleeping. Loops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	TSoftObjectPtr<UAnimSequence> MonsterIdleAnim;

	/** Patrolling and searching. Loops; plays faster or slower with speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	TSoftObjectPtr<UAnimSequence> MonsterWalkAnim;

	/** Chasing. Loops; plays faster or slower with speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	TSoftObjectPtr<UAnimSequence> MonsterRunAnim;

	/** One-shot when it wakes up or spots you. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	TSoftObjectPtr<UAnimSequence> MonsterHowlAnim;

	/** One-shot during the jumpscare (holds on the last frame). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	TSoftObjectPtr<UAnimSequence> MonsterCatchAnim;

	/** Walk/run speed (cm/s) at which those animations play at normal rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	float MonsterWalkAnimSpeed = 230.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	float MonsterRunAnimSpeed = 520.f;

	/**
	 * Advanced: your own Animation Blueprint instead of the slots above. It can read the monster's
	 * speed (Get Velocity) and state (Get Hollow State) from Try Get Pawn Owner cast to ABHollowApe.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2b Monster Animations")
	TSoftClassPtr<UAnimInstance> MonsterAnimBlueprint;

	/** An unrigged monster (it will glide, with a little bob). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2 Monster")
	TSoftObjectPtr<UStaticMesh> MonsterStaticMesh;

	/** Optional material override for the custom monster mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2 Monster")
	TSoftObjectPtr<UMaterialInterface> MonsterMaterial;

	/**
	 * Placement of the custom mesh relative to the monster's capsule centre (feet are at Z = -115).
	 * Models exported from Blender usually need Yaw -90 to face forward (+X).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2 Monster")
	FTransform MonsterMeshTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -115.f));

	/** Keep the red point light at the monster's eyes when a custom mesh is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2 Monster")
	bool bKeepEyeGlowWithCustomMesh = true;

	// ---------------------------------------------------------------- Pickups
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3 Pickups")
	TSoftObjectPtr<UStaticMesh> GlowstoneMesh;

	/** Optional material override for the glowstone (otherwise tinted and glowing per stone). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3 Pickups")
	TSoftObjectPtr<UMaterialInterface> GlowstoneMaterial;

	// ---------------------------------------------------------------- Sounds
	// Any USoundBase works: an imported .wav (Sound Wave) or a Sound Cue / MetaSound.
	// Loops (ambience, breath, heartbeat) need Looping ticked on the Sound Wave.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> CaveAmbience;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds", meta = (ClampMin = "0", ClampMax = "4"))
	float CaveAmbienceVolume = 0.6f;

	/** Hand hitting a surface (volume follows hand speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> HandSlap;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> GlowstonePickup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> MonsterBreathLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> MonsterFootstep;

	/** When it wakes up and when it spots you. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> MonsterHowl;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> Jumpscare;

	/** Plays louder the closer the monster gets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> HeartbeatLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4 Sounds")
	TSoftObjectPtr<USoundBase> WinSting;

	// ---------------------------------------------------------------- Loading helpers
	template <typename T>
	static T* Load(const TSoftObjectPtr<T>& Ptr) { return Ptr.IsNull() ? nullptr : Ptr.LoadSynchronous(); }

	template <typename T>
	static UClass* LoadClass(const TSoftClassPtr<T>& Ptr) { return Ptr.IsNull() ? nullptr : Ptr.LoadSynchronous(); }
};
