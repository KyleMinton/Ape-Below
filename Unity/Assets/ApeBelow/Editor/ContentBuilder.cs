using System;
using System.Collections.Generic;
using System.IO;
using TMPro;
using Unity.AI.Navigation;
using UnityEditor;
using UnityEditor.Animations;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.AI;
using UnityEngine.Rendering;
using UnityEngine.SceneManagement;
using Object = UnityEngine.Object;

namespace ApeBelow.EditorTools
{
    /// <summary>
    /// Builds the game's assets from the generated art: materials, Game Content, Locomotion Settings,
    /// the Player / Hollow / Glowstone / Exit Lift prefabs and the CaveHunt scene (from cave_layout.json).
    /// Ape Below > Setup > Build Missing Content only makes what doesn't exist yet (your edits are kept).
    /// Ape Below > Setup > Rebuild All Placeholder Content (overwrites) starts the prefabs and scene again.
    /// </summary>
    public static class ContentBuilder
    {
        public const string Root = "Assets/ApeBelow";
        const string Art = Root + "/Art/Generated";
        const string MatDir = Root + "/Materials";
        const string PrefabDir = Root + "/Prefabs";
        const string SceneDir = Root + "/Scenes";
        public const string ScenePath = SceneDir + "/CaveHunt.unity";
        public const string PlayerPrefab = PrefabDir + "/Player.prefab";
        public const string HollowPrefab = PrefabDir + "/Hollow.prefab";
        public const string GlowstonePrefab = PrefabDir + "/Glowstone.prefab";
        public const string LiftPrefab = PrefabDir + "/ExitLift.prefab";
        public const string ContentPath = Root + "/Resources/GameContent.asset";
        public const string LocomotionPath = Root + "/Settings/LocomotionSettings.asset";

        [MenuItem("Ape Below/Setup/Build Missing Content", priority = 201)]
        public static void BuildMissing() => Build(false);

        [MenuItem("Ape Below/Setup/Rebuild All Placeholder Content (overwrites prefabs and scene)", priority = 202)]
        public static void RebuildAll()
        {
            if (!Application.isBatchMode && !EditorUtility.DisplayDialog("Rebuild placeholder content?",
                    "This rebuilds the Player, Hollow, Glowstone and Exit Lift prefabs and the CaveHunt scene from scratch. Changes you made to them are lost. Game Content, Locomotion Settings and materials are kept.", "Rebuild", "Cancel"))
                return;
            Build(true);
        }

        public static void Build(bool force)
        {
            foreach (var d in new[] { MatDir, PrefabDir, SceneDir, Root + "/Resources", Root + "/Settings", Root + "/Custom" })
                Directory.CreateDirectory(d);
            AssetDatabase.Refresh();

            var mats = BuildMaterials();
            BuildSettingsAssets();
            BuildAnimatorBase();
            if (force || !Exists(PlayerPrefab)) BuildPlayer(mats);
            if (force || !Exists(HollowPrefab)) BuildHollow(mats);
            if (force || !Exists(GlowstonePrefab)) BuildGlowstone(mats);
            if (force || !Exists(LiftPrefab)) BuildLift(mats);
            if (force || !Exists(ScenePath)) BuildScene(mats);
            AddSceneToBuild();
            AssetDatabase.SaveAssets();
            Debug.Log("[ApeBelow] CONTENT_BUILD_OK");
        }

        static bool Exists(string path) => !string.IsNullOrEmpty(AssetDatabase.AssetPathToGUID(path, AssetPathToGUIDOptions.OnlyExistingAssets));

        // ------------------------------------------------------------------ materials

        class Mats : Dictionary<string, Material> { }

        static Material Mat(string name, Color color, bool vertexColor = true, Color? emission = null, bool worldAligned = false, Texture tex = null)
        {
            string path = $"{MatDir}/{name}.mat";
            var m = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (m) return m; // keep any texture/colour you set
            m = new Material(Shader.Find("ApeBelow/Lit"));
            // Colours here are linear values (as in the Unreal project); SetColor expects sRGB.
            m.SetColor("_BaseColor", color.gamma);
            m.SetFloat("_UseVertexColor", vertexColor ? 1f : 0f);
            m.SetColor("_EmissionColor", (emission ?? Color.black).gamma);
            if (worldAligned)
            {
                m.SetFloat("_WorldAligned", 1f);
                m.EnableKeyword("_WORLD_ALIGNED");
                m.SetFloat("_WorldTextureSize", 2f);
            }
            if (tex) m.SetTexture("_BaseMap", tex);
            AssetDatabase.CreateAsset(m, path);
            return m;
        }

