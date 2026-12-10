using System.Collections.Generic;
using UnityEngine;
using UnityEngine.AI;

namespace ApeBelow
{
    public enum HollowState
    {
        Dormant,     // asleep in its lair until the wake delay runs out
        Patrol,      // wandering the cave
        Investigate, // walking to the last noise it heard
        Chase,       // sees a player
        Kill         // caught someone; the round is over
    }

    /// <summary>
    /// The Hollow: a tall cave ape that hunts by sound and sight, walking the level's NavMesh.
    /// Players make noise by slapping surfaces hard (VRPlayer), so moving fast is loud and gets it coming.
    /// Its look comes from Game Content (monster model, animations, sounds); with no model set it uses
    /// the placeholder body built from simple shapes under BodyRoot.
    /// The object's origin is at its feet; BodyRoot sits 1.15 m up (the body's centre).
    /// </summary>
    [RequireComponent(typeof(NavMeshAgent))]
    public class HollowApe : MonoBehaviour
    {
        public static readonly List<HollowApe> All = new List<HollowApe>();

        [Header("Tuning")]
        [Tooltip("Seconds after the round starts before it wakes.")] public float wakeDelay = 40f;
        public float patrolSpeed = 2.3f;
        public float investigateSpeed = 3.8f;
        [Tooltip("Arm-locomotion players burst to ~6-7 m/s, so a good runner can still escape.")] public float chaseSpeed = 5.2f;
        public float sightRange = 26f;
        [Tooltip("Half-angle of its vision cone, degrees.")] public float sightHalfAngle = 65f;
        [Tooltip("Inside this range it notices a player in any direction (smell / breath).")] public float senseRange = 4.5f;
        [Tooltip("Seconds without seeing the player before a chase becomes a search.")] public float loseSightTime = 3.5f;
        [Tooltip("Distance from its grabbing point to the player's head that counts as caught.")] public float catchRadius = 1.4f;
        public float patrolRadius = 35f;
        public bool debugState;

        [Header("Placeholder body (hidden when Game Content has a Monster Model)")]
        public Transform bodyRoot;
        public Transform torso, head, muzzle, jaw, eyeL, eyeR, shoulderL, shoulderR, legL, legR;
        public Light eyeGlow;
        [Tooltip("Material on the eyes; its emission is changed by state.")]
        public Renderer eyeRendererL, eyeRendererR;

        [Header("Sound")]
        public AudioSource breathAudio;
        public AudioSource heartbeatAudio;

        static readonly Color EyeCalm = new Color(1.2f, 0.1f, 0.02f);
        static readonly Color EyeHunt = new Color(2.5f, 0.12f, 0.02f);

        NavMeshAgent agent;
        HollowState state = HollowState.Dormant;
        float stateTime, senseTimer, repathTimer, lastSeenTime = -1000f, lastHowlTime = -1000f, stuckTime;
        float walkPhase, lastStepPhase, lookAroundUntil;
        int investigateRetries;
        Vector3 lastKnownLocation;
        bool hasMoveGoal, frozen;
        VRPlayer target;
        AudioClip howlSound, stepSound, screamSound;
        Material eyeMaterial;

        // Custom model
        GameObject customModel;
        Animator animator;
        bool animatorSlots;
        string currentLoop;
        float oneShotUntil;
        float walkAnimSpeed = 2.3f, runAnimSpeed = 5.2f;
        float killEyeHeight = 1.77f;
        GameContent content;

        public HollowState State => state;
        public Vector3 Velocity => agent && agent.enabled ? agent.velocity : Vector3.zero;
        Vector3 EyePosition => head ? head.position : transform.position + Vector3.up * 1.8f;

        void Awake()
        {
            agent = GetComponent<NavMeshAgent>();
            agent.speed = patrolSpeed;
            agent.acceleration = 14f;
            agent.angularSpeed = 300f;
            agent.stoppingDistance = 0.6f;
            agent.autoBraking = true;
        }

        void OnEnable() => All.Add(this);
        void OnDisable() => All.Remove(this);

