using UnityEngine;

namespace ApeBelow
{
    /// <summary>Small helpers for one-shot sounds and tinting our placeholder materials.</summary>
    public static class Sfx
    {
        /// <summary>Plays a 3D one-shot at a point. Volume fades between minDistance and maxDistance (metres).</summary>
        public static AudioSource PlayAt(AudioClip clip, Vector3 position, float volume = 1f, float pitch = 1f, float minDistance = 1.5f, float maxDistance = 25f)
        {
            if (!clip) return null;
            var go = new GameObject("Sfx_" + clip.name);
            go.transform.position = position;
            var src = go.AddComponent<AudioSource>();
            Configure3D(src, minDistance, maxDistance);
            src.clip = clip;
            src.volume = volume;
            src.pitch = pitch;
            src.Play();
            Object.Destroy(go, clip.length / Mathf.Max(0.05f, Mathf.Abs(pitch)) + 0.1f);
            return src;
        }

        public static AudioSource Play2D(AudioClip clip, float volume = 1f, bool loop = false)
        {
            if (!clip) return null;
            var go = new GameObject("Sfx2D_" + clip.name);
            var src = go.AddComponent<AudioSource>();
            src.spatialBlend = 0f;
            src.clip = clip;
            src.volume = volume;
            src.loop = loop;
            src.Play();
            if (!loop) Object.Destroy(go, clip.length + 0.1f);
            return src;
        }

        public static void Configure3D(AudioSource src, float minDistance, float maxDistance)
        {
            src.spatialBlend = 1f;
            src.rolloffMode = AudioRolloffMode.Logarithmic;
            src.minDistance = minDistance;
            src.maxDistance = maxDistance;
            src.dopplerLevel = 0f;
            src.playOnAwake = false;
        }

        static Shader ourShader;

        /// <summary>True when the material uses our ApeBelow/Lit shader (placeholder art); imported models keep their own look.</summary>
        public static bool IsOurs(Material m)
        {
            if (!ourShader) ourShader = Shader.Find("ApeBelow/Lit");
            return m && m.shader == ourShader;
        }

        /// <summary>
        /// Tints every renderer under root: an override material wins; otherwise only our own placeholder
        /// materials are tinted (instanced), so models that came with textures keep them.
        /// </summary>
        public static void ApplyMaterials(GameObject root, Material overrideMaterial, Color color, Color emission)
        {
            if (!root) return;
            foreach (var r in root.GetComponentsInChildren<Renderer>(true))
            {
                if (r is ParticleSystemRenderer) continue;
                var mats = r.sharedMaterials;
                for (int i = 0; i < mats.Length; i++)
                {
                    if (overrideMaterial) { mats[i] = overrideMaterial; continue; }
                    if (!IsOurs(mats[i])) continue;
                    var inst = new Material(mats[i]);
                    inst.SetColor("_BaseColor", color);
                    inst.SetColor("_EmissionColor", emission);
                    mats[i] = inst;
                }
                r.sharedMaterials = mats;
            }
        }

        public static void SetLayerRecursively(GameObject go, int layer)
        {
            foreach (var t in go.GetComponentsInChildren<Transform>(true)) t.gameObject.layer = layer;
        }
    }
}
