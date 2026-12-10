using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.Build;
using UnityEditor.XR.Management;
using UnityEditor.XR.Management.Metadata;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.XR.Management;
using UnityEngine.XR.OpenXR;
using UnityEngine.XR.OpenXR.Features;
using UnityEngine.XR.OpenXR.Features.Interactions;
using UnityEngine.XR.OpenXR.Features.MetaQuestSupport;
using UnityEditor.XR.OpenXR.Features;

namespace ApeBelow.EditorTools
{
    /// <summary>
    /// One-time project configuration: layers, URP for Quest, OpenXR (Quest + PC VR), Android player
    /// settings, TextMeshPro resources. Safe to re-run. Menu: Ape Below > Setup > Project Settings.
    /// </summary>
    public static class ProjectSetup
    {
        const string SettingsDir = "Assets/ApeBelow/Settings";

        [MenuItem("Ape Below/Setup/Project Settings (layers, URP, OpenXR, Quest)", priority = 200)]
        public static void Run()
        {
            Directory.CreateDirectory(SettingsDir);
            SetupLayers();
            SetupRendering();
            SetupPlayer();
            SetupXR();
            ImportTMP();
            AssetDatabase.SaveAssets();
            Debug.Log("[ApeBelow] PROJECT_SETUP_OK");
        }

        // ------------------------------------------------------------------ layers

        static void SetupLayers()
        {
            var tagManager = new SerializedObject(AssetDatabase.LoadAllAssetsAtPath("ProjectSettings/TagManager.asset")[0]);
            var layers = tagManager.FindProperty("layers");
            void Set(int i, string name) => layers.GetArrayElementAtIndex(i).stringValue = name;
            Set(Layers.Player, "Player");
            Set(Layers.Hollow, "Hollow");
            Set(Layers.Pickup, "Pickup");
            Set(Layers.LocalHead, "LocalHead");
            tagManager.ApplyModifiedPropertiesWithoutUndo();

            // Nothing in the game uses rigidbody physics between these, but keep them apart anyway.
            foreach (int a in new[] { Layers.Player, Layers.Hollow, Layers.Pickup, Layers.LocalHead })
                for (int b = 0; b < 32; b++)
                    if (b == Layers.Player || b == Layers.Hollow || b == Layers.Pickup || b == Layers.LocalHead) Physics.IgnoreLayerCollision(a, b, true);
        }

        // ------------------------------------------------------------------ URP

        static void SetupRendering()
        {
            string rendererPath = SettingsDir + "/URP_Renderer.asset";
            string assetPath = SettingsDir + "/URP_Quest.asset";
            var renderer = AssetDatabase.LoadAssetAtPath<UniversalRendererData>(rendererPath);
            if (!renderer)
            {
                renderer = ScriptableObject.CreateInstance<UniversalRendererData>();
                renderer.postProcessData = AssetDatabase.LoadAssetAtPath<PostProcessData>("Packages/com.unity.render-pipelines.universal/Runtime/Data/PostProcessData.asset");
                AssetDatabase.CreateAsset(renderer, rendererPath);
            }
            // Forward+: no per-object light limit (the whole cave is one mesh lit by many lights).
            renderer.renderingMode = RenderingMode.ForwardPlus;
            renderer.depthPrimingMode = DepthPrimingMode.Disabled;
            EditorUtility.SetDirty(renderer);

            var asset = AssetDatabase.LoadAssetAtPath<UniversalRenderPipelineAsset>(assetPath);
            if (!asset)
            {
                asset = UniversalRenderPipelineAsset.Create(renderer);
                AssetDatabase.CreateAsset(asset, assetPath);
            }
            asset.msaaSampleCount = 4;
            asset.supportsHDR = false;
            asset.renderScale = 1f;
            asset.shadowDistance = 0f;
            asset.supportsCameraDepthTexture = false;
            asset.supportsCameraOpaqueTexture = false;
            var so = new SerializedObject(asset);
            void SetInt(string prop, int v) { var p = so.FindProperty(prop); if (p != null) p.intValue = v; }
            void SetBool(string prop, bool v) { var p = so.FindProperty(prop); if (p != null) p.boolValue = v; }
            SetInt("m_MainLightRenderingMode", (int)LightRenderingMode.PerPixel);
            SetBool("m_MainLightShadowsSupported", false);
            SetInt("m_AdditionalLightsRenderingMode", (int)LightRenderingMode.PerPixel);
            SetInt("m_AdditionalLightsPerObjectLimit", 8);
            SetBool("m_AdditionalLightShadowsSupported", false);
            so.ApplyModifiedPropertiesWithoutUndo();
            EditorUtility.SetDirty(asset);

            GraphicsSettings.defaultRenderPipeline = asset;
            int current = QualitySettings.GetQualityLevel();
            for (int i = 0; i < QualitySettings.names.Length; i++)
            {
                QualitySettings.SetQualityLevel(i, false);
                QualitySettings.renderPipeline = asset;
            }
            QualitySettings.SetQualityLevel(current, false);
        }

        // ------------------------------------------------------------------ player / Android