        void Start()
        {
            content = GameContent.Get();
            howlSound = content.monsterHowl;
            stepSound = content.monsterFootstep;
            screamSound = content.jumpscare;
            if (eyeRendererL)
            {
                eyeMaterial = eyeRendererL.material;
                if (eyeRendererR) eyeRendererR.sharedMaterial = eyeMaterial;
            }
            if (breathAudio && content.monsterBreathLoop)
            {
                breathAudio.clip = content.monsterBreathLoop;
                breathAudio.loop = true;
                breathAudio.Play();
            }
            if (heartbeatAudio && content.heartbeatLoop)
            {
                heartbeatAudio.clip = content.heartbeatLoop;
                heartbeatAudio.loop = true;
                heartbeatAudio.volume = 0f;
                heartbeatAudio.Play();
            }
            SetupCustomModel();
            if (!agent.isOnNavMesh && NavMesh.SamplePosition(transform.position, out var hit, 4f, NavMesh.AllAreas)) agent.Warp(hit.position);
            SetState(HollowState.Dormant);
            Debug.Log($"[ApeBelow] {name} ready, wakes in {wakeDelay:F0} s (on navmesh: {agent.isOnNavMesh})");
        }

        // ------------------------------------------------------------------ custom model

        void SetupCustomModel()
        {
            if (!content.monsterModel) return;
            bool animated = content.monsterModel.GetComponentInChildren<Animator>() || content.monsterIdleAnim || content.monsterWalkAnim || content.monsterRunAnim;
            // Unrigged models ride the body root (they bob with the placeholder's walk); rigged ones stand on the feet.
            Transform parent = animated ? transform : bodyRoot;
            customModel = Instantiate(content.monsterModel, parent);
            customModel.name = "MonsterModel";
            customModel.transform.localPosition = content.monsterModelPosition - (animated ? Vector3.zero : bodyRoot.localPosition);
            customModel.transform.localRotation = Quaternion.Euler(content.monsterModelRotation);
            customModel.transform.localScale = content.monsterModelScale;
            Sfx.SetLayerRecursively(customModel, Layers.Hollow);
            foreach (var c in customModel.GetComponentsInChildren<Collider>()) c.enabled = false;
            if (content.monsterMaterial) Sfx.ApplyMaterials(customModel, content.monsterMaterial, Color.white, Color.black);

            // Hide the placeholder shapes; Head stays as an invisible marker for eyes, sight and grabbing.
            foreach (var r in bodyRoot.GetComponentsInChildren<Renderer>(true))
                if (!r.transform.IsChildOf(customModel.transform)) r.enabled = false;
            if (eyeGlow) eyeGlow.enabled = content.keepEyeGlowWithCustomModel;

            animator = customModel.GetComponentInChildren<Animator>();
            bool hasSlots = content.monsterIdleAnim || content.monsterWalkAnim || content.monsterRunAnim || content.monsterHowlAnim || content.monsterCatchAnim;
            if (hasSlots)
            {
                if (!animator) animator = customModel.AddComponent<Animator>();
                var baseController = Resources.Load<RuntimeAnimatorController>("HollowAnimatorBase");
                if (baseController)
                {
                    var over = new AnimatorOverrideController(baseController);
                    AnimationClip idle = content.monsterIdleAnim ? content.monsterIdleAnim : content.monsterWalkAnim;
                    AnimationClip walk = content.monsterWalkAnim ? content.monsterWalkAnim : content.monsterRunAnim;
                    AnimationClip run = content.monsterRunAnim ? content.monsterRunAnim : walk;
                    Override(over, "Idle", idle ? idle : run);
                    Override(over, "Walk", walk);
                    Override(over, "Run", run);
                    Override(over, "Howl", content.monsterHowlAnim);
                    Override(over, "Catch", content.monsterCatchAnim);
                    animator.runtimeAnimatorController = over;
                    animatorSlots = true;
                }
                walkAnimSpeed = Mathf.Max(0.1f, content.monsterWalkAnimSpeed);
                runAnimSpeed = Mathf.Max(0.1f, content.monsterRunAnimSpeed);
            }
            if (animator) animator.cullingMode = AnimatorCullingMode.AlwaysAnimate;
            Debug.Log($"[ApeBelow] {name} uses custom model {content.monsterModel.name} (animator: {(animator ? "yes" : "no")}, slots: {animatorSlots})");
        }

        static void Override(AnimatorOverrideController over, string name, AnimationClip clip)
        {
            if (!clip) return;
            foreach (var original in over.animationClips)
                if (original.name == name) over[original] = clip;
        }