        static Mats BuildMaterials()
        {
            var t = new Mats
            {
                ["Cave"] = Mat("M_Cave", Color.white, worldAligned: true),
                ["Rock"] = Mat("M_Rock", Color.white, worldAligned: true),
                ["Avatar"] = Mat("M_Avatar", Color.white),
                ["Glowstone"] = Mat("M_Glowstone", Color.white, emission: new Color(0.8f, 3.4f, 4f)),
                ["HollowSkin"] = Mat("M_HollowSkin", new Color(0.045f, 0.04f, 0.042f), false),
                ["HollowFace"] = Mat("M_HollowFace", new Color(0.42f, 0.38f, 0.33f), false),
                ["HollowMouth"] = Mat("M_HollowMouth", new Color(0.08f, 0f, 0f), false, new Color(0.15f, 0f, 0f)),
                ["HollowEye"] = Mat("M_HollowEye", Color.black, false, new Color(1.2f, 0.1f, 0.02f)),
                ["Wood"] = Mat("M_LiftWood", new Color(0.22f, 0.13f, 0.07f), false),
                ["Rope"] = Mat("M_LiftRope", new Color(0.35f, 0.27f, 0.15f), false),
                ["Lantern"] = Mat("M_LiftLantern", new Color(1f, 0.6f, 0.25f), false, new Color(6f, 3f, 1f)),
                ["HandSphere"] = Mat("M_HandSphere", new Color(0.5f, 0.45f, 0.4f), false),
            };
            foreach (var part in new[] { "Head", "Torso", "Hand", "Arm" })
            {
                var tex = AssetDatabase.LoadAssetAtPath<Texture2D>($"{Art}/MonkeyHollow/T_Monkey{part}.png");
                t["Monkey" + part] = Mat("M_Monkey" + part, Color.white, true, null, false, tex);
            }
            string fadePath = MatDir + "/M_Fade.mat";
            var fade = AssetDatabase.LoadAssetAtPath<Material>(fadePath);
            if (!fade)
            {
                fade = new Material(Shader.Find("ApeBelow/Overlay"));
                fade.SetColor("_Color", new Color(0, 0, 0, 0));
                AssetDatabase.CreateAsset(fade, fadePath);
            }
            t["Fade"] = fade;
            return t;
        }

        // ------------------------------------------------------------------ settings + content

        static AudioClip Clip(string name) => AssetDatabase.LoadAssetAtPath<AudioClip>($"{Art}/Audio/{name}.wav");

        static void BuildSettingsAssets()
        {
            if (!Exists(LocomotionPath)) AssetDatabase.CreateAsset(ScriptableObject.CreateInstance<LocomotionSettings>(), LocomotionPath);
            if (!Exists(ContentPath))
            {
                var c = ScriptableObject.CreateInstance<GameContent>();
                c.caveAmbience = Clip("S_CaveAmbience");
                c.handSlap = Clip("S_Slap");
                c.glowstonePickup = Clip("S_OrePickup");
                c.monsterBreathLoop = Clip("S_HollowBreath");
                c.monsterFootstep = Clip("S_HollowStep");
                c.monsterHowl = Clip("S_HollowHowl");
                c.jumpscare = Clip("S_Jumpscare");
                c.heartbeatLoop = Clip("S_Heartbeat");
                c.winSting = Clip("S_Win");
                AssetDatabase.CreateAsset(c, ContentPath);
            }
        }

        static void BuildAnimatorBase()
        {
            string path = Root + "/Resources/HollowAnimatorBase.controller";
            if (Exists(path)) return;
            var controller = AnimatorController.CreateAnimatorControllerAtPath(path);
            var sm = controller.layers[0].stateMachine;
            foreach (var name in new[] { "Idle", "Walk", "Run", "Howl", "Catch" })
            {
                var clip = new AnimationClip { name = name };
                AssetDatabase.AddObjectToAsset(clip, controller);
                var state = sm.AddState(name);
                state.motion = clip;
                if (name == "Idle") sm.defaultState = state;
            }
            AssetDatabase.SaveAssets();
        }

        // ------------------------------------------------------------------ helpers

