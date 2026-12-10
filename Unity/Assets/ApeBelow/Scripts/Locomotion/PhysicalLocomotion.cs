using UnityEngine;

namespace ApeBelow
{
    /// <summary>
    /// Runs the arm-locomotion solver at a fixed rate with Unity physics queries and blends
    /// between steps so the camera is smooth at any frame rate. Driven by VRPlayer.
    /// </summary>
    public class PhysicalLocomotion : MonoBehaviour
    {
        [Tooltip("All tuning. Ape Below > Locomotion Settings.")]
        public LocomotionSettings settings;
        [Tooltip("Draw the body capsule, real-hand ghosts and velocity in the Scene view.")]
        public bool drawDebug;

        readonly LocomotionSolver solver = new LocomotionSolver();
        float accumulator;
        Vector3 prevPlayspace, renderPlayspace;
        readonly Vector3[] prevHands = new Vector3[2];
        readonly Vector3[] renderHands = new Vector3[2];

        static readonly Collider[] overlaps = new Collider[32];
        SphereCollider querySphere;
        CapsuleCollider queryCapsule;
        LocomotionSettings fallback;
        SweepFunction sweep;

        public LocomotionSettings Params => settings ? settings : (fallback ? fallback : fallback = ScriptableObject.CreateInstance<LocomotionSettings>());
        public Vector3 RenderPlayspace => renderPlayspace;
        public Vector3 HandRenderPosition(int i) => renderHands[i];
        public bool IsHandTouching(int i) => solver.hands[i].touching;
        public Vector3 Velocity => solver.velocity;
        public bool OnGround => solver.onGround;
        public LocomotionSolver Solver => solver;

        void Awake() => EnsureQueryShapes();

        void EnsureQueryShapes()
        {
            if (querySphere) return;
            // Shapes used only to measure how far the body/hands are inside a wall (never collide).
            var q = new GameObject("LocomotionQueryShapes");
            q.transform.SetParent(transform, false);
            q.layer = Layers.Player;
            querySphere = q.AddComponent<SphereCollider>();
            querySphere.isTrigger = true;
            queryCapsule = q.AddComponent<CapsuleCollider>();
            queryCapsule.isTrigger = true;
            queryCapsule.direction = 1;
            sweep = Sweep;
        }

        public void ResetTo(Vector3 playspace, in LocomotionInput input)
        {
            solver.Reset(playspace, input);
            prevPlayspace = renderPlayspace = solver.playspace;
            for (int i = 0; i < 2; i++) prevHands[i] = renderHands[i] = solver.hands[i].position;
            accumulator = 0f;
        }

        public void Simulate(float deltaTime, in LocomotionInput input, Vector3 startPlayspace)
        {
            var p = Params;
            EnsureQueryShapes();
            if (!solver.Initialized) ResetTo(startPlayspace, input);

            float stepDt = 1f / Mathf.Max(1f, p.stepRate);
            accumulator = Mathf.Min(accumulator + deltaTime, stepDt * p.maxStepsPerFrame);
            while (accumulator >= stepDt)
            {
                prevPlayspace = solver.playspace;
                prevHands[0] = solver.hands[0].position;
                prevHands[1] = solver.hands[1].position;
                solver.Step(input, p, stepDt, sweep);
                accumulator -= stepDt;
            }

            float alpha = Mathf.Clamp01(accumulator / stepDt);
            renderPlayspace = Vector3.Lerp(prevPlayspace, solver.playspace, alpha);
            for (int i = 0; i < 2; i++) renderHands[i] = Vector3.Lerp(prevHands[i], solver.hands[i].position, alpha);
        }

        bool Sweep(Vector3 start, Vector3 end, float radius, float halfHeight, out SweepHit hit)
        {
            hit = default;
            hit.normal = Vector3.up;
            int mask = Params.collisionMask;
            bool capsule = halfHeight > radius;
            Vector3 offset = capsule ? Vector3.up * (halfHeight - radius) : Vector3.zero;
            Vector3 p1 = start + offset, p2 = start - offset;

            // Starting inside something: report how to get out (deepest overlap).
            int n = capsule
                ? Physics.OverlapCapsuleNonAlloc(p1, p2, radius, overlaps, mask, QueryTriggerInteraction.Ignore)
                : Physics.OverlapSphereNonAlloc(start, radius, overlaps, mask, QueryTriggerInteraction.Ignore);
            if (n > 0)
            {
                Collider shape;
                if (capsule)
                {
                    queryCapsule.radius = radius;
                    queryCapsule.height = halfHeight * 2f;
                    queryCapsule.center = Vector3.zero;
                    shape = queryCapsule;
                }
                else
                {
                    querySphere.radius = radius;
                    querySphere.center = Vector3.zero;
                    shape = querySphere;
                }
                float best = 0f;
                Vector3 bestDir = Vector3.up;
                for (int i = 0; i < n; i++)
                {
                    var other = overlaps[i];
                    if (Physics.ComputePenetration(shape, start, Quaternion.identity, other, other.transform.position, other.transform.rotation, out Vector3 dir, out float dist) && dist > best)
                    {
                        best = dist;
                        bestDir = dir;
                    }
                }
                if (best > 1e-5f)
                {
                    hit.hit = true;
                    hit.startPenetrating = true;
                    hit.location = start;
                    hit.normal = bestDir;
                    hit.penetrationDepth = best;
                    return true;
                }
            }

            Vector3 delta = end - start;
            float distance = delta.magnitude;
            if (distance < 1e-6f) return false;
            Vector3 direction = delta / distance;
            bool got = capsule
                ? Physics.CapsuleCast(p1, p2, radius, direction, out RaycastHit rh, distance, mask, QueryTriggerInteraction.Ignore)
                : Physics.SphereCast(start, radius, direction, out rh, distance, mask, QueryTriggerInteraction.Ignore);
            if (!got) return false;
            hit.hit = true;
            hit.location = start + direction * rh.distance;
            hit.normal = rh.normal.sqrMagnitude > 0.5f ? rh.normal : -direction;
            return true;
        }

        void OnDrawGizmos()
        {
            if (!drawDebug || !solver.Initialized) return;
            var p = Params;
            for (int i = 0; i < 2; i++)
            {
                Gizmos.color = Color.gray;
                Gizmos.DrawWireSphere(solver.hands[i].target, p.handRadius);
                if (solver.hands[i].touching)
                {
                    Gizmos.color = Color.red;
                    Gizmos.DrawLine(solver.hands[i].position, solver.hands[i].target);
                }
            }
            Gizmos.color = solver.touching ? Color.green : Color.blue;
            Gizmos.DrawWireSphere(solver.bodyCenter, p.bodyRadius);
            Gizmos.DrawWireSphere(solver.bodyCenter - Vector3.up * p.bodyHeight, p.bodyRadius);
            Gizmos.color = Color.yellow;
            Gizmos.DrawLine(solver.bodyCenter, solver.bodyCenter + solver.velocity * 0.1f);
        }
    }
}