        void PlayOneShotAnim(AnimationClip clip, string stateName, bool holdLastFrame)
        {
            if (!animatorSlots || !clip) return;
            animator.speed = 1f;
            animator.CrossFadeInFixedTime(stateName, 0.15f);
            currentLoop = null;
            oneShotUntil = holdLastFrame ? float.MaxValue : Time.time + clip.length;
            if (holdLastFrame) Invoke(nameof(HoldPose), clip.length);
        }

        void HoldPose() { if (animator) animator.speed = 0f; }

        void UpdateCustomAnimation()
        {
            if (!animator) return;
            float speed = Velocity.magnitude;
            // Your own Animator Controller can read these if it has parameters with these names.
            foreach (var p in animator.parameters)
            {
                if (p.name == "Speed" && p.type == AnimatorControllerParameterType.Float) animator.SetFloat("Speed", speed);
                if (p.name == "State" && p.type == AnimatorControllerParameterType.Int) animator.SetInteger("State", (int)state);
            }
            if (!animatorSlots || Time.time < oneShotUntil) return;

            string want;
            float rate = 1f;
            if (speed < 0.4f || state == HollowState.Dormant)
            {
                want = "Idle";
                rate = content.monsterIdleAnim ? 1f : 0f; // no idle clip: freeze the walk
            }
            else if (state == HollowState.Chase && content.monsterRunAnim)
            {
                want = "Run";
                rate = speed / runAnimSpeed;
            }
            else
            {
                want = "Walk";
                rate = speed / (content.monsterWalkAnim ? walkAnimSpeed : runAnimSpeed);
            }
            if (want != currentLoop)
            {
                animator.CrossFadeInFixedTime(want, 0.2f);
                currentLoop = want;
            }
            animator.speed = rate == 0f ? 0f : Mathf.Clamp(rate, 0.4f, 2.5f);
            // Loop even if the clip wasn't imported with Loop Time ticked.
            var info = animator.GetCurrentAnimatorStateInfo(0);
            if (!animator.IsInTransition(0) && !info.loop && info.normalizedTime >= 1f && info.IsName(want)) animator.Play(want, 0, 0f);
        }

        // ------------------------------------------------------------------ public API

        /// <summary>Any gameplay noise: every Hollow within radius may come to look.</summary>
        public static void ReportNoise(Vector3 location, float radius)
        {
            for (int i = All.Count - 1; i >= 0; i--) All[i].HearNoise(location, radius);
        }

        /// <summary>Ends Dormant early.</summary>
        public void WakeUp()
        {
            if (state != HollowState.Dormant || frozen) return;
            PlayOneShot(howlSound, 1f, 0.9f);
            PlayOneShotAnim(content ? content.monsterHowlAnim : null, "Howl", false);
            lastHowlTime = Time.time;
            SetState(HollowState.Patrol);
        }

        /// <summary>Stops hunting (used when the round ends).</summary>
        public void Freeze()
        {
            frozen = true;
            if (agent.enabled && agent.isOnNavMesh) agent.ResetPath();
        }

        // ------------------------------------------------------------------ brain

        void HearNoise(Vector3 location, float radius)
        {
            if (frozen || state == HollowState.Kill || state == HollowState.Chase) return;
            if (Vector3.Distance(location, transform.position) > radius) return;
            if (state == HollowState.Dormant) WakeUp(); // loud enough to wake it early
            lastKnownLocation = location;
            SetState(HollowState.Investigate);
        }

        void SetState(HollowState s)
        {
            if (state != s) Debug.Log($"[ApeBelow] Hollow: {state} -> {s}");
            state = s;
            stateTime = 0f;
            repathTimer = 0f;
            hasMoveGoal = false;
            stuckTime = 0f;
            lookAroundUntil = 0f;
            investigateRetries = 0;
            if (eyeMaterial) eyeMaterial.SetColor("_EmissionColor", s == HollowState.Chase || s == HollowState.Kill ? EyeHunt : EyeCalm);
            if (eyeGlow) eyeGlow.intensity = s == HollowState.Chase ? 6f : (s == HollowState.Dormant ? 0.4f : (s == HollowState.Kill ? 0.25f : 1.8f));
        }

        void Update()
        {
            float dt = Time.deltaTime;
            stateTime += dt;
            if (!frozen)
            {
                if (state == HollowState.Dormant)
                {
                    if (stateTime >= wakeDelay) WakeUp();
                }
                else if (state != HollowState.Kill)
                {
                    senseTimer -= dt;
                    if (senseTimer <= 0f)
                    {
                        senseTimer = 0.15f;
                        ThinkSenses();
                    }
                    UpdateMovement(dt);
                }
            }
            UpdatePlaceholderAnimation(dt);
            UpdateCustomAnimation();
            UpdateHeartbeat();
        }