        static GameObject Child(Transform parent, string name, Vector3 localPos = default, Vector3? euler = null, Vector3? scale = null)
        {
            var go = new GameObject(name);
            go.transform.SetParent(parent, false);
            go.transform.localPosition = localPos;
            go.transform.localEulerAngles = euler ?? Vector3.zero;
            go.transform.localScale = scale ?? Vector3.one;
            return go;
        }

        static GameObject Shape(PrimitiveType type, Transform parent, string name, Vector3 pos, Vector3 scale, Material mat, Vector3? euler = null, bool keepCollider = false)
        {
            var go = GameObject.CreatePrimitive(type);
            go.name = name;
            if (!keepCollider) Object.DestroyImmediate(go.GetComponent<Collider>());
            go.transform.SetParent(parent, false);
            go.transform.localPosition = pos;
            go.transform.localEulerAngles = euler ?? Vector3.zero;
            go.transform.localScale = scale;
            var r = go.GetComponent<MeshRenderer>();
            r.sharedMaterial = mat;
            r.shadowCastingMode = ShadowCastingMode.Off;
            return go;
        }

        /// <summary>Puts a model (FBX) inside a slot as a nested prefab, so it can be deleted and replaced by dragging.</summary>
        static GameObject Model(string assetPath, Transform slot, Material mat, string name = null)
        {
            var asset = AssetDatabase.LoadAssetAtPath<GameObject>(assetPath);
            if (!asset)
            {
                Debug.LogWarning("[ApeBelow] Missing model " + assetPath);
                return null;
            }
            var go = (GameObject)PrefabUtility.InstantiatePrefab(asset, slot);
            if (name != null) go.name = name;
            go.transform.localPosition = Vector3.zero;
            go.transform.localRotation = Quaternion.identity;
            go.transform.localScale = Vector3.one;
            foreach (var r in go.GetComponentsInChildren<MeshRenderer>())
            {
                if (mat) r.sharedMaterial = mat;
                r.shadowCastingMode = ShadowCastingMode.Off;
            }
            return go;
        }

        static TextMeshPro Text(Transform parent, string name, Vector3 pos, float size, Color color, string text = "")
        {
            var go = new GameObject(name);
            go.transform.SetParent(parent, false);
            go.transform.localPosition = pos;
            var tmp = go.AddComponent<TextMeshPro>();
            tmp.text = text;
            tmp.fontSize = size;
            tmp.color = color;
            tmp.alignment = TextAlignmentOptions.Center;
            tmp.textWrappingMode = TextWrappingModes.NoWrap;
            tmp.rectTransform.sizeDelta = new Vector2(2f, 1f);
            var r = go.GetComponent<MeshRenderer>();
            r.shadowCastingMode = ShadowCastingMode.Off;
            return tmp;
        }

        /// <summary>Text that draws on top of everything (even a monster in your face).</summary>
        static Material OverlayTextMaterial(TMP_Text text)
        {
            string path = MatDir + "/M_MessageText.mat";
            var mat = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (mat) return mat;
            mat = new Material(text.font.material);
            var overlay = Shader.Find("TextMeshPro/Distance Field Overlay");
            if (overlay) mat.shader = overlay;
            mat.renderQueue = 4001;
            AssetDatabase.CreateAsset(mat, path);
            return mat;
        }

        static void Save(GameObject root, string path)
        {
            PrefabUtility.SaveAsPrefabAsset(root, path);
            Object.DestroyImmediate(root);
        }

        static Light AddLight(Transform parent, string name, LightType type, Vector3 pos, Color color, float intensity, float range)
        {
            var go = Child(parent, name, pos);
            var l = go.AddComponent<Light>();
            l.type = type;
            l.color = color;
            l.intensity = intensity;
            l.range = range;
            l.shadows = LightShadows.None;
            l.lightmapBakeType = LightmapBakeType.Realtime;
            return l;
        }

        // ------------------------------------------------------------------ player

