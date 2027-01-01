using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

namespace ChemistryLab.Desktop
{
    /// <summary>
    /// Installs high-detail authored Blender prefabs under runtime gameplay anchors
    /// while preserving all interaction colliders, raycasts, and chemistry simulation boundaries.
    /// </summary>
    public static class ModernLabArt
    {
        private static readonly string[] StaticAuthoredRoots =
        {
            "Authored RoomDetail",
            "Authored Workbench",
            "Authored Hood",
            "Authored StorageLeft",
            "Authored StorageRight",
            "Authored Sink",
            "Authored AnalysisStation",
            "Authored CeilingFixture",
            "Authored EmergencyShower",
            "Authored BenchTools"
        };

        private static Mesh curvedLabelMesh;

        public static void Install(Transform world)
        {
            if (world == null) return;

            // 1. Central Workbench + high-detail Starter Tray, Bench Tools, Test Tube Rack & Hotplate
            var workbench = world.Find("Central Workbench");
            Replace(workbench, "Workbench", Vector3.zero, "Bench Top", "Bench Leg");
            Replace(workbench, "StarterTray", new Vector3(0f, 1.01f, 0.78f), "Starter Chemical Tray");
            Attach(workbench, "BenchTools", Vector3.zero);
            if (workbench != null)
            {
                Replace(workbench.Find("Test Tube Rack"), "TestTubeRack", Vector3.zero,
                    "Rack Base", "Rack Upper Rail", "Rack Support");
                ReplaceAllChildrenExcept(workbench.Find("Original Hotplate Stirrer"), "Hotplate", Vector3.zero);
            }

            // 2. Fume Hood + high-detail Gas Wash Train + integrate Fan Switch onto pillar controller
            var hood = world.Find("Fume Hood");
            Replace(hood, "Hood", new Vector3(0f, 0f, -4.65f),
                "Hood Back", "Hood Header", "Hood Base", "Hood Sash", "Hood Left", "Hood Right");
            if (hood != null)
            {
                ReplaceAllChildrenExcept(hood.Find("Original Gas Wash Train"), "GasWashTrain", Vector3.zero,
                    "Gas Wash Focus");
                var fanSwitch = hood.Find("Fume Hood Fan Switch");
                if (fanSwitch != null)
                {
                    // Align fan switch collider & interactable cleanly onto the authored right-pillar digital controller
                    fanSwitch.localPosition = new Vector3(2.10f, 1.72f, -3.76f);
                    var fanRenderer = fanSwitch.GetComponent<Renderer>();
                    if (fanRenderer != null) fanRenderer.enabled = false;
                }
            }

            // 3. Storage Cabinets (Left & Right)
            Replace(world.Find("Storage Left"), "StorageLeft", Vector3.zero, "Cabinet Back", "Shelf ", "Cabinet End");
            Replace(world.Find("Storage Right"), "StorageRight", Vector3.zero, "Cabinet Back", "Shelf ", "Cabinet End");

            // 4. Analysis Bench (Microscope, UV-Vis Monitor, Analytical Balance, Reagent Rack)
            var analysis = world.Find("Analysis Bench");
            Replace(analysis, "AnalysisStation", new Vector3(5.35f, 0f, -2.5f),
                "Analysis Counter", "Microscope ", "Analysis Screen");
            if (analysis != null)
            {
                var screen = analysis.Find("Analysis Screen");
                if (screen != null) HideAllRenderers(screen);
                ReplaceAllChildrenExcept(analysis.Find("Original Reagent Bottle Rack"), "ReagentRack", Vector3.zero);
            }

            // 5. Sink Station (Gooseneck faucet, pegboard drying rack, soap pump)
            Replace(world.Find("Sink Station"), "Sink", new Vector3(5.25f, 0f, 3.35f),
                "Sink Counter", "Sink Basin", "Sink Tap");

            // 6. Safety Equipment (Emergency Shower & Eyewash + PPE Showcase Locker)
            var safety = world.Find("Safety Equipment");
            Replace(safety, "EmergencyShower", new Vector3(-5.25f, 0f, 4.95f),
                "Emergency Shower ", "Safety Sign");
            if (safety != null)
            {
                ReplaceAllChildrenExcept(safety.Find("Original PPE Suit Display"), "PpeLocker", Vector3.zero,
                    "PPE Focus Outline");
            }

            // 7. Room Architecture, Ceiling LED Fixtures, Porcelain Floor Tiling & Preparation Trays
            Replace(world, "RoomDetail", Vector3.zero, "Back Window ", "Wall Base Trim");
            var glazing = Resources.Load<Material>("Art/Studio/WindowGlazing");
            var windows = world.Find("Authored RoomDetail/Blender visual/RoomDetail_Window")?.GetComponent<Renderer>();
            if (glazing != null && windows != null) windows.sharedMaterial = glazing;
            var plaster = Resources.Load<Texture2D>("Art/Studio/PaintedWall");
            var paint = Resources.Load<Material>("Art/Ivory");

            var floor = world.Find("Floor");
            if (floor != null)
            {
                var floorRenderer = floor.GetComponent<Renderer>();
                if (floorRenderer != null && floorRenderer.material != null)
                {
                    // 14m x 12m floor with 2x2 porcelain tiles per UV unit -> crisp 0.50m architectural tiles
                    floorRenderer.material.mainTextureScale = new Vector2(7f, 6f);
                }
            }

            foreach (Transform child in world)
            {
                if (child.name == "Ceiling Panel")
                {
                    var renderer = child.GetComponent<Renderer>();
                    if (renderer != null) renderer.enabled = false;
                    Attach(world, "CeilingFixture", child.localPosition);
                }
                else if (child.name.EndsWith("Wall", StringComparison.Ordinal) || child.name == "Ceiling")
                {
                    // Allow broad architectural daylight key to illuminate interior cleanly
                    var renderer = child.GetComponent<Renderer>();
                    if (renderer != null) renderer.shadowCastingMode = ShadowCastingMode.Off;
                    if (renderer != null && plaster != null) ApplyPlaster(renderer, paint, plaster);
                }
                else if (child.name.StartsWith("Floor Grid", StringComparison.Ordinal))
                {
                    // Replaced by real PBR porcelain grout normal & smoothness map
                    var renderer = child.GetComponent<Renderer>();
                    if (renderer != null) renderer.enabled = false;
                }
            }

            foreach (var tray in world.GetComponentsInChildren<SamplePreparationInteractable>())
            {
                Replace(tray.transform, "PreparationTray", Vector3.zero, "Preparation Mat");
            }

            // Replace thick double-walled flask visuals with clean single-wall borosilicate Erlenmeyer
            foreach (var vessel in world.GetComponentsInChildren<VesselInteractable>())
            {
                var oldFlask = vessel.transform.Find("Erlenmeyer Reaction Flask");
                if (oldFlask != null) HideAllRenderers(oldFlask);
                var fallbackFlask = vessel.transform.Find("Reaction Flask Fallback");
                if (fallbackFlask != null) HideAllRenderers(fallbackFlask);
                Attach(vessel.transform, "ReactionFlask", Vector3.zero);
            }

            // 8. Architectural Laboratory Lighting & Dual HDR Reflection Probes
            InstallLightingAndReflections(world);
        }

