using System.Collections.Generic;
using TMPro;
using UnityEngine;

namespace ApeBelow
{
    /// <summary>
    /// The player: head camera, two hands, arm locomotion, the ape body, slaps (noise), head lamp and
    /// in-view messages. Reads head/hands through OpenXR when a headset is active, otherwise through a
    /// mouse-and-keyboard simulator.
    ///
    /// Hierarchy (built by Ape Below > Setup): Player (this) > Playspace (floor of the real room) >
    /// HeadCamera, Avatar (body part slots), WristText, debug hand spheres.
    /// </summary>
    [RequireComponent(typeof(PhysicalLocomotion))]
    public class VRPlayer : MonoBehaviour
    {
        public static readonly List<VRPlayer> All = new List<VRPlayer>();

        [Header("Parts")]
        public Transform playspace;
        public Camera headCamera;
        public ApeAvatar avatar;
        [Tooltip("Plain spheres shown as hands when the avatar has no hand models.")]
        public Transform leftHandSphere, rightHandSphere;
        public Light headLamp;
        public TMP_Text messageText;
        public TMP_Text wristText;
        [Tooltip("Full-view quad used for fades.")]
        public Renderer fadeOverlay;

        [Header("Noise (slapping surfaces)")]
        [Tooltip("Hand speed (m/s) at contact below which a touch is silent.")] public float quietSlapSpeed = 1.5f;
        [Tooltip("Hand speed (m/s) at contact that makes the loudest slap.")] public float loudSlapSpeed = 9f;
        [Tooltip("How far the Hollow hears a quiet / loud slap (m).")] public Vector2 slapHearingRange = new Vector2(3.5f, 24f);

        [Header("Testing without a headset")]
        [Tooltip("Use the mouse-and-keyboard simulator even if a headset is connected.")]
        public bool forceSimulatedTracking;
        public SimulatedTrackingSource simulator = new SimulatedTrackingSource();
        [Tooltip("Show tracking numbers in the corner of the Game view.")]
        public bool showTrackingDebug = true;

        PhysicalLocomotion locomotion;
        ITrackingSource source;
        readonly XRTrackingSource xr = new XRTrackingSource();
        bool usingXR;
        AudioClip slapSound;
        readonly Vector3[] prevHand = new Vector3[2];
        readonly bool[] prevTouching = new bool[2];
        readonly float[] slapCooldown = { 0.5f, 0.5f };
        float messageTimeLeft;
        Material fadeMaterial;
        Color fadeFrom, fadeTo;
        float fadeTime, fadeDuration;

        public ITrackingSource Source => source;
        public PhysicalLocomotion Locomotion => locomotion;
        /// <summary>The rendered eye position and view direction.</summary>
        public Transform Eye => headCamera ? headCamera.transform : transform;
        public Vector3 HandPosition(int i) => locomotion ? locomotion.HandRenderPosition(i) : transform.position;

        void Awake()
        {
            locomotion = GetComponent<PhysicalLocomotion>();
            if (fadeOverlay)
            {
                fadeMaterial = fadeOverlay.material;
                SetFadeColor(Color.clear);
            }
        }

        void OnEnable() => All.Add(this);
        void OnDisable() => All.Remove(this);

        void Start()
        {
            usingXR = !forceSimulatedTracking && XRTrackingSource.HeadsetActive;
            source = usingXR ? xr : simulator;
            Debug.Log($"[ApeBelow] {name} tracking source: {source.Name}");
            slapSound = GameContent.Get().handSlap;

            if (headCamera)
            {
                headCamera.cullingMask &= ~(1 << Layers.LocalHead);
                if (usingXR) Application.onBeforeRender += OnBeforeRender;
            }
            if (avatar)
            {
                avatar.StartTracking(true);
                bool hands = avatar.HasHands;
                if (leftHandSphere) leftHandSphere.gameObject.SetActive(!hands);
                if (rightHandSphere) rightHandSphere.gameObject.SetActive(!hands);
            }
            if (messageText) messageText.text = "";
            if (wristText) wristText.text = "";
        }

        void OnDestroy()
        {
            Application.onBeforeRender -= OnBeforeRender;
        }

        void OnBeforeRender()
        {
            // Latest head pose just before rendering, for the lowest latency.
            if (!usingXR || !headCamera) return;
            xr.Tick(0f);
            headCamera.transform.localPosition = xr.Head.position;
            headCamera.transform.localRotation = xr.Head.rotation;
        }

        void Update()
        {
            float dt = Time.deltaTime;
            if (source == null || dt <= 0f) return;

            // A headset can connect after start (Quest Link).
            if (!usingXR && !forceSimulatedTracking && XRTrackingSource.HeadsetActive)
            {
                usingXR = true;
                source = xr;
                Application.onBeforeRender += OnBeforeRender;
            }

            source.Tick(dt);
            Pose headLocal = source.Head;
            if (headCamera)
            {
                headCamera.transform.localPosition = headLocal.position;
                headCamera.transform.localRotation = headLocal.rotation;
            }

            var input = new LocomotionInput
            {
                playspaceRotation = playspace.rotation,
                headLocal = headLocal.position,
                leftHandLocal = source.Hand(0).position,
                rightHandLocal = source.Hand(1).position,
            };
            locomotion.Simulate(dt, input, playspace.position);
            ApplyLocomotion();
            UpdateSlaps(dt);
            UpdateUI(dt);
        }