        static void BuildPlayer(Mats m)
        {
            var root = new GameObject("Player");
            root.layer = Layers.Player;
            var loco = root.AddComponent<PhysicalLocomotion>();
            loco.settings = AssetDatabase.LoadAssetAtPath<LocomotionSettings>(LocomotionPath);
            var player = root.AddComponent<VRPlayer>();

            var playspace = Child(root.transform, "Playspace").transform;
            player.playspace = playspace;

            var camGo = Child(playspace, "HeadCamera", new Vector3(0f, 1.6f, 0f));
            var cam = camGo.AddComponent<Camera>();
            cam.nearClipPlane = 0.03f;
            cam.farClipPlane = 200f;
            cam.clearFlags = CameraClearFlags.SolidColor;
            cam.backgroundColor = Color.black;
            cam.tag = "MainCamera";
            camGo.tag = "MainCamera";
            camGo.AddComponent<AudioListener>();
            player.headCamera = cam;

            player.headLamp = AddLight(camGo.transform, "HeadLamp", LightType.Spot, new Vector3(0f, 0f, 0.02f), new Color(0.85f, 0.88f, 1f), 5f, 22f);
            player.headLamp.spotAngle = 84f;
            player.headLamp.innerSpotAngle = 36f;
            AddLight(camGo.transform, "BodyGlow", LightType.Point, new Vector3(0f, -0.45f, 0.45f), new Color(0.7f, 0.75f, 1f), 0.35f, 4.5f);

            player.messageText = Text(camGo.transform, "MessageText", new Vector3(0f, 0f, 0.5f), 0.28f, Color.white);
            player.messageText.fontSharedMaterial = OverlayTextMaterial(player.messageText);
            var fade = Shape(PrimitiveType.Quad, camGo.transform, "FadeOverlay", new Vector3(0f, 0f, 0.12f), new Vector3(1.5f, 1.5f, 1f), m["Fade"]);
            player.fadeOverlay = fade.GetComponent<MeshRenderer>();

            // The ape body: each slot holds a model you can swap or move.
            var avatarGo = Child(playspace, "Avatar");
            var avatar = avatarGo.AddComponent<ApeAvatar>();
            player.avatar = avatar;
            Transform Slot(string name, string model, Material mat)
            {
                var slot = Child(avatarGo.transform, name).transform;
                Model($"{Art}/Gibbon/{model}.fbx", slot, mat);
                return slot;
            }
            avatar.torso = Slot("Torso", "SM_GibbonTorso", m["Avatar"]);
            avatar.head = Slot("Head", "SM_GibbonHead", m["Avatar"]);
            avatar.handL = Slot("HandL", "SM_GibbonHand_L", m["Avatar"]);
            avatar.handR = Slot("HandR", "SM_GibbonHand_R", m["Avatar"]);
            avatar.armL = Slot("ArmL", "SM_GibbonArm", m["Avatar"]);
            avatar.armR = Slot("ArmR", "SM_GibbonArm", m["Avatar"]);
            avatar.ApplyRestPose();

            player.wristText = Text(playspace, "WristText", new Vector3(-0.25f, 1.2f, 0.35f), 0.35f, new Color(0.43f, 0.86f, 1f));
            player.leftHandSphere = Shape(PrimitiveType.Sphere, playspace, "LeftHandSphere", new Vector3(-0.25f, 1.15f, 0.35f), Vector3.one * 0.08f, m["HandSphere"]).transform;
            player.rightHandSphere = Shape(PrimitiveType.Sphere, playspace, "RightHandSphere", new Vector3(0.25f, 1.15f, 0.35f), Vector3.one * 0.08f, m["HandSphere"]).transform;

            Sfx.SetLayerRecursively(root, Layers.Player);
            Save(root, PlayerPrefab);
        }

        // ------------------------------------------------------------------ the Hollow

