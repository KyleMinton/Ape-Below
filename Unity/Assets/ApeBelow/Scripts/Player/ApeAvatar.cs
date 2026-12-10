using UnityEngine;

namespace ApeBelow
{
    /// <summary>
    /// Draws the player's ape body from head and hand positions, without a skeleton:
    /// head follows the headset, torso hangs under it facing the body's yaw, hands follow the
    /// (surface-stopped) hand positions, and a stretchy arm joins shoulder to wrist.
    ///
    /// HOW TO SWAP THE MODEL (Ape Below > Player Prefab):
    /// Each body part is a slot object (Torso, Head, HandL, HandR, ArmL, ArmR). The model you see is
    /// a child of the slot. Delete that child and drag your own model onto the slot. Move, rotate or
    /// scale the model inside its slot right in the Scene view; it keeps that placement in game.
    /// Slot pivots: torso at the neck, head at its centre, hands at the palm with fingers along +Z,
    /// arm 1 m long along +Z (it's stretched from shoulder to wrist).
    /// </summary>
    [ExecuteAlways]
    public class ApeAvatar : MonoBehaviour
    {
        [Header("Part slots (put models inside these)")]
        public Transform torso;
        public Transform head;
        public Transform handL;
        public Transform handR;
        public Transform armL;
        public Transform armR;

        [Header("Body shape")]
        [Tooltip("Scale of the whole avatar. 1 = the 1.8 m arm-span placeholder model.")]
        public float avatarScale = 1f;
        [Tooltip("How far the neck sits below the eyes (m).")] public float neckDrop = 0.2f;
        [Tooltip("How far the head centre sits behind the eyes (m).")] public float headBack = 0.07f;
        [Tooltip("Shoulder position relative to the neck (X is half the shoulder width), metres.")]
        public Vector3 shoulderOffset = new Vector3(0.19f, -0.10f, -0.02f);
        [Tooltip("Wrist position behind the palm along the hand's forward axis (m).")] public float wristBack = 0.10f;
        [Tooltip("Extra rotation on the hands on top of the controller rotation.")]
        public Vector3 leftHandRotationOffset, rightHandRotationOffset;
        [Tooltip("Eye height of the standing pose shown in the editor (m above the floor).")]
        public float restEyeHeight = 1.5f;
        [Tooltip("The local player doesn't see their own head (it would fill the view).")]
        public bool hideHeadForOwner = true;

        float bodyYaw;
        bool yawInitialised;
        bool tracking;

        public bool HasHands => handL && handR && handL.GetComponentInChildren<Renderer>() && handR.GetComponentInChildren<Renderer>();

        void OnEnable()
        {
            if (!Application.isPlaying) ApplyRestPose();
        }

        void Update()
        {
            // In the editor the slots stand in a rest pose on this object's origin (the floor).
            if (!Application.isPlaying && transform.hasChanged)
            {
                ApplyRestPose();
                transform.hasChanged = false;
            }
        }

        void OnValidate()
        {
            if (!Application.isPlaying) ApplyRestPose();
        }

        public void ApplyRestPose()
        {
            float s = avatarScale;
            var headPose = new Pose(transform.TransformPoint(new Vector3(0f, restEyeHeight * s, 0f)), transform.rotation);
            float handY = (restEyeHeight - 0.45f) * s;
            var lp = transform.TransformPoint(new Vector3(-0.26f * s, handY, 0.38f * s));
            var rp = transform.TransformPoint(new Vector3(0.26f * s, handY, 0.38f * s));
            Place(headPose, lp, transform.rotation, rp, transform.rotation, transform.rotation);
        }

        /// <summary>Switch to tracked play. Hides the head from the local camera if asked.</summary>
        public void StartTracking(bool isLocalPlayer)
        {
            tracking = true;
            yawInitialised = false;
            if (head && hideHeadForOwner && isLocalPlayer) Sfx.SetLayerRecursively(head.gameObject, Layers.LocalHead);
        }

        /// <summary>Place the body for this frame. All inputs in world space.</summary>
        public void UpdateAvatar(Pose headPose, Vector3 leftPos, Quaternion leftRot, Vector3 rightPos, Quaternion rightRot, float dt)
        {
            if (!tracking) return;
            float headYaw = headPose.rotation.eulerAngles.y;
            if (!yawInitialised) { bodyYaw = headYaw; yawInitialised = true; }
            // Body yaw lags the head, and catches up quickly when the head turns far.
            float delta = Mathf.DeltaAngle(bodyYaw, headYaw);
            float rate = Mathf.Abs(delta) > 50f ? 8f : 2.5f;
            bodyYaw += delta * Mathf.Clamp01(rate * dt);
            Place(headPose, leftPos, leftRot, rightPos, rightRot, Quaternion.Euler(0f, bodyYaw, 0f));
        }

        void Place(Pose headPose, Vector3 leftPos, Quaternion leftRot, Vector3 rightPos, Quaternion rightRot, Quaternion bodyRot)
        {
            float s = avatarScale;
            Vector3 up = bodyRot * Vector3.up;
            Vector3 neck = headPose.position - up * neckDrop * s - bodyRot * Vector3.forward * 0.04f * s;

            Set(torso, neck, bodyRot, Vector3.one * s);
            Set(head, headPose.position - headPose.rotation * Vector3.forward * headBack * s, headPose.rotation, Vector3.one * s);

            void PlaceHand(Transform hand, Transform arm, Vector3 pos, Quaternion rot, Vector3 offsetEuler, float side)
            {
                Set(hand, pos, rot * Quaternion.Euler(offsetEuler), Vector3.one * s);
                Vector3 shoulder = neck + bodyRot * new Vector3(shoulderOffset.x * side, shoulderOffset.y, shoulderOffset.z) * s;
                Vector3 wrist = pos - rot * Vector3.forward * wristBack * s;
                Vector3 span = wrist - shoulder;
                float length = Mathf.Max(span.magnitude, 0.01f);
                Quaternion armRot = span.sqrMagnitude > 1e-8f ? Quaternion.LookRotation(span, up) : bodyRot;
                Set(arm, shoulder, armRot, new Vector3(s, s, length));
            }
            PlaceHand(handL, armL, leftPos, leftRot, leftHandRotationOffset, -1f);
            PlaceHand(handR, armR, rightPos, rightRot, rightHandRotationOffset, 1f);
        }

        void Set(Transform t, Vector3 pos, Quaternion rot, Vector3 worldScale)
        {
            if (!t) return;
            t.SetPositionAndRotation(pos, rot);
            // Slots sit under this object; keep their world scale independent of the parents' scale.
            Vector3 parentScale = t.parent ? t.parent.lossyScale : Vector3.one;
            t.localScale = new Vector3(worldScale.x / Mathf.Max(parentScale.x, 1e-4f), worldScale.y / Mathf.Max(parentScale.y, 1e-4f), worldScale.z / Mathf.Max(parentScale.z, 1e-4f));
        }
    }
}
