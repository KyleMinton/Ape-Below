using UnityEngine;

namespace ApeBelow
{
    /// <summary>
    /// Every tunable arm-locomotion number (metres, seconds). Values are read every frame,
    /// so edits made while playing take effect immediately.
    /// Defaults match the open-source GorillaLocomotion reference ("genre standard").
    /// Open it from the menu: Ape Below > Locomotion Settings.
    /// </summary>
    [CreateAssetMenu(menuName = "Ape Below/Locomotion Settings", fileName = "LocomotionSettings")]
    public class LocomotionSettings : ScriptableObject
    {
        [Header("Simulation")]
        [Tooltip("Simulation steps per second. Fixed so jumps are identical at 72, 90 and 120 Hz.")]
        [Range(60, 240)] public float stepRate = 120f;
        [Tooltip("Max steps per frame (prevents a spiral after a hitch).")]
        [Range(1, 8)] public int maxStepsPerFrame = 4;
        [Tooltip("Max slide iterations when the body hits something.")]
        [Range(1, 6)] public int maxSlideIterations = 3;
        [Tooltip("What the body and hands collide with.")]
        public LayerMask collisionMask = ~((1 << Layers.Player) | (1 << Layers.Hollow) | (1 << Layers.Pickup) | (1 << 2));

        [Header("Body")]
        [Tooltip("Radius of the body collision: a capsule whose top is centred on the head.")]
        [Min(0.05f)] public float bodyRadius = 0.2f;
        [Tooltip("How far the body capsule reaches below the head centre (to the centre of its bottom sphere). 0 = head-only sphere.")]
        [Range(0f, 2f)] public float bodyHeight = 0.6f;

        [Header("Hands")]
        [Tooltip("Hand collision sphere.")]
        [Min(0.01f)] public float handRadius = 0.05f;
        [Tooltip("Hands are clamped to this distance from the head. Genre standard: 1.5.")]
        [Min(0.2f)] public float maxArmLength = 1.5f;
        [Tooltip("A hand held at a surface farther than this from its real position lets go. Genre standard: 1.")]
        [Min(0.01f)] public float unstickDistance = 1f;

        [Header("Air")]
        public float gravity = 9.81f;
        [Tooltip("Fraction of velocity lost per second in the air. Genre standard: 0.")]
        [Range(0f, 5f)] public float airDrag = 0f;

        [Header("Ground")]
        [Tooltip("How fast the body stops sliding when it rests on the ground with no hands touching (per second).")]
        [Min(0f)] public float groundFriction = 12f;
        [Tooltip("Below this horizontal speed on the ground the body stops completely (m/s).")]
        [Min(0f)] public float groundStopSpeed = 0.1f;
        [Tooltip("Surfaces whose normal Y is at least this count as ground (0.7 = up to ~45 degree slopes).")]
        [Range(0f, 1f)] public float walkableFloorY = 0.7f;

        [Header("Jump")]
        [Tooltip("While a hand touches, if the averaged recent speed exceeds Velocity Limit, the body gets velocity = average x this (capped at Max Jump Speed). Genre standard: 1.1.")]
        [Min(0f)] public float jumpMultiplier = 1.1f;
        [Tooltip("Averaged speed (m/s) needed before pushes start adding momentum. Genre standard: 0.3.")]
        [Min(0f)] public float velocityLimit = 0.3f;
        [Tooltip("Speed cap (m/s) for momentum from pushes. Genre standard: 6.5.")]
        [Min(0f)] public float maxJumpSpeed = 6.5f;
        [Tooltip("Steps averaged for push velocity (10 steps at 120 Hz = about 8 frames at 90 Hz).")]
        [Range(1, 32)] public int velocityHistorySteps = 10;
    }
}