        public static GameObject Attach(Transform anchor, string resource, Vector3 position)
        {
            var template = Resources.Load<GameObject>("Art/" + resource);
            if (template == null || anchor == null) return null;
            var instance = UnityEngine.Object.Instantiate(template, anchor, false);
            instance.name = "Authored " + resource;
            instance.transform.localPosition = position;
            return instance;
        }

        public static bool InstallChemistArm(Transform armAnchor, bool isLeft)
        {
            var authored = Attach(armAnchor, isLeft ? "ChemistArmLeft" : "ChemistArmRight", Vector3.zero);
            if (authored == null) return false;
            foreach (Transform child in armAnchor)
            {
                if (child == authored.transform) continue;
                if (child.name == "Lab Coat Sleeve" || child.name == "Nitrile Glove" || child.name == "Glove Thumb")
                {
                    var renderer = child.GetComponent<Renderer>();
                    if (renderer != null) renderer.enabled = false;
                }
            }
            return true;
        }

        public static bool ReplaceBottle(Transform anchor, ChemicalModelKind kind)
        {
            var authored = Attach(anchor, "ReagentBottle", Vector3.zero);
            if (authored == null) return false;
            var shell = Resources.Load<Material>("Art/" + (kind == ChemicalModelKind.Powder ? "Amber"
                : kind == ChemicalModelKind.Metal ? "Ivory" : "Glass"));
            foreach (var renderer in authored.GetComponentsInChildren<MeshRenderer>())
            {
                if (renderer.name.EndsWith("_Glass", StringComparison.Ordinal))
                {
                    renderer.sharedMaterial = shell;
                }
            }

            foreach (Transform child in anchor)
            {
                if (child.name == "Reagent Bottle Body" || child.name == "Reagent Bottle Shoulder"
                    || child.name == "Reagent Bottle Neck" || child.name == "Cap")
                {
                    var renderer = child.GetComponent<Renderer>();
                    if (renderer != null) renderer.enabled = false;
                }
            }
            return true;
        }

