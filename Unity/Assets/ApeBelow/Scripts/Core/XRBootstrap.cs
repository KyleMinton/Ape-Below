using System;
using UnityEngine;
using UnityEngine.XR.Management;

namespace ApeBelow
{
    /// <summary>
    /// Starts OpenXR when the game starts (Quest starts it on its own; on PC this does it, so the
    /// game falls back to mouse-and-keyboard when no headset is connected).
    /// Command-line -ABNoXR (or the smoke-test flags) skips it.
    /// </summary>
    public static class XRBootstrap
    {
        public static bool HasArg(string arg) => Array.Exists(Environment.GetCommandLineArgs(), a => string.Equals(a, arg, StringComparison.OrdinalIgnoreCase));

        public static bool SkipXR => HasArg("-ABNoXR") || HasArg("-ABHuntTest") || HasArg("-ABHuntWinTest");

        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
        static void Init()
        {
            if (SkipXR) return;
            var settings = XRGeneralSettings.Instance;
            if (settings == null || settings.Manager == null || settings.Manager.activeLoader != null) return;
            settings.Manager.InitializeLoaderSync();
            if (settings.Manager.activeLoader != null)
            {
                settings.Manager.StartSubsystems();
                Application.quitting += Shutdown;
                Debug.Log("[ApeBelow] XR started: " + settings.Manager.activeLoader.name);
            }
            else
            {
                Debug.Log("[ApeBelow] No headset found, using mouse and keyboard.");
            }
        }

        static void Shutdown()
        {
            var m = XRGeneralSettings.Instance ? XRGeneralSettings.Instance.Manager : null;
            if (m != null && m.activeLoader != null)
            {
                m.StopSubsystems();
                m.DeinitializeLoader();
            }
        }
    }
}
