using System.Collections.Generic;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.XR;
using InputDevice = UnityEngine.XR.InputDevice;
using XRCommonUsages = UnityEngine.XR.CommonUsages;

namespace ApeBelow
{
    /// <summary>Head and hands in tracking space (metres, relative to the floor under the player's room).</summary>
    public interface ITrackingSource
    {
        string Name { get; }
        void Tick(float deltaTime);
        Pose Head { get; }
        Pose Hand(int index); // 0 = left, 1 = right
        bool HandTracked(int index);
        float Grip(int index);
        float Trigger(int index);
    }

    /// <summary>OpenXR headset and controllers (Quest, Quest Link, SteamVR...).</summary>
    public class XRTrackingSource : ITrackingSource
    {
        InputDevice head, left, right;
        Pose headPose = new Pose(new Vector3(0f, 1.6f, 0f), Quaternion.identity);
        readonly Pose[] handPose = { Pose.identity, Pose.identity };
        readonly bool[] tracked = new bool[2];
        readonly float[] grip = new float[2], trigger = new float[2];
        bool originSet;

        public string Name => "OpenXR";

        public static bool HeadsetActive => XRSettings.isDeviceActive;

        public void Tick(float dt)
        {
            if (!head.isValid) head = InputDevices.GetDeviceAtXRNode(XRNode.Head);
            if (!left.isValid) left = InputDevices.GetDeviceAtXRNode(XRNode.LeftHand);
            if (!right.isValid) right = InputDevices.GetDeviceAtXRNode(XRNode.RightHand);
            if (!originSet) originSet = SetFloorOrigin();

            if (head.isValid)
            {
                if (!head.TryGetFeatureValue(XRCommonUsages.centerEyePosition, out Vector3 p)) head.TryGetFeatureValue(XRCommonUsages.devicePosition, out p);
                if (!head.TryGetFeatureValue(XRCommonUsages.centerEyeRotation, out Quaternion r)) head.TryGetFeatureValue(XRCommonUsages.deviceRotation, out r);
                headPose = new Pose(p, r);
            }
            ReadHand(0, left);
            ReadHand(1, right);
        }

        void ReadHand(int i, InputDevice d)
        {
            tracked[i] = false;
            if (!d.isValid) return;
            d.TryGetFeatureValue(XRCommonUsages.isTracked, out tracked[i]);
            if (d.TryGetFeatureValue(XRCommonUsages.devicePosition, out Vector3 p) && d.TryGetFeatureValue(XRCommonUsages.deviceRotation, out Quaternion r))
                handPose[i] = new Pose(p, r);
            d.TryGetFeatureValue(XRCommonUsages.grip, out grip[i]);
            d.TryGetFeatureValue(XRCommonUsages.trigger, out trigger[i]);
        }

        static readonly List<XRInputSubsystem> subsystems = new List<XRInputSubsystem>();

        static bool SetFloorOrigin()
        {
            SubsystemManager.GetSubsystems(subsystems);
            bool ok = false;
            foreach (var s in subsystems)
                if (s.running) ok |= s.TrySetTrackingOriginMode(TrackingOriginModeFlags.Floor);
            return ok;
        }

        public Pose Head => headPose;
        public Pose Hand(int i) => handPose[i];
        public bool HandTracked(int i) => tracked[i];
        public float Grip(int i) => grip[i];
        public float Trigger(int i) => trigger[i];
    }

    /// <summary>
    /// Mouse-and-keyboard stand-in for a headset, for testing in the editor.
    /// Move the mouse to look. Hold left / right mouse button and move the mouse to move that hand;
    /// W/S push the held hand forward/back. R puts the hands back. Click the Game view to capture the mouse, Esc to release.
    /// </summary>
    [System.Serializable]
    public class SimulatedTrackingSource : ITrackingSource
    {
        [Tooltip("Standing eye height above the floor (m).")] public float headHeight = 1.6f;
        [Tooltip("Left hand rest position relative to the head, in the head's yaw frame (m).")] public Vector3 leftHandRest = new Vector3(-0.25f, -0.45f, 0.35f);
        public Vector3 rightHandRest = new Vector3(0.25f, -0.45f, 0.35f);
        [Tooltip("Metres moved per pixel of mouse movement.")] public float handMouseSpeed = 0.002f;
        [Tooltip("Metres per second for W/S.")] public float handDepthSpeed = 1f;
        [Tooltip("Degrees per pixel of mouse movement.")] public float lookSpeed = 0.15f;
        [Tooltip("Hands can't go farther than this from the head (m).")] public float maxReach = 0.9f;

        float yaw, pitch;
        Vector3 leftLocal, rightLocal;
        bool started;

        public string Name => "Simulated (mouse + keyboard)";

        public void ResetHands()
        {
            leftLocal = leftHandRest;
            rightLocal = rightHandRest;
        }

        public void Tick(float dt)
        {
            if (!started) { ResetHands(); started = true; }
            var mouse = Mouse.current;
            var kb = Keyboard.current;
            if (mouse == null) return;

            if (mouse.leftButton.wasPressedThisFrame || mouse.rightButton.wasPressedThisFrame) Cursor.lockState = CursorLockMode.Locked;
            if (kb != null && kb.escapeKey.wasPressedThisFrame) Cursor.lockState = CursorLockMode.None;
            if (kb != null && kb.rKey.wasPressedThisFrame) ResetHands();

            Vector2 d = mouse.delta.ReadValue();
            bool l = mouse.leftButton.isPressed, r = mouse.rightButton.isPressed;
            if (!l && !r)
            {
                yaw += d.x * lookSpeed;
                pitch = Mathf.Clamp(pitch - d.y * lookSpeed, -80f, 80f);
            }
            float depth = 0f;
            if (kb != null && kb.wKey.isPressed) depth += 1f;
            if (kb != null && kb.sKey.isPressed) depth -= 1f;
            Vector3 delta = new Vector3(d.x * handMouseSpeed, d.y * handMouseSpeed, depth * handDepthSpeed * dt);
            if (l) leftLocal = Vector3.ClampMagnitude(leftLocal + delta, maxReach);
            if (r) rightLocal = Vector3.ClampMagnitude(rightLocal + delta, maxReach);
        }

        Quaternion YawOnly => Quaternion.Euler(0f, yaw, 0f);
        Vector3 HeadPos => new Vector3(0f, headHeight, 0f);

        public Pose Head => new Pose(HeadPos, Quaternion.Euler(pitch, yaw, 0f));
        public Pose Hand(int i) => new Pose(HeadPos + YawOnly * (i == 0 ? leftLocal : rightLocal), YawOnly);
        public bool HandTracked(int i) => true;
        public float Grip(int i) => 0f;
        public float Trigger(int i) => 0f;
    }
}
