using System;
using System.Collections.Generic;
using System.IO;
using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;

namespace ChemistryLab.Desktop.Editor
{
    public static class ModernLabArtIntegration
    {
        private const string Art = "Assets/ChemistryLab/Art/ModernLab/";
        private const string ResourcesRoot = "Assets/ChemistryLab/Resources/Art/";

        private static readonly string[] ExpectedModules =
        {
            "Workbench", "StarterTray", "Hood", "StorageLeft", "StorageRight",
            "Sink", "RoomDetail", "CeilingFixture", "PreparationTray", "BenchTools",
            "ReagentBottle", "ReactionFlask", "Hotplate", "GasWashTrain", "PpeLocker", "EmergencyShower",
            "AnalysisStation", "ReagentRack", "TestTubeRack", "ChemistArmLeft", "ChemistArmRight"
        };

        [MenuItem("Chemistry Lab/Desktop/Integrate Modern Lab Art")]
        public static void Integrate()
        {
            Directory.CreateDirectory(ResourcesRoot);
            AssetDatabase.Refresh();
            var importer = (ModelImporter)AssetImporter.GetAtPath(Art + "ModernLabKit.fbx");
            if (importer == null)
            {
                throw new InvalidOperationException("Generate ModernLabKit.fbx in Blender first.");
            }

            importer.globalScale = 1f;
            importer.useFileScale = true;
            importer.importCameras = false;
            importer.importLights = false;
            importer.addCollider = false;
            importer.importAnimation = false;
            importer.generateSecondaryUV = true;
            importer.meshCompression = ModelImporterMeshCompression.Off;
            importer.isReadable = false;
            importer.importNormals = ModelImporterNormals.Import;
            importer.importTangents = ModelImporterTangents.CalculateMikk;
            importer.SaveAndReimport();

            var model = AssetDatabase.LoadAssetAtPath<GameObject>(Art + "ModernLabKit.fbx");
            var palette = BuildPalette();

            // Shared runtime materials for vessels, particles, and HDR post-processing
            var particleShader = AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabParticle.shader");
            SaveMaterial("ReactionParticle", particleShader, Color.white);

            var liquidShader = AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabLiquid.shader");
            var liquid = SaveMaterial("Liquid", liquidShader, new Color(0.74f, 0.89f, 0.93f, 0.62f));
            liquid.SetFloat("_Glossiness", 0.84f);
            liquid.SetFloat("_MeniscusBoost", 0.44f);
            liquid.SetFloat("_Subsurface", 0.36f);
            EditorUtility.SetDirty(liquid);

            var precipitateShader = AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabPrecipitate.shader");
            SaveMaterial("Precipitate", precipitateShader, Color.white);
            var solid = SaveMaterial("ReactionSolid", precipitateShader, Color.white);
            solid.SetFloat("_ZWrite", 1f);
            solid.SetOverrideTag("RenderType", "Opaque");
            solid.renderQueue = (int)RenderQueue.Geometry + 3;
            EditorUtility.SetDirty(solid);
            SaveMaterial("GasPlume", AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabGasPlume.shader"), Color.white);

            var postShader = AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabPostProcess.shader");
            SaveMaterial("PostProcess", postShader, Color.white);

            foreach (Transform child in model.transform)
            {
                // FBX carries a -90 degree axis conversion. Keep it on a visual child;
                // a metre-scale identity root is required for Unity liquid/label children.
                var instance = new GameObject(child.name);
                var visual = UnityEngine.Object.Instantiate(child.gameObject, instance.transform, false);
                visual.name = "Blender visual";
                foreach (var renderer in instance.GetComponentsInChildren<MeshRenderer>())
                {
                    var key = renderer.name.Substring(renderer.name.LastIndexOf('_') + 1);
                    if (!palette.TryGetValue(key, out var material))
                    {
                        throw new InvalidOperationException("Unmapped Blender material: " + renderer.name);
                    }

                    renderer.sharedMaterial = material;
                    var noShadow = key == "Glass" || key == "Amber" || key == "ScrubberLiquid"
                        || key == "Window" || key == "Diffuser" || key == "HeatGlow"
                        || key == "StatusGlow" || key == "AnalysisScreen"
                        || key == "HoodPanel" || key == "HotplateScreen" || key == "ExitSign";
                    renderer.shadowCastingMode = noShadow ? ShadowCastingMode.Off : ShadowCastingMode.On;
                    renderer.receiveShadows = !noShadow;
                }

                PrefabUtility.SaveAsPrefabAsset(instance, ResourcesRoot + child.name + ".prefab");
                UnityEngine.Object.DestroyImmediate(instance);
            }

            AssetDatabase.SaveAssets();
            Debug.Log("MODERN_LAB_UNITY_INTEGRATION_PASS modules=" + model.transform.childCount);
        }

        public static void ValidateAssetsOrThrow()
        {
            foreach (var name in ExpectedModules)
            {
                var prefab = AssetDatabase.LoadAssetAtPath<GameObject>(ResourcesRoot + name + ".prefab");
                if (prefab == null || prefab.transform.localScale != Vector3.one
                    || Quaternion.Angle(prefab.transform.localRotation, Quaternion.identity) > 0.01f)
                {
                    throw new InvalidOperationException("Invalid metre/axis art root: " + name);
                }

                if (prefab.GetComponentsInChildren<Collider>().Length > 0)
                {
                    throw new InvalidOperationException("Decorative art must not intercept interactions: " + name);
                }

                foreach (var renderer in prefab.GetComponentsInChildren<MeshRenderer>())
                {
                    if (renderer.sharedMaterial == null || renderer.sharedMaterial.shader == null)
                    {
                        throw new InvalidOperationException("Missing runtime material: " + name);
                    }
                }
            }

            var bottle = AssetDatabase.LoadAssetAtPath<GameObject>(ResourcesRoot + "ReagentBottle.prefab");
            var bounds = new Bounds();
            var first = true;
            foreach (var renderer in bottle.GetComponentsInChildren<Renderer>())
            {
                if (first)
                {
                    bounds = renderer.bounds;
                    first = false;
                }
                else
                {
                    bounds.Encapsulate(renderer.bounds);
                }
            }

            if (bounds.size.y < 0.18f || bounds.size.y > 0.34f)
            {
                throw new InvalidOperationException("Bottle scale out of contract: " + bounds.size);
            }

            ValidateShader("Glass", "ChemistryLab/ReadableGlass", 1);
            ValidateShader("Liquid", "ChemistryLab/ChemicalLiquid", 1);
            ValidateShader("Precipitate", "ChemistryLab/Precipitate", 1);
            ValidateShader("ReactionSolid", "ChemistryLab/Precipitate", 1);
            ValidateShader("ReactionParticle", "ChemistryLab/ReactionParticle", 1);
            ValidateShader("GasPlume", "ChemistryLab/GasPlume", 1);
            ValidateShader("PostProcess", "ChemistryLab/PostProcess", 6);
            ValidateShader("Studio/WindowGlazing", "ChemistryLab/WindowGlazing", 1);
            ValidateShader("Studio/WorldInk", "ChemistryLab/WorldInk", 1);
            foreach (var image in new[] { "PaintedWall", "PaperStock", "SlateBoard", "WindowDaylight" })
            {
                var path = ResourcesRoot + "Studio/" + image + ".png";
                var texture = AssetDatabase.LoadAssetAtPath<Texture2D>(path);
                var importer = AssetImporter.GetAtPath(path) as TextureImporter;
                if (texture == null || importer == null || !importer.sRGBTexture || texture.width < 512)
                    throw new InvalidOperationException("Missing or invalid photographic surface: " + image);
            }

            Debug.Log("MODERN_LAB_ASSET_VALIDATION_PASS modules=" + ExpectedModules.Length + " bottleMetres=" + bounds.size);
        }

        private static void ValidateShader(string materialName, string shaderName, int passes)
        {
            var material = AssetDatabase.LoadAssetAtPath<Material>(ResourcesRoot + materialName + ".mat");
            if (material == null || material.shader == null || material.shader.name != shaderName)
                throw new InvalidOperationException("Missing runtime shader on " + materialName + ": " + shaderName);
            if (ShaderUtil.ShaderHasError(material.shader) || material.shader.passCount != passes)
                throw new InvalidOperationException("Invalid shader or pass count on " + materialName + ": " + shaderName);
        }

        private static Dictionary<string, Material> BuildPalette()
        {
            var palette = new Dictionary<string, Material>();

            // Architectural PBR surfaces (calibrated for Linear Color Space + ACES Filmic)
            Make(palette, "Ivory", new Color(0.81f, 0.805f, 0.785f), 0f, 0.26f, "Paint", false, 0.18f);
            Make(palette, "Teal", new Color(0.06f, 0.31f, 0.34f), 0.08f, 0.44f);
            Make(palette, "Steel", new Color(0.84f, 0.86f, 0.88f), 0.88f, 0.66f, "Steel", true, 0.28f);
            Make(palette, "DarkSteel", new Color(0.16f, 0.19f, 0.22f), 0.76f, 0.50f);
            Make(palette, "Chrome", new Color(0.92f, 0.94f, 0.96f), 0.96f, 0.88f);
            Make(palette, "Copper", new Color(0.82f, 0.48f, 0.27f), 0.92f, 0.76f);
            Make(palette, "Worktop", new Color(0.095f, 0.11f, 0.122f), 0.06f, 0.48f, "Worktop", true, 0.22f);
            Make(palette, "Rubber", new Color(0.07f, 0.08f, 0.09f), 0f, 0.20f);
            Make(palette, "Tile", new Color(0.68f, 0.70f, 0.69f), 0.04f, 0.56f, "Floor", true, 0.48f);
            Make(palette, "Ceramic", new Color(0.86f, 0.87f, 0.85f), 0f, 0.62f);
            Make(palette, "Label", new Color(0.92f, 0.91f, 0.87f), 0f, 0.20f);

            // Safety / laboratory colour accents & apparel
            Make(palette, "SafetyGreen", new Color(0.10f, 0.56f, 0.33f), 0.10f, 0.56f);
            Make(palette, "SafetyYellow", new Color(0.90f, 0.68f, 0.10f), 0.06f, 0.50f);
            Make(palette, "SafetyBlue", new Color(0.12f, 0.46f, 0.78f), 0.10f, 0.58f);
            Make(palette, "SafetyRed", new Color(0.82f, 0.16f, 0.14f), 0.10f, 0.55f);
            Make(palette, "Coat", new Color(0.92f, 0.93f, 0.91f), 0f, 0.16f);
            Make(palette, "Glove", LabTheme.Glove, 0f, 0.29f);

            // Physical borosilicate & amber glass
            var glassShader = AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabGlass.shader");
            var clearGlass = SaveMaterial("Glass", glassShader, new Color(0.86f, 0.96f, 0.98f, 0.05f));
            clearGlass.SetColor("_EdgeTint", new Color(0.64f, 0.90f, 0.92f, 1f));
            clearGlass.SetFloat("_EdgeOpacity", 0.54f);
            clearGlass.SetFloat("_SpecPower", 220f);
            clearGlass.SetFloat("_ReflectionBoost", 0.72f);
            EditorUtility.SetDirty(clearGlass);
            palette.Add("Glass", clearGlass);

            var amberGlass = SaveMaterial("Amber", glassShader, new Color(0.56f, 0.25f, 0.06f, 0.24f));
            amberGlass.SetColor("_EdgeTint", new Color(0.78f, 0.38f, 0.08f, 1f));
            amberGlass.SetFloat("_EdgeOpacity", 0.64f);
            amberGlass.SetFloat("_SpecPower", 180f);
            amberGlass.SetFloat("_ReflectionBoost", 0.65f);
            EditorUtility.SetDirty(amberGlass);
            palette.Add("Amber", amberGlass);

            // Emerald scrubbing liquid inside gas wash train
            var liquidShader = AssetDatabase.LoadAssetAtPath<Shader>(Art + "LabLiquid.shader");
            var scrubber = SaveMaterial("ScrubberLiquid", liquidShader, new Color(0.14f, 0.74f, 0.56f, 0.62f));
            scrubber.SetFloat("_Glossiness", 0.85f);
            scrubber.SetFloat("_MeniscusBoost", 0.45f);
            scrubber.SetFloat("_Subsurface", 0.42f);
            EditorUtility.SetDirty(scrubber);
            palette.Add("ScrubberLiquid", scrubber);

            // HDR emissive light fixtures, LEDs, windows & instrument screens
            MakeEmissive(palette, "Diffuser", new Color(0.98f, 0.99f, 1f), new Color(1.55f, 1.58f, 1.66f), null);
            MakeEmissive(palette, "HeatGlow", new Color(1f, 0.38f, 0.10f), new Color(2.15f, 0.56f, 0.12f), null);
            MakeEmissive(palette, "StatusGlow", new Color(0.16f, 0.92f, 0.56f), new Color(0.24f, 1.65f, 0.92f), null);
            MakeEmissive(palette, "Window", Color.white, new Color(1.05f, 1.12f, 1.22f), "SkyWindow_Albedo.png");
            MakeEmissive(palette, "AnalysisScreen", Color.white, new Color(1.18f, 1.22f, 1.26f), "AnalysisScreen_Albedo.png");
            MakeEmissive(palette, "HoodPanel", Color.white, new Color(1.15f, 1.22f, 1.20f), "HoodPanel_Albedo.png");
            MakeEmissive(palette, "HotplateScreen", Color.white, new Color(1.30f, 1.18f, 1.12f), "HotplateScreen_Albedo.png");
            MakeEmissive(palette, "ExitSign", Color.white, new Color(1.10f, 1.42f, 1.18f), "ExitSign_Albedo.png");

            return palette;
        }

        private static void Make(
            Dictionary<string, Material> palette,
            string name,
            Color colour,
            float metallic,
            float smoothness,
            string texture = null,
            bool hasMetallicMap = false,
            float bumpScale = 0.25f)
        {
            var material = SaveMaterial(name, Shader.Find("Standard"), colour);
            material.enableInstancing = true;
            material.SetFloat("_Metallic", metallic);
            material.SetFloat("_Glossiness", smoothness);
            material.SetFloat("_GlossMapScale", 1f);
            if (texture != null)
            {
                ConfigureTexture(texture + "_Albedo.png", false, true);
                ConfigureTexture(texture + "_Normal.png", true, false);
                material.mainTexture = AssetDatabase.LoadAssetAtPath<Texture2D>(Art + texture + "_Albedo.png");
                material.SetTexture("_BumpMap", AssetDatabase.LoadAssetAtPath<Texture2D>(Art + texture + "_Normal.png"));
                material.SetFloat("_BumpScale", bumpScale);
                material.EnableKeyword("_NORMALMAP");
                if (hasMetallicMap)
                {
                    ConfigureTexture(texture + "_Metallic.png", false, false);
                    material.SetTexture("_MetallicGlossMap", AssetDatabase.LoadAssetAtPath<Texture2D>(Art + texture + "_Metallic.png"));
                    material.EnableKeyword("_METALLICGLOSSMAP");
                }
            }

            EditorUtility.SetDirty(material);
            palette.Add(name, material);
        }

        private static void MakeEmissive(
            Dictionary<string, Material> palette,
            string name,
            Color colour,
            Color emission,
            string textureFile)
        {
            var material = SaveMaterial(name, Shader.Find("Standard"), colour);
            material.enableInstancing = true;
            material.SetFloat("_Metallic", 0f);
            material.SetFloat("_Glossiness", textureFile != null ? 0.65f : 0.35f);
            if (!string.IsNullOrEmpty(textureFile))
            {
                ConfigureTexture(textureFile, false, true);
                var tex = AssetDatabase.LoadAssetAtPath<Texture2D>(Art + textureFile);
                material.mainTexture = tex;
                material.SetTexture("_EmissionMap", tex);
            }

            material.EnableKeyword("_EMISSION");
            material.SetColor("_EmissionColor", emission);
            EditorUtility.SetDirty(material);
            palette.Add(name, material);
        }

        private static Material SaveMaterial(string name, Shader shader, Color colour)
        {
            if (shader == null)
            {
                throw new InvalidOperationException("Missing art shader: " + name);
            }

            var path = ResourcesRoot + name + ".mat";
            var material = AssetDatabase.LoadAssetAtPath<Material>(path);
            if (material == null)
            {
                material = new Material(shader);
                AssetDatabase.CreateAsset(material, path);
            }

            material.shader = shader;
            material.color = colour;
            EditorUtility.SetDirty(material);
            return material;
        }

        private static void ConfigureTexture(string name, bool normal, bool srgb)
        {
            var importer = (TextureImporter)AssetImporter.GetAtPath(Art + name);
            if (importer == null)
            {
                throw new InvalidOperationException("Missing generated texture: " + Art + name);
            }

            importer.textureType = normal ? TextureImporterType.NormalMap : TextureImporterType.Default;
            importer.sRGBTexture = !normal && srgb;
            importer.mipmapEnabled = true;
            importer.maxTextureSize = 1024;
            importer.anisoLevel = 8;
            importer.textureCompression = TextureImporterCompression.CompressedHQ;
            importer.SaveAndReimport();
        }
    }
}
