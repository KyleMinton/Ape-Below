using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

namespace ApeBelow.EditorTools
{
    /// <summary>
    /// The "Ape Below" menu: one click to the things you change most.
    /// Also makes the Play button always start the cave hunt (turn off with Ape Below > Play Button Starts Cave Hunt).
    /// </summary>
    [InitializeOnLoad]
    public static class ApeBelowMenu
    {
        const string PlayPref = "ApeBelow.PlayStartsCaveHunt";

        static ApeBelowMenu()
        {
            EditorApplication.delayCall += () =>
            {
                ApplyPlayScene();
                // First time the project opens: show the cave instead of an empty scene.
                var active = EditorSceneManager.GetActiveScene();
                if (!Application.isBatchMode && string.IsNullOrEmpty(active.path) && !active.isDirty && System.IO.File.Exists(ContentBuilder.ScenePath))
                    EditorSceneManager.OpenScene(ContentBuilder.ScenePath);
            };
        }

        static void ApplyPlayScene()
        {
            bool on = EditorPrefs.GetBool(PlayPref, true);
            EditorSceneManager.playModeStartScene = on ? AssetDatabase.LoadAssetAtPath<SceneAsset>(ContentBuilder.ScenePath) : null;
        }

        static void Select(string path)
        {
            var o = AssetDatabase.LoadMainAssetAtPath(path);
            if (!o)
            {
                EditorUtility.DisplayDialog("Ape Below", path + " doesn't exist yet. Run Ape Below > Setup > Build Missing Content.", "OK");
                return;
            }
            Selection.activeObject = o;
            EditorGUIUtility.PingObject(o);
        }

        [MenuItem("Ape Below/Game Content (monster, glowstones, sounds, animations)", priority = 1)]
        static void OpenContent() => Select(ContentBuilder.ContentPath);

        [MenuItem("Ape Below/Player Prefab (your ape's body parts)", priority = 2)]
        static void OpenPlayer() => AssetDatabase.OpenAsset(AssetDatabase.LoadAssetAtPath<GameObject>(ContentBuilder.PlayerPrefab));

        [MenuItem("Ape Below/Locomotion Settings", priority = 3)]
        static void OpenLocomotion() => Select(ContentBuilder.LocomotionPath);

        [MenuItem("Ape Below/Materials Folder (textures for placeholder art)", priority = 4)]
        static void OpenMaterials() => Select(ContentBuilder.Root + "/Materials");

        [MenuItem("Ape Below/Open Cave Hunt Scene", priority = 20)]
        static void OpenScene()
        {
            if (EditorSceneManager.SaveCurrentModifiedScenesIfUserWantsTo()) EditorSceneManager.OpenScene(ContentBuilder.ScenePath);
        }

        [MenuItem("Ape Below/Play Button Starts Cave Hunt", priority = 21)]
        static void TogglePlay()
        {
            EditorPrefs.SetBool(PlayPref, !EditorPrefs.GetBool(PlayPref, true));
            ApplyPlayScene();
        }

        [MenuItem("Ape Below/Play Button Starts Cave Hunt", true)]
        static bool TogglePlayValidate()
        {
            Menu.SetChecked("Ape Below/Play Button Starts Cave Hunt", EditorPrefs.GetBool(PlayPref, true));
            return true;
        }

        [MenuItem("Ape Below/Swapping Guide", priority = 40)]
        static void OpenGuide() => Application.OpenURL("file:///" + System.IO.Path.GetFullPath("../Docs/Unity-Swapping-Content.md").Replace('\\', '/'));

        /// <summary>Command line: everything from scratch (project settings, then content).</summary>
        public static void SetupAllBatch()
        {
            ProjectSetup.Run();
            ContentBuilder.Build(System.Environment.GetCommandLineArgs().Contains("-force"));
        }
    }

    static class ArgsExt
    {
        public static bool Contains(this string[] args, string a) => System.Array.IndexOf(args, a) >= 0;
    }
}