        static void BuildHollow(Mats m)
        {
            var root = new GameObject("Hollow");
            var agent = root.AddComponent<NavMeshAgent>();
            agent.radius = 0.42f;
            agent.height = 2.3f;
            agent.baseOffset = 0f;
            agent.obstacleAvoidanceType = ObstacleAvoidanceType.LowQualityObstacleAvoidance;
            var h = root.AddComponent<HollowApe>();

            // Coordinates follow the Unreal placeholder (capsule centre at BodyRoot, forward +Z).
            var body = Child(root.transform, "BodyRoot", new Vector3(0f, 1.15f, 0f)).transform;
            h.bodyRoot = body;
            Material skin = m["HollowSkin"], face = m["HollowFace"], mouth = m["HollowMouth"], eye = m["HollowEye"];
            h.torso = Shape(PrimitiveType.Sphere, body, "Torso", new Vector3(0f, 0.15f, 0.05f), new Vector3(0.75f, 1.25f, 0.85f), skin, new Vector3(35f, 0f, 0f)).transform;
            h.head = Shape(PrimitiveType.Sphere, body, "Head", new Vector3(0f, 0.62f, 0.48f), new Vector3(0.5f, 0.55f, 0.55f), skin).transform;
            h.muzzle = Shape(PrimitiveType.Sphere, h.head, "Muzzle", new Vector3(0f, -0.20f, 0.45f), new Vector3(0.7f, 0.5f, 0.65f), face).transform;
            h.jaw = Shape(PrimitiveType.Sphere, h.head, "Jaw", new Vector3(0f, -0.48f, 0.35f), new Vector3(0.6f, 0.3f, 0.55f), mouth).transform;
            h.eyeL = Shape(PrimitiveType.Sphere, h.head, "EyeL", new Vector3(-0.18f, 0.12f, 0.42f), Vector3.one * 0.14f, eye).transform;
            h.eyeR = Shape(PrimitiveType.Sphere, h.head, "EyeR", new Vector3(0.18f, 0.12f, 0.42f), Vector3.one * 0.14f, eye).transform;
            h.eyeRendererL = h.eyeL.GetComponent<Renderer>();
            h.eyeRendererR = h.eyeR.GetComponent<Renderer>();
            h.eyeGlow = AddLight(h.head, "EyeGlow", LightType.Point, new Vector3(0f, 0.10f, 1.1f), new Color(1f, 0.15f, 0.05f), 1.8f, 3.8f);

            h.shoulderL = Child(body, "ShoulderL", new Vector3(-0.42f, 0.45f, 0.30f)).transform;
            h.shoulderR = Child(body, "ShoulderR", new Vector3(0.42f, 0.45f, 0.30f)).transform;
            foreach (var sh in new[] { h.shoulderL, h.shoulderR })
            {
                // Long knuckle-walking arms hanging from the shoulders.
                Shape(PrimitiveType.Cylinder, sh, "Arm", new Vector3(0f, -0.75f, 0f), new Vector3(0.17f, 0.75f, 0.17f), skin);
                Shape(PrimitiveType.Sphere, sh, "Hand", new Vector3(0f, -1.5f, 0.05f), new Vector3(0.26f, 0.2f, 0.32f), skin);
            }
            h.legL = Shape(PrimitiveType.Cylinder, body, "LegL", new Vector3(-0.26f, -0.78f, -0.30f), new Vector3(0.26f, 0.375f, 0.26f), skin).transform;
            h.legR = Shape(PrimitiveType.Cylinder, body, "LegR", new Vector3(0.26f, -0.78f, -0.30f), new Vector3(0.26f, 0.375f, 0.26f), skin).transform;

            var breath = Child(h.head, "BreathAudio").AddComponent<AudioSource>();
            Sfx.Configure3D(breath, 1.5f, 18f);
            h.breathAudio = breath;
            var heart = Child(root.transform, "HeartbeatAudio").AddComponent<AudioSource>();
            heart.spatialBlend = 0f;
            heart.playOnAwake = false;
            h.heartbeatAudio = heart;

            Sfx.SetLayerRecursively(root, Layers.Hollow);
            Save(root, HollowPrefab);
        }

        // ------------------------------------------------------------------ pickups + lift

        static void BuildGlowstone(Mats m)
        {
            var root = new GameObject("Glowstone");
            var g = root.AddComponent<Glowstone>();
            g.crystal = Child(root.transform, "Crystal").transform;
            Model($"{Art}/Cave/SM_Glowstone.fbx", g.crystal, m["Glowstone"]);
            g.glow = AddLight(root.transform, "Glow", LightType.Point, new Vector3(0f, 0.4f, 0f), g.glowColor, 3f, 7f);
            Sfx.SetLayerRecursively(root, Layers.Pickup);
            Save(root, GlowstonePrefab);
        }

        static void BuildLift(Mats m)
        {
            var root = new GameObject("ExitLift");
            var lift = root.AddComponent<ExitLift>();
            // Wooden platform the player can stand and push on.
            var platform = Shape(PrimitiveType.Cylinder, root.transform, "Platform", new Vector3(0f, 0.075f, 0f), new Vector3(3f, 0.075f, 3f), m["Wood"]);
            var mc = platform.AddComponent<MeshCollider>();
            mc.sharedMesh = platform.GetComponent<MeshFilter>().sharedMesh;
            Shape(PrimitiveType.Cylinder, root.transform, "RopeL", new Vector3(-1.3f, 4f, 0f), new Vector3(0.04f, 4f, 0.04f), m["Rope"]);
            Shape(PrimitiveType.Cylinder, root.transform, "RopeR", new Vector3(1.3f, 4f, 0f), new Vector3(0.04f, 4f, 0.04f), m["Rope"]);
            var lantern = Shape(PrimitiveType.Sphere, root.transform, "Lantern", new Vector3(0f, 3.3f, 0f), Vector3.one * 0.25f, m["Lantern"]);
            lift.lanternLight = AddLight(lantern.transform, "LanternLight", LightType.Point, Vector3.zero, new Color(1f, 0.62f, 0.3f), 3f, 14f);
            var sign = Text(root.transform, "Sign", new Vector3(0f, 2.6f, 0f), 3.2f, new Color(1f, 0.75f, 0.47f), "LIFT");
            lift.sign = sign.transform;
            Save(root, LiftPrefab);
        }