        bool CanSee(VRPlayer p, out Vector3 headPos)
        {
            headPos = p.Eye.position;
            Vector3 eye = EyePosition;
            Vector3 to = headPos - eye;
            float dist = to.magnitude;
            if (dist > sightRange) return false;
            bool inCone = Vector3.Dot(transform.forward, to.normalized) >= Mathf.Cos(sightHalfAngle * Mathf.Deg2Rad);
            if (!inCone && dist > senseRange) return false;
            return !Physics.Linecast(eye, headPos, Layers.WorldMask, QueryTriggerInteraction.Ignore);
        }

        void ThinkSenses()
        {
            float now = Time.time;
            VRPlayer best = null;
            Vector3 bestHead = Vector3.zero;
            float bestDist = float.MaxValue;
            foreach (var p in VRPlayer.All)
            {
                if (CanSee(p, out Vector3 h))
                {
                    float d = Vector3.Distance(h, transform.position);
                    if (d < bestDist) { best = p; bestHead = h; bestDist = d; }
                }
            }

            if (best)
            {
                target = best;
                lastSeenTime = now;
                lastKnownLocation = bestHead;
                if (state != HollowState.Chase)
                {
                    SetState(HollowState.Chase);
                    if (now - lastHowlTime > 8f)
                    {
                        lastHowlTime = now;
                        PlayOneShot(howlSound, 1f, Random.Range(0.95f, 1.1f));
                        PlayOneShotAnim(content.monsterHowlAnim, "Howl", false);
                    }
                }
            }
            else if (state == HollowState.Chase && now - lastSeenTime > loseSightTime)
            {
                SetState(HollowState.Investigate); // lost it: search where it was last seen
            }

            // Catch check (also when it can't quite see, e.g. head inside a wall edge).
            if (state == HollowState.Chase && target)
            {
                Vector3 th = target.Eye.position;
                Vector3 flat = th - transform.position;
                float heightDiff = th.y - (transform.position.y + 1.15f);
                flat.y = 0f;
                // Long arms: anything within reach around it counts, wherever it faces.
                bool inReach = flat.magnitude <= catchRadius + 0.4f && Mathf.Abs(heightDiff) < 2.5f;
                if (inReach || Vector3.Distance(th, GrabPoint) <= catchRadius) Catch(target, th);
            }
        }

        Vector3 GrabPoint => EyePosition + transform.forward * 0.4f;

        void Catch(VRPlayer victim, Vector3 victimHead)
        {
            SetState(HollowState.Kill);
            PlayOneShotAnim(content.monsterCatchAnim, "Catch", true);
            if (agent.isOnNavMesh) agent.ResetPath();
            agent.enabled = false;
            // Jumpscare: put its face right in front of the player's eyes, wherever they were looking.
            Vector3 view = victim.Eye.forward;
            view.y = 0f;
            if (view.sqrMagnitude < 1e-4f) view = transform.position - victimHead;
            view.y = 0f;
            view.Normalize();
            // Its head sits ~0.48 m ahead of its centre. Keep its feet at its own floor height.
            Vector3 spot = victimHead + view * (0.70f + 0.48f);
            transform.SetPositionAndRotation(new Vector3(spot.x, transform.position.y, spot.z), Quaternion.LookRotation(-view));
            // It bends down (or rears up) so its face is level with the player's eyes.
            killEyeHeight = victimHead.y - transform.position.y;
            PlayOneShot(screamSound, 1f);
            Debug.Log($"[ApeBelow] Hollow caught {victim.name}");
            victim.LampFailing();
            if (HuntGame.Instance) HuntGame.Instance.OnPlayerCaught(victim, this);
        }

        bool MoveTo(Vector3 location, float speed)
        {
            if (!agent.enabled || !agent.isOnNavMesh) return hasMoveGoal = false;
            agent.speed = speed;
            Vector3 goal = location;
            if (NavMesh.SamplePosition(location, out NavMeshHit hit, 8f, NavMesh.AllAreas)) goal = hit.position;
            hasMoveGoal = agent.SetDestination(goal);
            return hasMoveGoal;
        }

