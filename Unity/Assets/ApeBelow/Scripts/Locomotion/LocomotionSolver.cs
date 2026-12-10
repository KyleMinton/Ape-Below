using System.Collections.Generic;
using UnityEngine;

namespace ApeBelow
{
    /// <summary>Result of one shape sweep, independent of Unity's RaycastHit so the solver can be tested.</summary>
    public struct SweepHit
    {
        public bool hit;
        public bool startPenetrating;
        public Vector3 location;   // shape centre at impact
        public Vector3 normal;
        public float penetrationDepth;
    }

    /// <summary>
    /// Sweep a vertical capsule (halfHeight > radius) or a sphere (halfHeight &lt;= radius) from start to end.
    /// start/end/hit.location are the shape's centre. Returns true and fills hit on a blocking hit.
    /// </summary>
    public delegate bool SweepFunction(Vector3 start, Vector3 end, float radius, float halfHeight, out SweepHit hit);

    /// <summary>Per-frame input to the solver.</summary>
    public struct LocomotionInput
    {
        /// <summary>Rotation of tracking space in the world.</summary>
        public Quaternion playspaceRotation;
        /// <summary>Head and hand positions in tracking space (relative to the floor origin).</summary>
        public Vector3 headLocal;
        public Vector3 leftHandLocal;
        public Vector3 rightHandLocal;

        public Vector3 HandLocal(int i) => i == 0 ? leftHandLocal : rightHandLocal;
    }

    public struct SolverHand
    {
        public Vector3 position;   // world, where the hand is drawn
        public Vector3 target;     // world, where the real hand is
        public bool touching;
    }

    /// <summary>
    /// Arm locomotion solver. Plain C# (no MonoBehaviour, no headset), so it can be unit-tested.
    /// Port of the Unreal FABLocomotionSolver.
    ///
    /// Each fixed step:
    ///  1. Room-scale: the body follows the real head; if the head walks into a wall, the playspace is pushed back instead.
    ///  2. Velocity + gravity move the body (sweep and slide).
    ///  3. Each hand sweeps toward its real position. A hand that hits a surface stays there;
    ///     the difference to the real hand is how far the player pushed.
    ///  4. The body moves by the opposite of that push (average of touching hands).
    ///  5. While touching, fast pushes set the body's velocity (averaged push x multiplier), so momentum
    ///     carries through runs and jumps.
    ///
    /// There is no grabbing: walls and ledges are climbed only by pushing off them.
    /// </summary>
    public class LocomotionSolver
    {
        const float Skin = 0.001f; // metres kept between shapes and surfaces

        public Vector3 playspace;
        public Vector3 velocity;
        public Vector3 bodyCenter;
        public readonly SolverHand[] hands = new SolverHand[2];
        public bool touching;
        public bool onGround;
        public bool Initialized { get; private set; }

        readonly List<Vector3> history = new List<Vector3>();
        int historyNext;

        Vector3 ToWorld(in LocomotionInput input, Vector3 local) => playspace + input.playspaceRotation * local;

        Vector3 HandTarget(int i, in LocomotionInput input, LocomotionSettings p)
        {
            Vector3 target = ToWorld(input, input.HandLocal(i));
            Vector3 fromHead = target - bodyCenter;
            if (fromHead.sqrMagnitude > p.maxArmLength * p.maxArmLength)
                return bodyCenter + fromHead.normalized * p.maxArmLength;
            return target;
        }

        public void Reset(Vector3 playspaceOrigin, in LocomotionInput input)
        {
            playspace = playspaceOrigin;
            velocity = Vector3.zero;
            bodyCenter = ToWorld(input, input.headLocal);
            for (int i = 0; i < 2; i++)
            {
                hands[i] = default;
                hands[i].target = hands[i].position = ToWorld(input, input.HandLocal(i));
            }
            history.Clear();
            historyNext = 0;
            touching = false;
            Initialized = true;
        }

        /// <summary>Moves the body capsule by delta with sliding; returns the movement actually made.</summary>
        Vector3 MoveBody(Vector3 delta, LocomotionSettings p, SweepFunction sweep, ref Vector3 lastNormal)
        {
            // The body is a vertical capsule hanging from the head: sweep its centre, track the head.
            float length = Mathf.Max(0f, p.bodyHeight);
            Vector3 toCentre = new Vector3(0f, -length * 0.5f, 0f);
            float halfHeight = length * 0.5f + p.bodyRadius;

            Vector3 start = bodyCenter;
            Vector3 remaining = delta;

            for (int iter = 0; iter < p.maxSlideIterations && remaining.sqrMagnitude > 1e-10f; iter++)
            {
                if (!sweep(start + toCentre, start + remaining + toCentre, p.bodyRadius, halfHeight, out SweepHit hit))
                {
                    start += remaining;
                    remaining = Vector3.zero;
                    break;
                }

                lastNormal = hit.normal;

                if (hit.startPenetrating)
                {
                    // Already inside something: push out along the normal, then keep sliding.
                    start += hit.normal * (hit.penetrationDepth + Skin);
                    remaining = Vector3.ProjectOnPlane(remaining, hit.normal);
                    continue;
                }

                Vector3 reached = hit.location - toCentre + hit.normal * Skin;
                Vector3 leftover = (start + remaining) - reached;
                start = reached;
                remaining = Vector3.ProjectOnPlane(leftover, hit.normal);
            }

            Vector3 moved = start - bodyCenter;
            bodyCenter = start;
            return moved;
        }