        // ------------------------------------------------------------------ scene

        [Serializable] class Prop { public string kind; public float[] loc; public float yaw; public float scale; }
        [Serializable] class Layout
        {
            public float[] player_start, exit, monster;
            public float[][] ore;
            public Prop[] props;
        }

        /// <summary>Unreal cm (X fwd, Y right, Z up) -> Unity metres (X right, Y up, Z fwd).</summary>
        static Vector3 U(float[] ue) => new Vector3(ue[1], ue[2], ue[0]) / 100f;

        static Layout ReadLayout()
        {
            // JsonUtility can't read jagged arrays; parse the few fields by hand with MiniJson-style helpers.
            string json = File.ReadAllText($"{Art}/Cave/cave_layout.json");
            var obj = (Dictionary<string, object>)MiniJson.Parse(json);
            float[] F(object o) => ((List<object>)o).ConvertAll(Convert.ToSingle).ToArray();
            var layout = new Layout
            {
                player_start = F(obj["player_start"]),
                exit = F(obj["exit"]),
                monster = F(obj["monster"]),
                ore = ((List<object>)obj["ore"]).ConvertAll(F).ToArray(),
            };
            var props = new List<Prop>();
            foreach (Dictionary<string, object> p in (List<object>)obj["props"])
                props.Add(new Prop { kind = (string)p["kind"], loc = F(p["loc"]), yaw = Convert.ToSingle(p["yaw"]), scale = Convert.ToSingle(p["scale"]) });
            layout.props = props.ToArray();
            var lights = new List<(Vector3, string)>();
            foreach (List<object> l in (List<object>)obj["fill_lights"])
                lights.Add((U(new[] { Convert.ToSingle(l[0]), Convert.ToSingle(l[1]), Convert.ToSingle(l[2]) }), (string)l[3]));
            fillLights = lights;
            return layout;
        }

        static List<(Vector3 pos, string name)> fillLights;

        static GameObject Static(string assetPath, Transform parent, string name, Vector3 pos, float yaw, float scale, Material mat, bool collider)
        {
            var go = Model(assetPath, parent, mat, name);
            go.transform.position = pos;
            go.transform.rotation = Quaternion.Euler(0f, yaw, 0f);
            go.transform.localScale = Vector3.one * scale;
            if (collider)
            {
                var mf = go.GetComponentInChildren<MeshFilter>();
                var mc = mf.gameObject.AddComponent<MeshCollider>();
                mc.sharedMesh = mf.sharedMesh;
            }
            GameObjectUtility.SetStaticEditorFlags(go, StaticEditorFlags.BatchingStatic | StaticEditorFlags.OccluderStatic | StaticEditorFlags.OccludeeStatic);
            return go;
        }

        static void BuildScene(Mats m)
        {
            var layout = ReadLayout();
            var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);

            var level = new GameObject("Level").transform;
            Static($"{Art}/Cave/SM_Cave.fbx", level, "Cave", Vector3.zero, 0f, 1f, m["Cave"], true);
            var props = new GameObject("Props").transform;
            props.SetParent(level, false);
            for (int i = 0; i < layout.props.Length; i++)
            {
                var p = layout.props[i];
                string model = p.kind == "rock" ? "SM_Rock" : "SM_Stalagmite";
                Static($"{Art}/Cave/{model}.fbx", props, $"{p.kind}_{i:00}", U(p.loc), p.yaw, p.scale, m["Rock"], true);
            }

