using System.Collections;
using System.IO;
using UnityEngine;
using UnityEngine.SceneManagement;

namespace ApeBelow
{
    public enum RoundState { Playing, Won, Lost }

    /// <summary>
    /// The horror loop for the cave level: collect every glowstone, get back to the lift, don't get caught
    /// by the Hollow. Caught = round lost; back at the lift with all stones = round won. Either way the level restarts.
    ///
    /// Smoke tests (command line): -ABHuntTest (hunt, catch, restart) and -ABHuntWinTest (avatar seen from outside, win).
    /// Screenshots go to -ABShotDir &lt;folder&gt; (default: the player's persistent data folder).
    /// </summary>
    public class HuntGame : MonoBehaviour
    {
        public static HuntGame Instance { get; private set; }

        [Tooltip("Seconds from a win or loss to the level restarting.")] public float restartDelay = 6f;

        RoundState round = RoundState.Playing;
        int collected, required;
        float lastExitNag = -100f;
        static int shotIndex;

        public RoundState Round => round;
        public int Collected => collected;
        public int Required => required;

        void Awake() => Instance = this;
        void OnDestroy() { if (Instance == this) Instance = null; }

        IEnumerator Start()
        {
            var content = GameContent.Get();
            required = Glowstone.All.Count;
            if (content.caveAmbience) Sfx.Play2D(content.caveAmbience, content.caveAmbienceVolume, true);
            Debug.Log($"[ApeBelow] Hunt round started: {required} glowstones to find");

            foreach (var p in VRPlayer.All) p.Fade(Color.black, new Color(0f, 0f, 0f, 0f), 2.5f);

            if (XRBootstrap.HasArg("-ABHuntWinTest")) StartCoroutine(WinTest());
            else if (XRBootstrap.HasArg("-ABHuntTest")) StartCoroutine(HuntTest());

            yield return new WaitForSeconds(1f);
            Broadcast($"Find the {required} glowstones.\nTouch them to take them.\nSlapping hard is LOUD.\nSomething down here listens.", 9f, new Color(0.85f, 0.9f, 1f));
            PushObjective();
        }

        public void OnGlowstoneCollected(VRPlayer by)
        {
            if (round != RoundState.Playing) return;
            collected++;
            PushObjective();
            Debug.Log($"[ApeBelow] Glowstone {collected}/{required}");
            if (collected >= required)
            {
                Broadcast("That's all of them.\nGet back to the lift!", 6f, new Color(0.4f, 1f, 0.6f));
                // The cave answers: wake the Hollow and send it toward the player.
                foreach (var h in HollowApe.All.ToArray()) h.WakeUp();
                if (by) HollowApe.ReportNoise(by.Eye.position, 1000f);
            }
            else
            {
                Broadcast($"Glowstone {collected} / {required}", 2.5f, new Color(0.4f, 0.9f, 1f));
            }
        }

        public void OnPlayerAtExit(VRPlayer p)
        {
            if (round != RoundState.Playing) return;
            if (collected >= required)
            {
                EndRound(RoundState.Won);
                return;
            }
            if (Time.time - lastExitNag > 8f)
            {
                lastExitNag = Time.time;
                Broadcast($"The lift won't move.\n{required - collected} glowstones still out there.", 3f, new Color(1f, 0.8f, 0.4f));
            }
        }

        public void OnPlayerCaught(VRPlayer victim, HollowApe hollow)
        {
            if (round != RoundState.Playing) return;
            EndRound(RoundState.Lost);
            if (XRBootstrap.HasArg("-ABHuntTest")) StartCoroutine(ShotAfter(0.25f));
        }

        void EndRound(RoundState result)
        {
            round = result;
            Debug.Log($"[ApeBelow] Round over: {(result == RoundState.Won ? "WON" : "LOST")}");
            if (result == RoundState.Won)
            {
                foreach (var h in HollowApe.All) h.Freeze();
                Sfx.Play2D(GameContent.Get().winSting);
                // Fade most of the way (not fully) so the result text stays readable in the headset.
                foreach (var p in VRPlayer.All) p.Fade(new Color(0.67f, 0.78f, 0.9f, 0f), new Color(0.67f, 0.78f, 0.9f, 0.75f), 3f);
                Broadcast("YOU ESCAPED\nwith every glowstone.", restartDelay, new Color(0.2f, 0.6f, 0.25f));
            }
            else
            {
                StartCoroutine(LossFade());
            }
            StartCoroutine(RestartAfter(restartDelay));
        }

