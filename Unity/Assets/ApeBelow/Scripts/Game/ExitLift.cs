using UnityEngine;

namespace ApeBelow
{
    /// <summary>The way out: stand on it with every glowstone to escape.</summary>
    public class ExitLift : MonoBehaviour
    {
        [Tooltip("Radius of the area that counts as being on the lift (m).")] public float radius = 1.7f;
        [Tooltip("Height of that area above the platform (m).")] public float height = 3.5f;
        public Light lanternLight;
        public Transform sign;

        float phase;

        void Update()
        {
            phase += Time.deltaTime;
            if (lanternLight) lanternLight.intensity = 3f + 0.4f * Mathf.Sin(phase * 7f) * Mathf.Sin(phase * 2.3f); // lantern flicker

            if (VRPlayer.All.Count > 0 && sign)
            {
                // The sign turns to face the player.
                Vector3 to = VRPlayer.All[0].Eye.position - sign.position;
                to.y = 0f;
                if (to.sqrMagnitude > 1e-4f) sign.rotation = Quaternion.LookRotation(-to);
            }

            if (!HuntGame.Instance) return;
            Vector3 b = transform.position;
            foreach (var p in VRPlayer.All)
            {
                Vector3 head = p.Eye.position;
                Vector2 flat = new Vector2(head.x - b.x, head.z - b.z);
                if (flat.magnitude < radius && head.y > b.y - 0.2f && head.y < b.y + height) HuntGame.Instance.OnPlayerAtExit(p);
            }
        }

        void OnDrawGizmosSelected()
        {
            Gizmos.color = new Color(1f, 0.7f, 0.3f, 0.6f);
            Gizmos.DrawWireSphere(transform.position + Vector3.up * height * 0.5f, radius);
        }
    }
}