            // Player: the layout's start sits 0.9 m above the floor (Unreal Player Start).
            Vector3 start = U(layout.player_start) - new Vector3(0f, 0.9f, 0f);
            Vector3 exit = U(layout.exit);
            Vector3 toExit = exit - start; toExit.y = 0f;
            var player = (GameObject)PrefabUtility.InstantiatePrefab(AssetDatabase.LoadAssetAtPath<GameObject>(PlayerPrefab));
            player.transform.SetPositionAndRotation(start, Quaternion.LookRotation(toExit));

            var lift = (GameObject)PrefabUtility.InstantiatePrefab(AssetDatabase.LoadAssetAtPath<GameObject>(LiftPrefab));
            lift.transform.position = exit;

            var stones = new GameObject("Glowstones").transform;
            Color[] colors = { new Color(0.2f, 0.85f, 1f), new Color(0.4f, 1f, 0.5f), new Color(0.9f, 0.5f, 1f), new Color(1f, 0.75f, 0.2f), new Color(0.3f, 0.6f, 1f) };
            var stonePrefab = AssetDatabase.LoadAssetAtPath<GameObject>(GlowstonePrefab);
            for (int i = 0; i < layout.ore.Length; i++)
            {
                var g = (GameObject)PrefabUtility.InstantiatePrefab(stonePrefab, stones);
                g.name = $"Glowstone_{i + 1}";
                g.transform.SetPositionAndRotation(U(layout.ore[i]), Quaternion.Euler(0f, i * 67f, 0f));
                var gs = g.GetComponent<Glowstone>();
                gs.glowColor = colors[i % colors.Length];
                gs.glow.color = gs.glowColor;
            }

            var hollow = (GameObject)PrefabUtility.InstantiatePrefab(AssetDatabase.LoadAssetAtPath<GameObject>(HollowPrefab));
            hollow.name = "TheHollow";
            hollow.transform.SetPositionAndRotation(U(layout.monster) - new Vector3(0f, 1.2f, 0f), Quaternion.Euler(0f, 180f, 0f));
            hollow.GetComponent<HollowApe>().wakeDelay = 40f;

            // Dim fill lights so the space reads in VR without washing out the head lamp.
            var lights = new GameObject("FillLights").transform;
            foreach (var (pos, name) in fillLights)
            {
                bool lair = name == "lair";
                var l = AddLight(lights, "Fill_" + name, LightType.Point, pos, lair ? new Color(0.7f, 0.3f, 0.25f) : new Color(0.55f, 0.65f, 1f), name == "hub" ? 10f : 6f, lair ? 26f : 22f);
                l.transform.SetParent(lights, true);
            }

            new GameObject("HuntGame").AddComponent<HuntGame>();

            // Lighting: dark cave, no sky, thick fog.
            RenderSettings.skybox = null;
            RenderSettings.ambientMode = AmbientMode.Flat;
            RenderSettings.ambientLight = new Color(0.03f, 0.032f, 0.045f);
            RenderSettings.fog = true;
            RenderSettings.fogMode = FogMode.Exponential;
            RenderSettings.fogDensity = 0.045f;
            RenderSettings.fogColor = new Color(0.012f, 0.014f, 0.022f);
            RenderSettings.defaultReflectionMode = DefaultReflectionMode.Custom;
            Lightmapping.bakedGI = false;
            Lightmapping.realtimeGI = false;

            // Navigation for the Hollow, baked from the cave's colliders.
            var navGo = new GameObject("Navigation");
            var surface = navGo.AddComponent<NavMeshSurface>();
            surface.collectObjects = CollectObjects.All;
            surface.useGeometry = NavMeshCollectGeometry.PhysicsColliders;
            surface.layerMask = Layers.WorldMask;
            surface.BuildNavMesh();
            string navPath = SceneDir + "/CaveHunt_NavMesh.asset";
            AssetDatabase.DeleteAsset(navPath);
            AssetDatabase.CreateAsset(surface.navMeshData, navPath);

            EditorSceneManager.SaveScene(scene, ScenePath);
            Debug.Log($"[ApeBelow] CaveHunt built: {layout.ore.Length} glowstones, {layout.props.Length} props, navmesh {(surface.navMeshData ? "ok" : "MISSING")}");
        }

        static void AddSceneToBuild()
        {
            var scenes = new List<EditorBuildSettingsScene>(EditorBuildSettings.scenes);
            if (!scenes.Exists(s => s.path == ScenePath)) scenes.Insert(0, new EditorBuildSettingsScene(ScenePath, true));
            EditorBuildSettings.scenes = scenes.ToArray();
        }
    }
}