        /// <summary>
        /// Replaces a flat reagent bottle label plate with a curved cylindrical label hugging the 44.5 mm bottle.
        /// Local +Z of the curved mesh faces outward; pass the desired outward facing rotation.
        /// </summary>
        public static void ApplyCurvedLabelMesh(GameObject labelPlate, Quaternion outwardFacingRotation)
        {
            if (labelPlate == null) return;
            var filter = labelPlate.GetComponent<MeshFilter>();
            if (filter == null) return;
            filter.sharedMesh = GetCurvedLabelMesh();
            labelPlate.transform.localScale = Vector3.one;
            labelPlate.transform.localPosition = new Vector3(0f, 0.135f, 0f);
            labelPlate.transform.localRotation = outwardFacingRotation;
        }

        private static Mesh GetCurvedLabelMesh()
        {
            if (curvedLabelMesh != null) return curvedLabelMesh;

            const int segments = 18;
            const float radius = 0.0453f;
            const float halfHeight = 0.038f;
            const float halfArcRad = 0.88f; // ~100 degrees wrap

            var verts = new Vector3[(segments + 1) * 2];
            var normals = new Vector3[verts.Length];
            var uvs = new Vector2[verts.Length];
            var tris = new int[segments * 6];

            for (var i = 0; i <= segments; i++)
            {
                var u = (float)i / segments;
                var angle = Mathf.Lerp(-halfArcRad, halfArcRad, u);
                var sx = Mathf.Sin(angle);
                var cz = Mathf.Cos(angle);
                var n = new Vector3(sx, 0f, cz);
                var bot = i * 2;
                var top = bot + 1;

                verts[bot] = new Vector3(sx * radius, -halfHeight, cz * radius);
                verts[top] = new Vector3(sx * radius, halfHeight, cz * radius);
                normals[bot] = n;
                normals[top] = n;
                uvs[bot] = new Vector2(u, 0f);
                uvs[top] = new Vector2(u, 1f);

                if (i < segments)
                {
                    // Outward-facing (+Z) clockwise winding for Unity left-handed coordinates
                    var t = i * 6;
                    tris[t] = bot;
                    tris[t + 1] = bot + 2;
                    tris[t + 2] = top;
                    tris[t + 3] = bot + 2;
                    tris[t + 4] = top + 2;
                    tris[t + 5] = top;
                }
            }

            curvedLabelMesh = new Mesh { name = "Curved Reagent Bottle Label" };
            curvedLabelMesh.vertices = verts;
            curvedLabelMesh.normals = normals;
            curvedLabelMesh.uv = uvs;
            curvedLabelMesh.triangles = tris;
            curvedLabelMesh.RecalculateBounds();
            return curvedLabelMesh;
        }