        IEnumerator LossFade()
        {
            int got = collected;
            yield return new WaitForSeconds(1.4f); // let the jumpscare land before the screen goes
            foreach (var p in VRPlayer.All) p.Fade(new Color(0.08f, 0f, 0f, 0f), new Color(0.08f, 0f, 0f, 0.9f), 1f);
            Broadcast($"THE HOLLOW GOT YOU\n{got} / {required} glowstones", restartDelay, new Color(1f, 0.15f, 0.1f));
        }

        IEnumerator RestartAfter(float delay)
        {
            yield return new WaitForSeconds(delay);
            Debug.Log("[ApeBelow] Restarting hunt level");
            SceneManager.LoadScene(SceneManager.GetActiveScene().buildIndex);
        }

        void Broadcast(string message, float duration, Color color)
        {
            foreach (var p in VRPlayer.All) p.ShowMessage(message, duration, color);
        }

        void PushObjective()
        {
            foreach (var p in VRPlayer.All) p.SetObjective(collected, required);
        }

        // ------------------------------------------------------------------ smoke tests

        static string ShotDir()
        {
            var args = System.Environment.GetCommandLineArgs();
            for (int i = 0; i < args.Length - 1; i++)
                if (string.Equals(args[i], "-ABShotDir", System.StringComparison.OrdinalIgnoreCase)) return args[i + 1];
            return Application.persistentDataPath;
        }

        static void Shot(string label)
        {
            string dir = ShotDir();
            Directory.CreateDirectory(dir);
            string path = Path.Combine(dir, $"shot_{shotIndex++:00}_{label}.png");
            ScreenCapture.CaptureScreenshot(path);
            Debug.Log("[ApeBelow] Screenshot " + path);
        }

        IEnumerator ShotAfter(float t)
        {
            yield return new WaitForSeconds(t);
            Shot("caught");
            yield return new WaitForSeconds(3f);
            Shot("lost");
        }

        IEnumerator HuntTest()
        {
            Debug.Log("[ApeBelow] ABHuntTest: smoke test mode");
            foreach (var h in HollowApe.All) h.wakeDelay = 4f;
            StartCoroutine(TraceHollow());
            yield return new WaitForSeconds(3f);
            Shot("start");
            yield return new WaitForSeconds(5f);
            if (VRPlayer.All.Count > 0)
            {
                Debug.Log("[ApeBelow] ABHuntTest: loud noise at the player");
                HollowApe.ReportNoise(VRPlayer.All[0].Eye.position, 1000f);
            }
            while (round == RoundState.Playing)
            {
                yield return new WaitForSeconds(4f);
                Shot("hunt");
            }
        }

        IEnumerator TraceHollow()
        {
            while (true)
            {
                foreach (var h in HollowApe.All)
                {
                    float d = VRPlayer.All.Count > 0 ? Vector3.Distance(VRPlayer.All[0].Eye.position, h.transform.position) : -1f;
                    Debug.Log($"[ApeBelow] ABHuntTest: Hollow at {h.transform.position:F1}, {h.State}, speed {h.Velocity.magnitude:F1}, {d:F1} m from player");
                }
                yield return new WaitForSeconds(2f);
            }
        }

        IEnumerator WinTest()
        {
            Debug.Log("[ApeBelow] ABHuntWinTest: start");
            foreach (var h in HollowApe.All) h.Freeze();
            yield return new WaitForSeconds(2f);
            var player = VRPlayer.All.Count > 0 ? VRPlayer.All[0] : null;
            Camera outside = null;
            if (player)
            {
                // Look at the avatar from outside.
                Transform eye = player.Eye;
                Vector3 fwd = eye.forward; fwd.y = 0f; fwd.Normalize();
                var camGo = new GameObject("OutsideCamera");
                camGo.transform.position = eye.position + fwd * 1.6f + Vector3.up * 0.1f;
                camGo.transform.rotation = Quaternion.LookRotation(eye.position - Vector3.up * 0.25f - camGo.transform.position);
                outside = camGo.AddComponent<Camera>();
                outside.depth = 10f;
                outside.nearClipPlane = 0.05f;
                var lamp = camGo.AddComponent<Light>();
                lamp.type = LightType.Spot;
                lamp.range = 8f;
                lamp.spotAngle = 70f;
                lamp.intensity = 2f;
                Debug.Log("[ApeBelow] ABHuntWinTest: outside view of the avatar");
            }
            yield return new WaitForSeconds(1f);
            Shot("avatar_outside");
            yield return new WaitForSeconds(0.5f);
            if (outside) Destroy(outside.gameObject);
            foreach (var g in Glowstone.All.ToArray()) g.Collect(player);
            yield return new WaitForSeconds(2f);
            if (player) OnPlayerAtExit(player);
            yield return new WaitForSeconds(1.5f);
            Shot("won");
        }
    }
}
