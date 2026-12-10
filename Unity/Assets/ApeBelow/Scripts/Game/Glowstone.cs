using System.Collections.Generic;
using UnityEngine;

namespace ApeBelow
{
    /// <summary>
    /// A glowing crystal the player takes by touching it (hand or head). Taking one makes noise.
    /// The model is the child of "Crystal"; Game Content's Glowstone Model replaces it for every stone.
    /// </summary>
    public class Glowstone : MonoBehaviour
    {
        public static readonly List<Glowstone> All = new List<Glowstone>();

        public Transform crystal;
        public Light glow;
        public Color glowColor = new Color(0.2f, 0.85f, 1f);
        [Tooltip("Extra reach around the crystal that counts as touching (m).")] public float pickupRadius = 0.45f;
        [Tooltip("How far the Hollow hears a stone being taken (m).")] public float noiseRadius = 18f;

        bool collected;
        float phase;
        Vector3 centre;
        float reach;

        public bool Collected => collected;

        void OnEnable() => All.Add(this);
        void OnDisable() => All.Remove(this);

        void Start()
        {
            var content = GameContent.Get();
            if (content.glowstoneModel && crystal)
            {
                for (int i = crystal.childCount - 1; i >= 0; i--) Destroy(crystal.GetChild(i).gameObject);
                var model = Instantiate(content.glowstoneModel, crystal);
                model.transform.localPosition = Vector3.zero;
                model.transform.localRotation = Quaternion.identity;
                foreach (var c in model.GetComponentsInChildren<Collider>()) c.enabled = false;
            }
            Sfx.ApplyMaterials(crystal ? crystal.gameObject : gameObject, content.glowstoneMaterial, glowColor * 0.3f, glowColor * 4f);
            if (glow) glow.color = glowColor;
            phase = Random.value * 10f;

            // Where the crystal is and how big, for touch checks.
            var bounds = new Bounds(transform.position + Vector3.up * 0.3f, Vector3.one * 0.3f);
            bool first = true;
            foreach (var r in GetComponentsInChildren<Renderer>())
            {
                if (first) { bounds = r.bounds; first = false; } else bounds.Encapsulate(r.bounds);
            }
            centre = bounds.center;
            reach = pickupRadius + bounds.extents.magnitude * 0.6f;
        }

        void Update()
        {
            if (collected) return;
            // Slow pulse so it reads as alive in the dark.
            phase += Time.deltaTime;
            if (glow) glow.intensity = 1.5f + 0.7f * Mathf.Sin(phase * 2.2f);

            foreach (var p in VRPlayer.All)
            {
                if (Vector3.Distance(p.HandPosition(0), centre) < reach || Vector3.Distance(p.HandPosition(1), centre) < reach || Vector3.Distance(p.Eye.position, centre) < reach)
                {
                    Collect(p);
                    return;
                }
            }
        }

        public void Collect(VRPlayer by)
        {
            if (collected) return;
            collected = true;
            if (crystal) crystal.gameObject.SetActive(false);
            if (glow) glow.enabled = false;
            Sfx.PlayAt(GameContent.Get().glowstonePickup, centre, 1f, 1f, 2f, 30f);
            HollowApe.ReportNoise(transform.position, noiseRadius);
            if (HuntGame.Instance) HuntGame.Instance.OnGlowstoneCollected(by);
        }
    }
}
