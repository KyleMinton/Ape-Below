using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.AI;

namespace ApeBelow.EditorTools
{
    /// <summary>Ape Below > Setup > Check Level: logs whether the level's pieces line up (floor under the player, navmesh reach).</summary>
    public static class LevelCheck
    {
        [MenuItem("Ape Below/Setup/Check Level (log)", priority = 210)]
        public static void Run()
        {
            foreach (var path in new[] { "SM_Cave", "SM_Glowstone" })
            {
                var mesh = AssetDatabase.LoadAssetAtPath<Mesh>($"Assets/ApeBelow/Art/Generated/Cave/{path}.fbx");
                if (mesh) Debug.Log($"[ApeBelow] CHECK mesh {path} bounds {mesh.bounds.min:F2} .. {mesh.bounds.max:F2}");
            }
            var arm = AssetDatabase.LoadAssetAtPath<Mesh>("Assets/ApeBelow/Art/Generated/Gibbon/SM_GibbonArm.fbx");
            if (arm) Debug.Log($"[ApeBelow] CHECK arm bounds {arm.bounds.min:F2} .. {arm.bounds.max:F2} (expect z 0..1)");

            EditorSceneManager.OpenScene(ContentBuilder.ScenePath);
            Physics.SyncTransforms();
            var player = Object.FindFirstObjectByType<VRPlayer>();
            if (player)
            {
                Vector3 p = player.transform.position;
                bool floor = Physics.Raycast(p + Vector3.up * 1.6f, Vector3.down, out var hit, 5f, Layers.WorldMask);
                Debug.Log($"[ApeBelow] CHECK player at {p:F2}, floor below: {(floor ? hit.point.ToString("F2") + " (" + hit.collider.name + ")" : "NONE")}");
                bool ceil = Physics.Raycast(p + Vector3.up * 0.1f, Vector3.up, out var up, 20f, Layers.WorldMask);
                Debug.Log($"[ApeBelow] CHECK headroom above player: {(ceil ? up.distance.ToString("F2") : "none")} m");
            }
            Vector3 from = player ? player.transform.position : Vector3.zero;
            NavMesh.SamplePosition(from, out var start, 5f, NavMesh.AllAreas);
            var path2 = new NavMeshPath();
            foreach (var g in Object.FindObjectsByType<Glowstone>(FindObjectsSortMode.None))
            {
                bool onNav = NavMesh.SamplePosition(g.transform.position, out var nh, 3f, NavMesh.AllAreas);
                NavMesh.CalculatePath(start.position, nh.position, NavMesh.AllAreas, path2);
                Debug.Log($"[ApeBelow] CHECK {g.name} at {g.transform.position:F2} navmesh {(onNav ? "yes" : "NO")} path {path2.status}");
            }
            foreach (var h in Object.FindObjectsByType<HollowApe>(FindObjectsSortMode.None))
            {
                bool onNav = NavMesh.SamplePosition(h.transform.position, out var nh, 3f, NavMesh.AllAreas);
                NavMesh.CalculatePath(start.position, nh.position, NavMesh.AllAreas, path2);
                Debug.Log($"[ApeBelow] CHECK {h.name} at {h.transform.position:F2} navmesh {(onNav ? nh.position.ToString("F2") : "NO")} path to player {path2.status}");
            }
            var tri = NavMesh.CalculateTriangulation();
            Debug.Log($"[ApeBelow] CHECK navmesh triangles {tri.indices.Length / 3}");
        }
    }
}