        void ApplyLocomotion()
        {
            playspace.position = locomotion.RenderPlayspace;
            Quaternion origin = playspace.rotation;
            Quaternion lr = origin * source.Hand(0).rotation;
            Quaternion rr = origin * source.Hand(1).rotation;
            Vector3 lp = locomotion.HandRenderPosition(0), rp = locomotion.HandRenderPosition(1);
            if (leftHandSphere) leftHandSphere.SetPositionAndRotation(lp, lr);
            if (rightHandSphere) rightHandSphere.SetPositionAndRotation(rp, rr);
            if (avatar)
            {
                // The camera is the head, so body and view never disagree.
                var eye = Eye;
                avatar.UpdateAvatar(new Pose(eye.position, eye.rotation), lp, lr, rp, rr, Time.deltaTime);
            }
        }

        void UpdateSlaps(float dt)
        {
            for (int i = 0; i < 2; i++)
            {
                Vector3 pos = HandPosition(i);
                bool touching = locomotion.IsHandTouching(i);
                slapCooldown[i] -= dt;
                if (touching && !prevTouching[i] && slapCooldown[i] <= 0f)
                {
                    // Speed of the hand coming in (relative to the world, so running into a wall counts).
                    float speed = Vector3.Distance(pos, prevHand[i]) / dt;
                    if (speed > quietSlapSpeed)
                    {
                        float loud = Mathf.Clamp01((speed - quietSlapSpeed) / Mathf.Max(loudSlapSpeed - quietSlapSpeed, 0.01f));
                        Sfx.PlayAt(slapSound, pos, Mathf.Lerp(0.25f, 1f, loud), Random.Range(0.9f, 1.15f), 1f, 20f);
                        HollowApe.ReportNoise(pos, Mathf.Lerp(slapHearingRange.x, slapHearingRange.y, loud));
                        slapCooldown[i] = 0.12f;
                    }
                }
                prevTouching[i] = touching;
                prevHand[i] = pos;
            }
        }

        /// <summary>Floating text in front of the eyes, e.g. round start / caught / escaped.</summary>
        public void ShowMessage(string message, float duration, Color color)
        {
            if (!messageText) return;
            messageText.text = message;
            messageText.color = color;
            messageTimeLeft = duration;
        }

        /// <summary>The head lamp stutters and nearly dies (the jumpscare).</summary>
        public void LampFailing() { if (headLamp) StartCoroutine(LampFlicker()); }

        System.Collections.IEnumerator LampFlicker()
        {
            float baseIntensity = headLamp.intensity;
            for (float t = 0f; t < 1.2f; t += 0.06f)
            {
                headLamp.intensity = baseIntensity * (Random.value < 0.5f ? 0.01f : 0.06f);
                yield return new WaitForSeconds(0.06f);
            }
            headLamp.intensity = baseIntensity * 0.03f;
        }

        /// <summary>Glowstone counter shown above the left wrist.</summary>
        public void SetObjective(int collected, int required)
        {
            if (wristText) wristText.text = $"GLOWSTONES {collected}/{required}";
        }

        /// <summary>Fade the view to a colour (alpha = how much) over time seconds.</summary>
        public void Fade(Color from, Color to, float time)
        {
            fadeFrom = from;
            fadeTo = to;
            fadeDuration = Mathf.Max(0.01f, time);
            fadeTime = 0f;
            SetFadeColor(from);
        }

        void SetFadeColor(Color c)
        {
            if (!fadeMaterial) return;
            fadeMaterial.SetColor("_Color", c);
            fadeOverlay.enabled = c.a > 0.001f;
        }

        void UpdateUI(float dt)
        {
            if (messageTimeLeft > 0f)
            {
                messageTimeLeft -= dt;
                if (messageTimeLeft <= 0f && messageText) messageText.text = "";
            }
            if (fadeTime < fadeDuration)
            {
                fadeTime += dt;
                SetFadeColor(Color.Lerp(fadeFrom, fadeTo, Mathf.Clamp01(fadeTime / fadeDuration)));
            }
            if (wristText)
            {
                // Counter floats just above the left wrist, turned toward the eyes.
                Vector3 pos = HandPosition(0) + Vector3.up * 0.12f;
                Vector3 toEye = Eye.position - pos;
                toEye.y = 0f;
                wristText.transform.SetPositionAndRotation(pos, toEye.sqrMagnitude > 1e-6f ? Quaternion.LookRotation(-toEye) : Quaternion.identity);
            }
        }

        void OnGUI()
        {
            if (!showTrackingDebug || source == null || usingXR) return;
            GUI.color = Color.cyan;
            GUI.Label(new Rect(10, 10, 900, 22), $"Source: {source.Name} | Speed {locomotion.Velocity.magnitude:F1} m/s | Touch L{(locomotion.IsHandTouching(0) ? 1 : 0)} R{(locomotion.IsHandTouching(1) ? 1 : 0)} | Ground {(locomotion.OnGround ? 1 : 0)}");
            GUI.color = Color.white;
            GUI.Label(new Rect(10, 30, 900, 22), "Mouse: look | hold Left/Right mouse + move: move that hand (push off walls/floor) | W/S: hand forward/back | R: reset hands | Esc: free mouse");
        }
    }
}