        void UpdateHand(int i, in LocomotionInput input, LocomotionSettings p, SweepFunction sweep, out Vector3 push)
        {
            push = Vector3.zero;
            Vector3 head = bodyCenter;
            Vector3 target = HandTarget(i, input, p);
            hands[i].target = target;

            // If the drawn hand drifted too far from the real one, start again from the head.
            Vector3 from = hands[i].position;
            if ((from - target).sqrMagnitude > p.unstickDistance * p.unstickDistance)
                from = head;

            Vector3 move = target - from;
            bool didHit = sweep(from, target, p.handRadius, 0f, out SweepHit hit);

            // A hand touching a surface and moving away from it is free.
            bool movingAway = hit.startPenetrating && Vector3.Dot(move, hit.normal) > 0f;

            if (didHit && !movingAway)
            {
                hands[i].position = hit.startPenetrating
                    ? from + hit.normal * (hit.penetrationDepth + Skin)
                    : hit.location + hit.normal * Skin;
                hands[i].touching = true;
                push = hands[i].position - target;
            }
            else
            {
                hands[i].position = target;
                hands[i].touching = false;
            }
        }

        public void Step(in LocomotionInput input, LocomotionSettings p, float dt, SweepFunction sweep)
        {
            if (!Initialized || dt <= 0f) return;
            Vector3 unused = Vector3.zero;

            // 1. Room-scale head movement. The head goes where the player's real head is, unless blocked.
            {
                Vector3 desiredHead = ToWorld(input, input.headLocal);
                MoveBody(desiredHead - bodyCenter, p, sweep, ref unused);
                // Whatever the body could not follow is taken off the playspace, so the head stays out of walls.
                playspace -= desiredHead - bodyCenter;
            }

            Vector3 playspaceBefore = playspace;

            // 2. Velocity and gravity.
            velocity.y -= p.gravity * dt;
            velocity *= Mathf.Max(0f, 1f - p.airDrag * dt);
            {
                Vector3 normal = Vector3.zero;
                Vector3 moved = MoveBody(velocity * dt, p, sweep, ref normal);
                playspace += moved;
                bool hitSomething = normal != Vector3.zero;
                onGround = hitSomething && normal.y >= p.walkableFloorY;
                if (hitSomething)
                    velocity = Vector3.ProjectOnPlane(velocity, normal); // lose the velocity into the surface
                if (!hitSomething && velocity.y <= 0f)
                {
                    // Resting moves are smaller than the skin gap, so probe just below the body for ground.
                    float len = Mathf.Max(0f, p.bodyHeight);
                    Vector3 c = bodyCenter + new Vector3(0f, -len * 0.5f, 0f);
                    if (sweep(c, c + Vector3.down * (Skin * 3f), p.bodyRadius, len * 0.5f + p.bodyRadius, out SweepHit g)
                        && g.normal.y >= p.walkableFloorY)
                        onGround = true;
                }
                if (onGround)
                {
                    // Resting on the ground: friction stops horizontal sliding.
                    Vector3 horizontal = new Vector3(velocity.x, 0f, velocity.z);
                    horizontal *= Mathf.Max(0f, 1f - p.groundFriction * dt);
                    if (horizontal.sqrMagnitude < p.groundStopSpeed * p.groundStopSpeed)
                        horizontal = Vector3.zero;
                    velocity = new Vector3(horizontal.x, Mathf.Max(velocity.y, 0f), horizontal.z);
                }
            }

            // 3. Hands.
            int touchingCount = 0;
            Vector3 totalPush = Vector3.zero;
            for (int i = 0; i < 2; i++)
            {
                UpdateHand(i, input, p, sweep, out Vector3 push);
                if (hands[i].touching)
                {
                    touchingCount++;
                    totalPush += push;
                }
            }
            touching = touchingCount > 0;

            // 4. Move the body opposite to the push.
            if (touching)
            {
                Vector3 moved = MoveBody(totalPush / touchingCount, p, sweep, ref unused);
                playspace += moved;
            }

            // Free hands follow the moved body.
            for (int i = 0; i < 2; i++)
            {
                if (!hands[i].touching)
                    hands[i].position = hands[i].target = HandTarget(i, input, p);
            }

            // 5. Velocity: hands in control, or launch on release.
            Vector3 stepVelocity = (playspace - playspaceBefore) / dt;
            PushHistory(stepVelocity, p.velocityHistorySteps);

            if (touching)
            {
                // Touching a surface cancels existing velocity; fast pushes replace it with
                // averaged push velocity x multiplier, which carries on once the hands leave.
                Vector3 average = AverageHistory();
                velocity = average.magnitude > p.velocityLimit
                    ? Vector3.ClampMagnitude(average * p.jumpMultiplier, p.maxJumpSpeed)
                    : Vector3.zero;
            }
        }

        void PushHistory(Vector3 v, int maxSize)
        {
            maxSize = Mathf.Max(1, maxSize);
            if (history.Count != maxSize)
            {
                history.Clear();
                for (int i = 0; i < maxSize; i++) history.Add(v);
                historyNext = 0;
            }
            history[historyNext] = v;
            historyNext = (historyNext + 1) % maxSize;
        }

        Vector3 AverageHistory()
        {
            if (history.Count == 0) return Vector3.zero;
            Vector3 sum = Vector3.zero;
            foreach (var v in history) sum += v;
            return sum / history.Count;
        }
    }
}