        private static void InstallLightingAndReflections(Transform world)
        {
            var preset = LabGraphicsSettings.EffectivePreset;
            var mainProbeRes = preset == LabGraphicsPreset.HighQuality ? 512 : 256;
            var hoodProbeRes = preset == LabGraphicsPreset.PerformanceIGpu ? 128 : 256;

            // Balanced architectural laboratory lighting (Linear + ACES, zero blown highlights, clean Forward passes)
            var bench = TaskSpot(world, "Workbench task light", new Vector3(-.42f, 3.18f, .52f),
                Quaternion.Euler(90f, 0f, 0f), new Color(.94f, .985f, 1f), 1.62f, 6.8f, 108f, LightRenderMode.ForcePixel);
            bench.shadows = preset == LabGraphicsPreset.PerformanceIGpu ? LightShadows.Hard : LightShadows.Soft;
            bench.shadowStrength = .65f;
            bench.shadowBias = .025f;
            bench.shadowNormalBias = .18f;
            bench.shadowCustomResolution = preset == LabGraphicsPreset.HighQuality ? 1024 : 512;
            // Angled slightly downward toward the fume hood deck to avoid a hotspot on the white ceramic liner
            TaskSpot(world, "Hood task light", new Vector3(0f, 2.70f, -4.25f),
                Quaternion.Euler(74f, 180f, 0f), new Color(0.95f, 0.985f, 1f), 1.15f, 4.2f, 112f,
                preset == LabGraphicsPreset.PerformanceIGpu ? LightRenderMode.ForceVertex : LightRenderMode.ForcePixel);
            TaskSpot(world, "Daylight window bounce", new Vector3(0f, 2.45f, 4.4f),
                Quaternion.Euler(20f, 180f, 0f), new Color(0.91f, 0.95f, 1f), 0.89f, 10.5f, 122f, LightRenderMode.ForceVertex);
            TaskSpot(world, "Ceiling bounce", new Vector3(0f, 1.76f, 0.4f),
                Quaternion.Euler(-90f, 0f, 0f), new Color(0.99f, 0.97f, 0.93f), 0.40f, 7.9f, 152f, LightRenderMode.ForceVertex);
            TaskSpot(world, "Analysis bench light", new Vector3(5.05f, 3.18f, -2.5f),
                Quaternion.Euler(85f, 0f, 0f), new Color(1f, 0.96f, 0.90f), 1.15f, 5.4f, 108f, LightRenderMode.ForceVertex);
            TaskSpot(world, "Sink station light", new Vector3(4.9f, 3.18f, 3.2f),
                Quaternion.Euler(86f, 0f, 0f), new Color(0.96f, 0.98f, 1f), 1.05f, 5.2f, 108f, LightRenderMode.ForceVertex);
            TaskSpot(world, "Safety zone light", new Vector3(-5.0f, 3.18f, 4.2f),
                Quaternion.Euler(82f, 0f, 0f), new Color(0.96f, 0.99f, 0.96f), 1.00f, 5.4f, 110f, LightRenderMode.ForceVertex);

            // Capture two crisp HDR reflection probes after full room assembly
            CreateReflectionProbe(world, "Laboratory main HDR probe",
                new Vector3(0f, 1.85f, 0.2f), new Vector3(14.2f, 3.8f, 12.2f), mainProbeRes, 1.05f);
            CreateReflectionProbe(world, "Fume hood HDR probe",
                new Vector3(0f, 1.65f, -4.4f), new Vector3(5.0f, 2.6f, 3.0f), hoodProbeRes, 1.00f);
            ApplyGraphicsQuality(world);
        }

        public static void ApplyGraphicsQuality(Transform world)
        {
            if (world == null) return;
            var preset = LabGraphicsSettings.EffectivePreset;

            var benchTransform = world.Find("Workbench task light");
            if (benchTransform != null)
            {
                var bench = benchTransform.GetComponent<Light>();
                if (bench != null)
                {
                    bench.shadows = preset == LabGraphicsPreset.PerformanceIGpu
                        ? LightShadows.Hard
                        : LightShadows.Soft;
                    bench.shadowCustomResolution = preset == LabGraphicsPreset.HighQuality ? 1024 : 512;
                    bench.renderMode = LightRenderMode.ForcePixel;
                }
            }

            var hoodTransform = world.Find("Hood task light");
            if (hoodTransform != null)
            {
                var hoodLight = hoodTransform.GetComponent<Light>();
                if (hoodLight != null)
                {
                    hoodLight.renderMode = preset == LabGraphicsPreset.PerformanceIGpu
                        ? LightRenderMode.ForceVertex
                        : LightRenderMode.ForcePixel;
                }
            }

            var mainProbeRes = preset == LabGraphicsPreset.HighQuality ? 512 : 256;
            var hoodProbeRes = preset == LabGraphicsPreset.PerformanceIGpu ? 128 : 256;
            var mainIntensity = preset == LabGraphicsPreset.PerformanceIGpu ? 0.90f
                : preset == LabGraphicsPreset.Balanced ? 1.00f : 1.05f;
            var hoodIntensity = preset == LabGraphicsPreset.PerformanceIGpu ? 0.85f
                : preset == LabGraphicsPreset.Balanced ? 0.95f : 1.00f;

            UpdateProbe(world.Find("Laboratory main HDR probe"), mainProbeRes, mainIntensity);
            UpdateProbe(world.Find("Fume hood HDR probe"), hoodProbeRes, hoodIntensity);
        }

