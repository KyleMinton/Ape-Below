using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.Build.Reporting;
using UnityEngine;

namespace ApeBelow.EditorTools
{
    /// <summary>Builds: Quest APK (Ape Below > Build > Quest APK) and a Windows build for smoke tests.</summary>
    public static class BuildTools
    {
        static string[] Scenes => EditorBuildSettings.scenes.Where(s => s.enabled).Select(s => s.path).ToArray();

        [MenuItem("Ape Below/Build/Quest APK", priority = 100)]
        public static void BuildQuest() => BuildQuestInternal(false);

        [MenuItem("Ape Below/Build/Quest APK and Install on Headset", priority = 101)]
        public static void BuildQuestAndRun() => BuildQuestInternal(true);

        static void BuildQuestInternal(bool run)
        {
            Directory.CreateDirectory("Builds");
            var opts = new BuildPlayerOptions
            {
                scenes = Scenes,
                locationPathName = "Builds/ApeBelow.apk",
                target = BuildTarget.Android,
                targetGroup = BuildTargetGroup.Android,
                options = run ? BuildOptions.AutoRunPlayer : BuildOptions.None,
            };
            Report(BuildPipeline.BuildPlayer(opts));
        }

        [MenuItem("Ape Below/Build/Windows (PC VR or flat)", priority = 110)]
        public static void BuildWindows()
        {
            Directory.CreateDirectory("Builds/Windows");
            var opts = new BuildPlayerOptions
            {
                scenes = Scenes,
                locationPathName = "Builds/Windows/ApeBelow.exe",
                target = BuildTarget.StandaloneWindows64,
                targetGroup = BuildTargetGroup.Standalone,
            };
            Report(BuildPipeline.BuildPlayer(opts));
        }

        static void Report(BuildReport r)
        {
            Debug.Log($"[ApeBelow] BUILD_{(r.summary.result == BuildResult.Succeeded ? "OK" : "FAILED")} {r.summary.outputPath} {r.summary.totalSize / (1024 * 1024)} MB, {r.summary.totalErrors} errors");
            if (Application.isBatchMode && r.summary.result != BuildResult.Succeeded) EditorApplication.Exit(1);
        }
    }
}
