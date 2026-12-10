using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

namespace ApeBelow.EditorTools
{
    /// <summary>
    /// Ape Below > Setup > Locomotion Self-Test: runs the arm locomotion against real Unity colliders with
    /// scripted hands (settle on the floor, push up off the floor, jump, push off a wall) and logs PASS/FAIL.
    /// Command line: -executeMethod ApeBelow.EditorTools.LocomotionSelfTest.RunBatch
    /// </summary>
    public static class LocomotionSelfTest
    {
        const float Dt = 1f / 90f;
        static int failures;

        [MenuItem("Ape Below/Setup/Locomotion Self-Test (log)", priority = 211)]
        public static void Run()
        {
            if (!Application.isBatchMode && !EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) return;
            failures = 0;
            EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
            var floor = GameObject.CreatePrimitive(PrimitiveType.Cube);
            floor.transform.position = new Vector3(0f, -0.5f, 0f);
            floor.transform.localScale = new Vector3(20f, 1f, 20f);
            var wall = GameObject.CreatePrimitive(PrimitiveType.Cube);
            wall.transform.position = new Vector3(0f, 2f, 1.5f);
            wall.transform.localScale = new Vector3(20f, 4f, 1f); // front face at z = 1
            Physics.SyncTransforms();

            var go = new GameObject("TestPlayer");
            var loco = go.AddComponent<PhysicalLocomotion>();
            loco.settings = AssetDatabase.LoadAssetAtPath<LocomotionSettings>(ContentBuilder.LocomotionPath);
            var p = loco.Params;
            float rest = p.bodyHeight + p.bodyRadius;

            Vector3 head = new Vector3(0f, 1.6f, 0f);
            Vector3 l = new Vector3(-0.25f, 1.15f, 0.2f), r = new Vector3(0.25f, 1.15f, 0.2f);
            LocomotionInput In() => new LocomotionInput { playspaceRotation = Quaternion.identity, headLocal = head, leftHandLocal = l, rightHandLocal = r };
            void Run(float seconds) { for (float t = 0; t < seconds; t += Dt) loco.Simulate(Dt, In(), Vector3.zero); }
            float HeadY() => loco.Solver.bodyCenter.y;

            // 1. Standing still: the body capsule lands on the floor.
            Run(2f);
            Check("settle: head rests bodyHeight+radius above the floor", Mathf.Abs(HeadY() - rest) < 0.03f, $"head {HeadY():F3}, expected {rest:F3}");
            Check("settle: on ground", loco.OnGround, "");

            // 2. Hands go down to the floor and keep pushing: the body rises.
            float handFloorLocal = 0f - loco.Solver.playspace.y + p.handRadius; // local height where the hands meet the floor
            for (float t = 0; t < 1f; t += Dt)
            {
                float y = Mathf.Lerp(1.15f, handFloorLocal - 0.5f, t);
                l.y = r.y = y;
                loco.Simulate(Dt, In(), Vector3.zero);
            }
            l.y = r.y = handFloorLocal - 0.5f;
            Run(0.3f);
            Check("push: hands touching the floor", loco.IsHandTouching(0) && loco.IsHandTouching(1), "");
            Check("push: body lifted about 0.5 m", Mathf.Abs(HeadY() - (rest + 0.5f)) < 0.08f, $"head {HeadY():F3}, expected ~{rest + 0.5f:F3}");

            // 3. Jump: shove down fast, then lift the hands away.
            float before = HeadY();
            for (int i = 0; i < 6; i++)
            {
                l.y -= 0.05f; r.y -= 0.05f; // 4.5 m/s
                loco.Simulate(Dt, In(), Vector3.zero);
            }
            l.y = r.y = 1.15f;
            loco.Simulate(Dt, In(), Vector3.zero);
            float launch = loco.Velocity.y;
            float peak = HeadY();
            for (int i = 0; i < 90; i++) { loco.Simulate(Dt, In(), Vector3.zero); peak = Mathf.Max(peak, HeadY()); }
            Check("jump: launched upward", launch > 1.5f, $"vy {launch:F2} m/s");
            Check("jump: rose above the push height", peak > before + 0.5f, $"peak {peak:F2}, before {before:F2}");
            Check("jump: capped at max jump speed", launch <= p.maxJumpSpeed + 0.01f, $"vy {launch:F2}");
            Run(2f);
            Check("jump: landed again", Mathf.Abs(HeadY() - rest) < 0.05f, $"head {HeadY():F3}");

            // 4. Push off the wall in front (z = 1): the body goes backwards.
            float z0 = loco.Solver.bodyCenter.z;
            float wallLocal = 1f - loco.Solver.playspace.z - p.handRadius;
            l = new Vector3(-0.25f, 1.15f, 0.2f); r = new Vector3(0.25f, 1.15f, 0.2f);
            bool touchedWall = false;
            for (float t = 0; t < 0.6f; t += Dt)
            {
                l.z = r.z = Mathf.Lerp(0.2f, wallLocal + 0.6f, t / 0.6f);
                loco.Simulate(Dt, In(), Vector3.zero);
                touchedWall |= loco.IsHandTouching(0) && loco.Solver.hands[0].position.z <= 1f - p.handRadius + 0.01f;
            }
            Check("wall: hands stopped at the wall surface", touchedWall, "");
            Check("wall: body pushed back", loco.Solver.bodyCenter.z < z0 - 0.3f, $"z {loco.Solver.bodyCenter.z:F2} from {z0:F2}");

            // 5. Walking into the wall with the head: the playspace slides back, the head stays out.
            l = new Vector3(-0.25f, 1.15f, 0.2f); r = new Vector3(0.25f, 1.15f, 0.2f);
            Run(1f);
            for (float t = 0; t < 1f; t += Dt) { head.z = Mathf.Lerp(0f, 3f, t); loco.Simulate(Dt, In(), Vector3.zero); }
            Check("room-scale: head kept out of the wall", loco.Solver.bodyCenter.z <= 1f - p.bodyRadius + 0.01f, $"head z {loco.Solver.bodyCenter.z:F3}");

            Object.DestroyImmediate(go);
            Debug.Log(failures == 0 ? "[ApeBelow] LOCO_SELFTEST_PASS" : $"[ApeBelow] LOCO_SELFTEST_FAIL ({failures} failed)");
        }

        public static void RunBatch()
        {
            Run();
            EditorApplication.Exit(failures == 0 ? 0 : 1);
        }

        static void Check(string name, bool ok, string detail)
        {
            if (!ok) failures++;
            Debug.Log($"[ApeBelow] {(ok ? "PASS" : "FAIL")} {name} {detail}");
        }
    }
}