        private static void UpdateProbe(Transform probeTransform, int targetResolution, float intensity)
        {
            if (probeTransform == null) return;
            var probe = probeTransform.GetComponent<ReflectionProbe>();
            if (probe == null) return;

            // Always update resolution/intensity; on PerformanceIGpu only re-render once when resolution actually changes
            // so switching down from HighQuality frees 512->256 VRAM immediately without runtime per-frame updates.
            probe.refreshMode = ReflectionProbeRefreshMode.ViaScripting;
            probe.intensity = intensity;
            if (probe.resolution != targetResolution)
            {
                probe.resolution = targetResolution;
                probe.RenderProbe();
            }
        }

        /// <summary>
        /// Combines eligible static opaque architectural/furniture meshes under world
        /// using StaticBatchingUtility while leaving interactive, animated, and transparent parts untouched.
        /// </summary>
        public static void CombineStaticEnvironment(Transform world)
        {
            if (world == null) return;

            var candidates = new List<GameObject>(128);
            var seen = new HashSet<GameObject>();

            var allTransforms = world.GetComponentsInChildren<Transform>(true);
            for (var i = 0; i < allTransforms.Length; i++)
            {
                var node = allTransforms[i];
                if (node == null || node == world) continue;

                var isMatch = IsStaticAuthoredRoot(node.name);
                if (!isMatch && node.parent == world)
                {
                    isMatch = node.name == "Floor"
                        || node.name == "Ceiling"
                        || node.name.EndsWith("Wall", StringComparison.Ordinal);
                }

                if (!isMatch) continue;
                CollectStaticMeshObjects(node, world, candidates, seen);
            }

            if (candidates.Count >= 2)
            {
                for (var i = 0; i < candidates.Count; i++)
                {
                    candidates[i].isStatic = true;
                }
                StaticBatchingUtility.Combine(candidates.ToArray(), world.gameObject);
            }
        }

        private static bool IsStaticAuthoredRoot(string objectName)
        {
            for (var i = 0; i < StaticAuthoredRoots.Length; i++)
            {
                if (string.Equals(objectName, StaticAuthoredRoots[i], StringComparison.Ordinal))
                {
                    return true;
                }
            }

            return false;
        }

        private static void CollectStaticMeshObjects(
            Transform root,
            Transform world,
            List<GameObject> candidates,
            HashSet<GameObject> seen)
        {
            var filters = root.GetComponentsInChildren<MeshFilter>(false);
            for (var i = 0; i < filters.Length; i++)
            {
                var filter = filters[i];
                if (filter == null || filter.sharedMesh == null || !filter.sharedMesh.isReadable) continue;

                var go = filter.gameObject;
                if (!seen.Add(go)) continue;

                var meshRenderer = go.GetComponent<MeshRenderer>();
                if (meshRenderer == null || !meshRenderer.enabled || meshRenderer.HasPropertyBlock()) continue;

                var sharedMat = meshRenderer.sharedMaterial;
                if (sharedMat == null || sharedMat.renderQueue >= 2900) continue;

                if (go.GetComponent<Collider>() != null) continue;
                if (HasDynamicAncestor(go.transform, world)) continue;

                candidates.Add(go);
            }
        }

        private static bool HasDynamicAncestor(Transform node, Transform stopAt)
        {
            var current = node;
            while (current != null && current != stopAt)
            {
                if (current.GetComponent<LabInteractable>() != null
                    || current.GetComponent<VesselReactionVisual>() != null
                    || current.GetComponent<SamplePreparationInteractable>() != null
                    || current.GetComponent<ChemicalBottleInteractable>() != null)
                {
                    return true;
                }

                current = current.parent;
            }

            return false;
        }