        bool AgentIdle => !agent.pathPending && (!agent.hasPath || agent.remainingDistance <= agent.stoppingDistance + 0.05f);

        bool RandomPoint(Vector3 center, float radius, out Vector3 point)
        {
            var path = new NavMeshPath();
            for (int i = 0; i < 12; i++)
            {
                Vector3 candidate = center + Random.insideUnitSphere * radius;
                if (NavMesh.SamplePosition(candidate, out NavMeshHit hit, 6f, NavMesh.AllAreas)
                    && agent.CalculatePath(hit.position, path) && path.status == NavMeshPathStatus.PathComplete)
                {
                    point = hit.position;
                    return true;
                }
            }
            point = transform.position;
            return false;
        }

        void UpdateMovement(float dt)
        {
            if (!agent.enabled || !agent.isOnNavMesh) return;
            bool idle = AgentIdle;
            float now = Time.time;

            // Unstick: if it should be walking but isn't, give up on this goal.
            if (hasMoveGoal && !idle && agent.velocity.magnitude < 0.2f) stuckTime += dt; else stuckTime = 0f;
            bool stuck = stuckTime > 2.5f;

            switch (state)
            {
                case HollowState.Patrol:
                    if (idle || stuck || !hasMoveGoal)
                    {
                        if (lookAroundUntil == 0f && hasMoveGoal && !stuck) lookAroundUntil = now + Random.Range(1f, 3f); // pause and listen
                        if (now >= lookAroundUntil)
                        {
                            lookAroundUntil = 0f;
                            // Bias wandering toward the players so the cave never goes quiet for long.
                            Vector3 center = transform.position;
                            if (Random.value < 0.45f && VRPlayer.All.Count > 0) center = VRPlayer.All[0].Eye.position;
                            if (RandomPoint(center, patrolRadius, out Vector3 p)) MoveTo(p, patrolSpeed); else hasMoveGoal = false;
                        }
                    }
                    break;

                case HollowState.Investigate:
                {
                    Vector3 flat = transform.position - lastKnownLocation;
                    flat.y = 0f;
                    if (!hasMoveGoal && stateTime < 0.5f) MoveTo(lastKnownLocation, investigateSpeed);
                    else if ((idle || stuck) && investigateRetries < 3 && flat.magnitude > 4f)
                    {
                        investigateRetries++; // the path stopped short: plan again
                        MoveTo(lastKnownLocation, investigateSpeed);
                    }
                    else if (idle || stuck)
                    {
                        if (lookAroundUntil == 0f) lookAroundUntil = now + 3f;
                        transform.Rotate(0f, 70f * dt, 0f); // sniff around, turning slowly
                        if (now >= lookAroundUntil) SetState(HollowState.Patrol);
                    }
                    break;
                }

                case HollowState.Chase:
                {
                    if (!target) break;
                    Vector3 th = target.Eye.position;
                    Vector3 to = th - transform.position;
                    to.y = 0f;
                    if (now - lastSeenTime < 0.5f && to.magnitude < 4f)
                    {
                        // Close and in sight: lunge straight at it.
                        if (agent.hasPath) agent.ResetPath();
                        hasMoveGoal = false;
                        agent.Move(to.normalized * chaseSpeed * dt);
                        transform.rotation = Quaternion.Slerp(transform.rotation, Quaternion.LookRotation(to), 10f * dt);
                        repathTimer = 0f;
                        break;
                    }
                    repathTimer -= dt;
                    if (repathTimer <= 0f)
                    {
                        repathTimer = 0.25f;
                        MoveTo(now - lastSeenTime < 0.5f ? th : lastKnownLocation, chaseSpeed);
                    }
                    break;
                }
            }
        }

        // ------------------------------------------------------------------ placeholder animation + audio