        static void SetupPlayer()
        {
            PlayerSettings.companyName = "Ape Below";
            PlayerSettings.productName = "Ape Below";
            PlayerSettings.colorSpace = ColorSpace.Linear;
            PlayerSettings.SetApplicationIdentifier(NamedBuildTarget.Android, "com.apebelow.game");
            PlayerSettings.SetApplicationIdentifier(NamedBuildTarget.Standalone, "com.apebelow.game");
            PlayerSettings.Android.minSdkVersion = AndroidSdkVersions.AndroidApiLevel32;
            PlayerSettings.Android.targetSdkVersion = AndroidSdkVersions.AndroidApiLevelAuto;
            PlayerSettings.Android.targetArchitectures = AndroidArchitecture.ARM64;
            PlayerSettings.SetScriptingBackend(NamedBuildTarget.Android, ScriptingImplementation.IL2CPP);
            PlayerSettings.SetScriptingBackend(NamedBuildTarget.Standalone, ScriptingImplementation.Mono2x);
            PlayerSettings.SetUseDefaultGraphicsAPIs(BuildTarget.Android, false);
            PlayerSettings.SetGraphicsAPIs(BuildTarget.Android, new[] { GraphicsDeviceType.Vulkan });
            PlayerSettings.defaultInterfaceOrientation = UIOrientation.LandscapeLeft;
            EditorUserBuildSettings.androidBuildSubtarget = MobileTextureSubtarget.ASTC;
            PlayerSettings.runInBackground = true;
            PlayerSettings.defaultScreenWidth = 1280;
            PlayerSettings.defaultScreenHeight = 720;
            PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
            PlayerSettings.resizableWindow = true;
            PlayerSettings.visibleInBackground = true;

            // Input: both the Input System (OpenXR, simulator) and the old Input Manager.
            var projectSettings = new SerializedObject(AssetDatabase.LoadAllAssetsAtPath("ProjectSettings/ProjectSettings.asset")[0]);
            var input = projectSettings.FindProperty("activeInputHandler");
            if (input != null) input.intValue = 2;
            projectSettings.ApplyModifiedPropertiesWithoutUndo();
        }

        // ------------------------------------------------------------------ XR

        static void SetupXR()
        {
            const string xrDir = "Assets/XR";
            Directory.CreateDirectory(xrDir);
            string perTargetPath = xrDir + "/XRGeneralSettingsPerBuildTarget.asset";

            EditorBuildSettings.TryGetConfigObject(XRGeneralSettings.k_SettingsKey, out XRGeneralSettingsPerBuildTarget perTarget);
            if (!perTarget) perTarget = AssetDatabase.LoadAssetAtPath<XRGeneralSettingsPerBuildTarget>(perTargetPath);
            if (!perTarget)
            {
                perTarget = ScriptableObject.CreateInstance<XRGeneralSettingsPerBuildTarget>();
                AssetDatabase.CreateAsset(perTarget, perTargetPath);
            }
            EditorBuildSettings.AddConfigObject(XRGeneralSettings.k_SettingsKey, perTarget, true);

            foreach (var group in new[] { BuildTargetGroup.Standalone, BuildTargetGroup.Android })
            {
                var settings = perTarget.SettingsForBuildTarget(group);
                if (!settings)
                {
                    settings = ScriptableObject.CreateInstance<XRGeneralSettings>();
                    settings.name = group + " Settings";
                    perTarget.SetSettingsForBuildTarget(group, settings);
                    AssetDatabase.AddObjectToAsset(settings, perTarget);
                }
                if (!settings.Manager)
                {
                    var manager = ScriptableObject.CreateInstance<XRManagerSettings>();
                    manager.name = group + " Providers";
                    settings.Manager = manager;
                    AssetDatabase.AddObjectToAsset(manager, perTarget);
                }
                // Quest starts XR itself; on PC our XRBootstrap does it, so the game still runs without a headset.
                var sso = new SerializedObject(settings);
                sso.FindProperty("m_InitManagerOnStart").boolValue = group == BuildTargetGroup.Android;
                sso.ApplyModifiedPropertiesWithoutUndo();
                XRPackageMetadataStore.AssignLoader(settings.Manager, "UnityEngine.XR.OpenXR.OpenXRLoader", group);
                EditorUtility.SetDirty(settings);
                EditorUtility.SetDirty(settings.Manager);
            }
            EditorUtility.SetDirty(perTarget);
            AssetDatabase.SaveAssets();

            ConfigureOpenXR(BuildTargetGroup.Android, true);
            ConfigureOpenXR(BuildTargetGroup.Standalone, false);
        }

        static void ConfigureOpenXR(BuildTargetGroup group, bool quest)
        {
            var settings = OpenXRSettings.GetSettingsForBuildTargetGroup(group);
            if (!settings)
            {
                Debug.LogWarning("[ApeBelow] OpenXR settings not found for " + group + " (run setup again after the editor restarts).");
                return;
            }
            FeatureHelpers.RefreshFeatures(group);
            settings.renderMode = OpenXRSettings.RenderMode.SinglePassInstanced;
            foreach (var f in settings.GetFeatures())
            {
                if (f is OculusTouchControllerProfile) f.enabled = true;
                if (f is MetaQuestTouchPlusControllerProfile) f.enabled = true;
                if (f is MetaQuestTouchProControllerProfile) f.enabled = true;
                if (f is MetaQuestFeature) f.enabled = quest;
                if (!quest && (f is ValveIndexControllerProfile || f is HTCViveControllerProfile || f is KHRSimpleControllerProfile)) f.enabled = true;
            }
            EditorUtility.SetDirty(settings);
        }

        // ------------------------------------------------------------------ TextMeshPro

        [MenuItem("Ape Below/Setup/Import TextMeshPro Resources", priority = 203)]
        public static void ImportTMP()
        {
            if (AssetDatabase.FindAssets("t:TMP_Settings", new[] { "Assets" }).Length > 0) return;
            Debug.Log("[ApeBelow] Importing TMP Essential Resources");
            var info = UnityEditor.PackageManager.PackageInfo.FindForAssetPath("Packages/com.unity.ugui");
            string pkg = info != null ? Path.Combine(info.resolvedPath, "Package Resources", "TMP Essential Resources.unitypackage") : "";
            if (File.Exists(pkg)) AssetDatabase.ImportPackage(pkg, false);
            else Debug.LogWarning("[ApeBelow] TMP Essential Resources package not found at " + pkg);
        }
    }
}
