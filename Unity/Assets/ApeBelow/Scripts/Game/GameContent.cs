using UnityEngine;

namespace ApeBelow
{
    /// <summary>
    /// ONE place to swap the game's models, materials, sounds and monster animations.
    /// Open it from the menu: Ape Below > Game Content (it lives at Assets/ApeBelow/Resources/GameContent).
    /// Drag your own asset into any slot. Clear a slot to use the built-in placeholder.
    /// The player's own body is in the Player prefab instead (Ape Below > Player Prefab).
    /// </summary>
    [CreateAssetMenu(menuName = "Ape Below/Game Content", fileName = "GameContent")]
    public class GameContent : ScriptableObject
    {
        [Header("Monster (the Hollow)")]
        [Tooltip("Any model (.fbx or prefab), rigged or not. Leave empty for the built-in placeholder body. Models should face +Z (Unity's forward) with their feet at the origin.")]
        public GameObject monsterModel;
        [Tooltip("Moves your monster model. Feet go at Y = 0.")]
        public Vector3 monsterModelPosition = Vector3.zero;
        [Tooltip("Turns your monster model (degrees). Use Y = 180 if it faces backwards, Y = 90 or -90 if it faces sideways.")]
        public Vector3 monsterModelRotation = Vector3.zero;
        public Vector3 monsterModelScale = Vector3.one;
        [Tooltip("Optional: force this material on every part of the monster model. Leave empty to keep the model's own materials/textures.")]
        public Material monsterMaterial;
        [Tooltip("Keep the red glow at the monster's eyes when you use your own model.")]
        public bool keepEyeGlowWithCustomModel = true;

        [Header("Monster animations (need a rigged Monster Model)")]
        [Tooltip("Standing / sleeping. Loops.")] public AnimationClip monsterIdleAnim;
        [Tooltip("Patrolling and searching. Loops; plays faster or slower with speed.")] public AnimationClip monsterWalkAnim;
        [Tooltip("Chasing. Loops; plays faster or slower with speed.")] public AnimationClip monsterRunAnim;
        [Tooltip("Plays once when it wakes up or spots you.")] public AnimationClip monsterHowlAnim;
        [Tooltip("Plays once during the jumpscare and holds on its last frame.")] public AnimationClip monsterCatchAnim;
        [Tooltip("Movement speed (m/s) at which the Walk clip plays at normal rate. Raise it if the feet slide forward.")]
        public float monsterWalkAnimSpeed = 2.3f;
        [Tooltip("Movement speed (m/s) at which the Run clip plays at normal rate.")]
        public float monsterRunAnimSpeed = 5.2f;

        [Header("Glowstones")]
        [Tooltip("The pickup crystal model. Leave empty for the built-in crystal.")]
        public GameObject glowstoneModel;
        [Tooltip("Optional material for the crystals. Leave empty: our crystal is tinted and glows per stone; your model keeps its own materials.")]
        public Material glowstoneMaterial;

        [Header("Sounds (any .wav / .ogg / .mp3; loops loop on their own)")]
        public AudioClip caveAmbience;
        [Range(0f, 1f)] public float caveAmbienceVolume = 0.6f;
        [Tooltip("Hand hitting a surface (volume follows hand speed).")] public AudioClip handSlap;
        public AudioClip glowstonePickup;
        [Tooltip("Loops on the monster.")] public AudioClip monsterBreathLoop;
        public AudioClip monsterFootstep;
        [Tooltip("When it wakes up and when it spots you.")] public AudioClip monsterHowl;
        public AudioClip jumpscare;
        [Tooltip("Loops; louder the closer the monster gets.")] public AudioClip heartbeatLoop;
        public AudioClip winSting;

        static GameContent cached;

        /// <summary>The GameContent asset in Resources, or empty defaults. Never null.</summary>
        public static GameContent Get()
        {
            if (!cached) cached = Resources.Load<GameContent>("GameContent");
            if (!cached) cached = CreateInstance<GameContent>();
            return cached;
        }
    }
}