        void UpdatePlaceholderAnimation(float dt)
        {
            if (!bodyRoot) return;
            float speed = Velocity.magnitude;
            if (state == HollowState.Chase && agent.enabled && !agent.hasPath) speed = Mathf.Max(speed, chaseSpeed * 0.8f); // lunging
            float time = Time.time;

            // Knuckle-walk: arms swing opposite each other, body bobs, faster when running.
            walkPhase += dt * (1.5f + speed / 0.7f);
            float swing = Mathf.Clamp01(speed / 4f);
            float s = Mathf.Sin(walkPhase);
            if (shoulderL) shoulderL.localRotation = Quaternion.Euler(-(35f * s * swing + 10f * swing), 0f, -8f);
            if (shoulderR) shoulderR.localRotation = Quaternion.Euler(-(-35f * s * swing + 10f * swing), 0f, 8f);
            if (legL) legL.localRotation = Quaternion.Euler(20f * s * swing, 0f, 0f);
            if (legR) legR.localRotation = Quaternion.Euler(-20f * s * swing, 0f, 0f);

            float breath = Mathf.Sin(time * (state == HollowState.Chase ? 7f : 1.6f));
            Vector3 root = new Vector3(0f, 1.15f + Mathf.Abs(Mathf.Cos(walkPhase)) * 0.08f * swing + breath * 0.015f, 0f);
            if (torso) torso.localScale = new Vector3(0.75f + breath * 0.02f, 1.25f, 0.85f);

            // Dormant: curled low. Kill: rears up with its jaw open.
            if (state == HollowState.Dormant) root.y -= 0.35f;
            bool screaming = state == HollowState.Kill || (state == HollowState.Chase && time - lastHowlTime < 1.5f);
            if (jaw) jaw.localPosition = new Vector3(0f, screaming ? -0.70f : -0.48f, 0.35f);
            if (state == HollowState.Kill)
            {
                root.y = Mathf.Max(0.3f, killEyeHeight - 0.62f);
                if (shoulderL) shoulderL.localRotation = Quaternion.Euler(-110f, 0f, -25f);
                if (shoulderR) shoulderR.localRotation = Quaternion.Euler(-110f, 0f, 25f);
            }
            bodyRoot.localPosition = root;

            // Head tracks the target while hunting.
            if (head)
            {
                Quaternion want = Quaternion.identity;
                if (target && (state == HollowState.Chase || state == HollowState.Kill))
                {
                    Vector3 local = transform.InverseTransformPoint(target.Eye.position);
                    float yaw = Mathf.Clamp(Mathf.Atan2(local.x, local.z) * Mathf.Rad2Deg, -70f, 70f);
                    float pitch = Mathf.Clamp(Mathf.Atan2(local.y - 1.77f, new Vector2(local.x, local.z).magnitude) * Mathf.Rad2Deg, -40f, 50f);
                    want = Quaternion.Euler(-pitch, yaw, 0f);
                }
                else if (state == HollowState.Investigate)
                {
                    want = Quaternion.Euler(-Mathf.Sin(time * 1.3f) * 10f, Mathf.Sin(time * 0.9f) * 50f, Mathf.Sin(time * 2.1f) * 12f);
                }
                head.localRotation = Quaternion.Slerp(head.localRotation, want, 1f - Mathf.Exp(-6f * dt));
            }

            // Heavy footfalls.
            if (speed > 0.6f && Mathf.Sin(walkPhase) * Mathf.Sin(lastStepPhase) <= 0f && walkPhase != lastStepPhase)
                PlayOneShot(stepSound, Mathf.Clamp(speed / 4f, 0.35f, 1f), Random.Range(0.85f, 1.05f));
            lastStepPhase = walkPhase;
        }

        void UpdateHeartbeat()
        {
            // Heartbeat for the local player, louder as it gets close.
            if (!heartbeatAudio || !heartbeatAudio.clip || VRPlayer.All.Count == 0) return;
            float dist = Vector3.Distance(VRPlayer.All[0].Eye.position, transform.position);
            float volume = Mathf.InverseLerp(22f, 3f, dist);
            if (state == HollowState.Dormant || frozen) volume *= 0.3f;
            if (state == HollowState.Chase) volume = Mathf.Max(volume, 0.5f);
            heartbeatAudio.volume = volume;
            heartbeatAudio.pitch = state == HollowState.Chase ? 1.35f : 1f;
        }

        void PlayOneShot(AudioClip clip, float volume = 1f, float pitch = 1f)
        {
            if (!clip) return;
            bool far = clip == howlSound || clip == screamSound;
            Sfx.PlayAt(clip, EyePosition, volume, pitch, far ? 6f : 1.5f, far ? 60f : 18f);
        }

        void OnGUI()
        {
            if (!debugState) return;
            GUI.color = Color.red;
            GUI.Label(new Rect(10, 50, 600, 22), $"Hollow: {state} speed {Velocity.magnitude:F1}");
        }
    }
}