        private static void ApplyPlaster(Renderer renderer, Material paint, Texture2D texture)
        {
            var size = renderer.transform.localScale;
            var isCeiling = renderer.name == "Ceiling";
            var horizontal = Mathf.Max(size.x, size.z);
            var vertical = isCeiling ? size.z : size.y;
            if (paint != null) renderer.sharedMaterial = paint;
            var properties = new MaterialPropertyBlock();
            properties.SetTexture("_MainTex", texture);
            properties.SetVector("_MainTex_ST", new Vector4(horizontal * 1.6f, vertical * 1.6f, 0f, 0f));
            properties.SetColor("_Color", isCeiling ? new Color(.97f, .96f, .93f) : new Color(.91f, .92f, .91f));
            properties.SetFloat("_Glossiness", .20f);
            properties.SetFloat("_BumpScale", .11f);
            renderer.SetPropertyBlock(properties);
        }

        private static void CreateReflectionProbe(
            Transform parent,
            string name,
            Vector3 position,
            Vector3 size,
            int resolution,
            float intensity)
        {
            var probeObject = new GameObject(name);
            probeObject.transform.SetParent(parent, false);
            probeObject.transform.position = position;
            var probe = probeObject.AddComponent<ReflectionProbe>();
            probe.mode = ReflectionProbeMode.Realtime;
            probe.refreshMode = ReflectionProbeRefreshMode.ViaScripting;
            probe.timeSlicingMode = ReflectionProbeTimeSlicingMode.AllFacesAtOnce;
            probe.resolution = resolution;
            probe.hdr = true;
            probe.intensity = intensity;
            probe.size = size;
            probe.boxProjection = true;
            probe.cullingMask = ~(1 << 5);
            probe.RenderProbe();
        }

        private static Light TaskSpot(
            Transform parent,
            string name,
            Vector3 position,
            Quaternion rotation,
            Color color,
            float intensity,
            float range,
            float spotAngle,
            LightRenderMode renderMode = LightRenderMode.ForcePixel)
        {
            var instance = new GameObject(name);
            instance.transform.SetParent(parent, false);
            instance.transform.position = position;
            instance.transform.rotation = rotation;
            var light = instance.AddComponent<Light>();
            light.type = LightType.Spot;
            light.spotAngle = spotAngle;
            light.color = color;
            light.intensity = intensity;
            light.range = range;
            light.shadows = LightShadows.None;
            light.renderMode = renderMode;
            return light;
        }

        private static void Replace(Transform anchor, string resource, Vector3 position, params string[] prefixes)
        {
            var authored = Attach(anchor, resource, position);
            if (authored == null) return;
            foreach (Transform child in anchor)
            {
                if (child == authored.transform) continue;
                foreach (var prefix in prefixes)
                {
                    if (child.name.StartsWith(prefix, StringComparison.Ordinal))
                    {
                        var renderer = child.GetComponent<Renderer>();
                        if (renderer != null) renderer.enabled = false;
                    }
                }
            }
        }

        private static void ReplaceAllChildrenExcept(
            Transform anchor,
            string resource,
            Vector3 position,
            params string[] keepExactNames)
        {
            if (anchor == null) return;
            var authored = Attach(anchor, resource, position);
            if (authored == null) return;
            foreach (Transform child in anchor)
            {
                if (child == authored.transform) continue;
                var keep = false;
                for (var i = 0; i < keepExactNames.Length; i++)
                {
                    if (string.Equals(child.name, keepExactNames[i], StringComparison.Ordinal))
                    {
                        keep = true;
                        break;
                    }
                }
                if (!keep)
                {
                    HideAllRenderers(child);
                }
            }
        }

        private static void HideAllRenderers(Transform root)
        {
            if (root == null) return;
            foreach (var renderer in root.GetComponentsInChildren<Renderer>(true))
            {
                renderer.enabled = false;
            }
        }

        public static Material MaterialFor(string key)
        {
            string name;
            switch (key)
            {
                case "Floor": name = "Tile"; break;
                case "Wall": case "WallSecondary": case "Ceiling": case "Bench": name = "Ivory"; break;
                case "BenchTop": name = "Worktop"; break;
                case "Steel": name = "Steel"; break;
                case "SteelDark": name = "DarkSteel"; break;
                case "CeilingLight": name = "Diffuser"; break;
                case "Coat": name = "Coat"; break;
                case "Glove": name = "Glove"; break;
                default: return null;
            }
            return Resources.Load<Material>("Art/" + name);
        }
    }
}
