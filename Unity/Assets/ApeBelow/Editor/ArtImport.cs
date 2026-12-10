using UnityEditor;
using UnityEngine;

namespace ApeBelow.EditorTools
{
    /// <summary>
    /// Import rules for our generated art (Assets/ApeBelow/Art/Generated). Those meshes were made for
    /// Unreal (X forward, Z up); this turns them to Unity's axes (Z forward, Y up) so they behave like any
    /// other Unity model. Your own models anywhere else import normally.
    /// </summary>
    public class ArtImport : AssetPostprocessor
    {
        const string Root = "Assets/ApeBelow/Art/Generated/";

        bool Ours => assetPath.Replace('\\', '/').StartsWith(Root);

        void OnPreprocessModel()
        {
            if (!Ours) return;
            var mi = (ModelImporter)assetImporter;
            mi.materialImportMode = ModelImporterMaterialImportMode.None;
            mi.animationType = ModelImporterAnimationType.None;
            mi.importAnimation = false;
            mi.importCameras = false;
            mi.importLights = false;
            mi.importBlendShapes = false;
            mi.importNormals = ModelImporterNormals.Import;
            mi.bakeAxisConversion = false;
            mi.useFileScale = true;
            mi.globalScale = 1f;
            mi.addCollider = false;
            mi.isReadable = false;
            mi.meshCompression = ModelImporterMeshCompression.Off;
            mi.indexFormat = ModelImporterIndexFormat.Auto;
        }

        void OnPostprocessModel(GameObject root)
        {
            if (!Ours) return;
            // Bake every mesh into the root's space, then Unreal axes -> Unity axes: Unreal (X, Y, Z) = Unity (Z, X, Y).
            // Blender FBX arrives as (-bx, by, bz) under a -90 X root rotation; rotating its world result by +90 about Y
            // gives (-by, bz, bx), i.e. Unreal X (Blender X) becomes Unity forward.
            Matrix4x4 fix = Matrix4x4.Rotate(Quaternion.Euler(0f, 90f, 0f));
            var filters = root.GetComponentsInChildren<MeshFilter>(true);
            var matrices = new Matrix4x4[filters.Length];
            for (int i = 0; i < filters.Length; i++) matrices[i] = fix * filters[i].transform.localToWorldMatrix;
            for (int i = 0; i < filters.Length; i++)
            {
                var mesh = filters[i].sharedMesh;
                if (!mesh) continue;
                var m = matrices[i];
                var v = mesh.vertices;
                var n = mesh.normals;
                var t = mesh.tangents;
                for (int k = 0; k < v.Length; k++) v[k] = m.MultiplyPoint3x4(v[k]);
                for (int k = 0; k < n.Length; k++) n[k] = m.MultiplyVector(n[k]).normalized;
                for (int k = 0; k < t.Length; k++)
                {
                    Vector3 d = m.MultiplyVector(new Vector3(t[k].x, t[k].y, t[k].z)).normalized;
                    t[k] = new Vector4(d.x, d.y, d.z, t[k].w);
                }
                mesh.vertices = v;
                if (n.Length > 0) mesh.normals = n;
                if (t.Length > 0) mesh.tangents = t;
                mesh.RecalculateBounds();
            }
            foreach (var tr in root.GetComponentsInChildren<Transform>(true))
            {
                tr.localPosition = Vector3.zero;
                tr.localRotation = Quaternion.identity;
                tr.localScale = Vector3.one;
            }
        }

        void OnPreprocessAudio()
        {
            if (!Ours) return;
            var ai = (AudioImporter)assetImporter;
            ai.forceToMono = true;
            var s = ai.defaultSampleSettings;
            s.loadType = AudioClipLoadType.DecompressOnLoad;
            s.compressionFormat = AudioCompressionFormat.Vorbis;
            s.quality = 0.7f;
            ai.defaultSampleSettings = s;
        }
    }
}
