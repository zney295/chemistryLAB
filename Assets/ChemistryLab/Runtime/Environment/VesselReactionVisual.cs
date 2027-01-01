using System;
using System.Collections.Generic;
using Unity.Profiling;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    /// <summary>Owns the display clock, materials, geometry and bounded particle pools for one flask.</summary>
    internal sealed class VesselReactionVisual : IDisposable
    {
        private const int FragmentCapacity = 30;
        internal const int SedimentCapacity = 3;
        private static readonly ProfilerMarker UpdateMarker = new ProfilerMarker("ChemistryLab.VesselReactionVisual.Tick");
        private static readonly int ColorId = Shader.PropertyToID("_Color");
        private static readonly int AbsorbanceId = Shader.PropertyToID("_Absorbance");
        private static readonly int BeforeColor = Shader.PropertyToID("_BeforePourColor");
        private static readonly int BeforeAbsorbance = Shader.PropertyToID("_BeforePourAbsorbance");
        private static readonly int SecondaryColor = Shader.PropertyToID("_SecondaryColor");
        private static readonly int SecondaryAbsorbance = Shader.PropertyToID("_SecondaryAbsorbance");
        private static readonly int LiquidBounds = Shader.PropertyToID("_LiquidBounds");
        private static readonly int MixProgress = Shader.PropertyToID("_MixProgress");
        private static readonly int Turbidity = Shader.PropertyToID("_Turbidity");
        private static readonly int SedimentGradient = Shader.PropertyToID("_SedimentGradient");
        private static readonly int SedimentTint = Shader.PropertyToID("_SedimentTint");
        private static readonly int SurfaceTint = Shader.PropertyToID("_SurfaceTint");
        private static readonly int SurfaceOxidation = Shader.PropertyToID("_SurfaceOxidation");
        private static readonly int Viscosity = Shader.PropertyToID("_Viscosity");
        private static readonly int Meniscus = Shader.PropertyToID("_MeniscusBoost");
        private static readonly int Foam = Shader.PropertyToID("_EffervescenceFoam");
        private static readonly int Motion = Shader.PropertyToID("_Motion");
        private static readonly int PourImpact = Shader.PropertyToID("_PourImpact");
        private static readonly int VisualTime = Shader.PropertyToID("_VisualTime");
        private static readonly int Convection = Shader.PropertyToID("_Convection");
        private static readonly int Morphology = Shader.PropertyToID("_Morphology");
        private static readonly int Opacity = Shader.PropertyToID("_Opacity");
        private static readonly int Metallic = Shader.PropertyToID("_Metallic");
        private static readonly int Gloss = Shader.PropertyToID("_Glossiness");
        private static readonly int CoatingColor = Shader.PropertyToID("_CoatingColor");
        private static readonly int CoatingCoverage = Shader.PropertyToID("_CoatingCoverage");
        private static readonly int CoatingGloss = Shader.PropertyToID("_CoatingGloss");
        private static readonly int OxidationColor = Shader.PropertyToID("_OxidationColor");
        private static readonly int Oxidation = Shader.PropertyToID("_Oxidation");
        private static readonly int SilverMirror = Shader.PropertyToID("_SilverMirror");
        private static readonly int LayerFraction = Shader.PropertyToID("_OrganicLayerFraction");
        private static readonly int LayerColor = Shader.PropertyToID("_OrganicLayerColor");
        private static readonly int LayerAbsorbance = Shader.PropertyToID("_OrganicLayerAbsorbance");
        private static readonly int Condensation = Shader.PropertyToID("_Condensation");
        private static readonly int SolutionSurfaceWorldY = Shader.PropertyToID("_SolutionSurfaceWorldY");
        private static readonly int NeckWorldY = Shader.PropertyToID("_NeckWorldY");

        private sealed class Fragment
        {
            public MeshFilter Filter;
            public MeshRenderer Renderer;
            public MaterialPropertyBlock Properties;
            public Vector3 Size, Position;
            public SolidReactantState State;
        }

        private readonly VesselContentsGeometry geometry = new VesselContentsGeometry();
        private readonly MeshRenderer liquid;
        private readonly MeshRenderer[] sediment = new MeshRenderer[SedimentCapacity];
        private readonly Material liquidMaterial;
        private readonly Material sedimentMaterial, solidMaterial;
        private readonly Fragment[] fragments = new Fragment[FragmentCapacity];
        private readonly BubbleSource[] sources = new BubbleSource[FragmentCapacity];
        private readonly MaterialPropertyBlock[] sedimentProperties = new MaterialPropertyBlock[SedimentCapacity];
        private readonly MaterialPropertyBlock glassProperties = new MaterialPropertyBlock();
        private readonly float[] suspension = new float[SedimentCapacity];
        private readonly VesselReactionParticles particles;
        private readonly Light glow;
        private readonly bool inHood;
        private Renderer[] flaskRenderers = Array.Empty<Renderer>();
        private ReactionOutcome outcome;
        private ReactionVisualProfile profile;
        private float initialLayer, finalLayer;
        private float elapsed, duration, mixDuration, showUntil, impact;
        private int sampleCount, fragmentCount;
        private bool previousReduced;

        public Transform Root { get; }
        public float Elapsed => elapsed;
        public int BubbleCount => particles.BubbleCount;
        public int GrainCount => particles.GrainCount;
        public int CloudCount => particles.CloudCount;
        public void SetPaused(bool paused) => particles.SetPaused(paused);

        public void ApplySafetyAgitation(LabWarningStage stage, bool reduced)
        {
            if (profile == null) return;
            var strength = stage == LabWarningStage.Critical ? .86f : stage == LabWarningStage.Warning ? .44f : 0f;
            liquidMaterial.SetFloat(Foam, reduced ? strength * .16f : strength);
            liquidMaterial.SetFloat(Motion, reduced ? 0f : strength);
        }

        public VesselReactionVisual(Transform root, bool inHood)
        {
            Root = root;
            this.inHood = inHood;
            liquidMaterial = new Material(Resources.Load<Material>("Art/Liquid")) { name = "Vessel solution" };
            sedimentMaterial = Resources.Load<Material>("Art/Precipitate");
            solidMaterial = Resources.Load<Material>("Art/ReactionSolid");
            liquid = CreateMesh("Vessel Contents", Root, geometry.Liquid, liquidMaterial, out _);
            liquid.enabled = false;
            var solids = new GameObject("Solid Reactants").transform;
            solids.SetParent(root, false);
            for (var i = 0; i < fragments.Length; i++)
            {
                var renderer = CreateMesh("Reagent Fragment", solids, geometry.Fragment, solidMaterial, out var filter);
                renderer.enabled = false;
                fragments[i] = new Fragment { Renderer = renderer, Filter = filter, Properties = new MaterialPropertyBlock() };
            }
            for (var i = 0; i < sediment.Length; i++)
            {
                sediment[i] = CreateMesh(i == 0 ? "Settled Precipitate" : "Secondary Sediment",
                    Root, geometry.Sediment, sedimentMaterial, out _);
                sediment[i].gameObject.SetActive(false);
                sedimentProperties[i] = new MaterialPropertyBlock();
            }
            particles = new VesselReactionParticles(Root, geometry);
            var light = new GameObject("Vessel Reaction Glow");
            light.transform.SetParent(root, false);
            light.transform.localPosition = new Vector3(0f, .13f, 0f);
            glow = light.AddComponent<Light>();
            glow.type = LightType.Point;
            glow.range = .66f;
            glow.intensity = 0f;
            glow.shadows = LightShadows.None;
        }

        public void BindGlass()
        {
            var glass = Root.Find("Authored ReactionFlask");
            if (glass == null) glass = Root.Find("Erlenmeyer Reaction Flask");
            if (glass == null) return;
            var condensable = new List<Renderer>();
            foreach (var renderer in glass.GetComponentsInChildren<Renderer>())
            {
                var material = renderer.sharedMaterial;
                if (material != null && material.HasProperty(Condensation)) condensable.Add(renderer);
            }
            flaskRenderers = condensable.ToArray();
        }

        public void SetOutcome(ReactionOutcome next, int additions, float pourImpact = 0f)
        {
            if (ReferenceEquals(next, outcome) && sampleCount == additions) return;
            var poured = additions > sampleCount && additions > 1;
            sampleCount = additions;
            outcome = next;
            profile = additions > 0 ? next?.VisualProfile : null;
            particles.Clear();
            liquid.enabled = profile != null;
            elapsed = 0f;
            impact = pourImpact;
            if (profile == null)
            {
                for (var i = 0; i < fragments.Length; i++) fragments[i].Renderer.enabled = false;
                for (var i = 0; i < sediment.Length; i++) sediment[i].gameObject.SetActive(false);
                fragmentCount = 0;
                glow.intensity = 0f;
                UpdateGlass(0f);
                return;
            }
            geometry.SetVolume((float)next.VolumeLitres);
            // Convert volume fractions to heights once, respecting flask taper.
            initialLayer = geometry.LayerHeightFraction(profile.StartLayerFraction);
            finalLayer = geometry.LayerHeightFraction(profile.EndLayerFraction);
            duration = next.Status == ReactionStatus.Reaction ? Mathf.Max(.75f, next.EstimatedCompletionSeconds) : 0f;
            mixDuration = poured ? ReactionVisualProfile.MixingSeconds : 0f;
            showUntil = Mathf.Max(duration + 8f, mixDuration, 4f);
            for (var i = 0; i < profile.Precipitates.Count && i < sediment.Length; i++)
                showUntil = Mathf.Max(showUntil, SettlingTime(profile.Precipitates[i]) + duration * .45f + 5f);
            PrepareSolids();
            PrepareSediment();
            var solution = profile.Solution;
            liquidMaterial.SetColor(BeforeColor, solution.BeforePourColor);
            liquidMaterial.SetColor(SecondaryColor, solution.SecondaryColor);
            liquidMaterial.SetVector(BeforeAbsorbance, solution.BeforePourAbsorbance);
            liquidMaterial.SetVector(SecondaryAbsorbance, solution.SecondaryAbsorbance);
            liquidMaterial.SetVector(LiquidBounds, new Vector4(VesselContentsGeometry.Bottom, geometry.Surface,
                VesselContentsGeometry.RadiusAt(geometry.Surface), VesselContentsGeometry.RadiusAt(VesselContentsGeometry.Bottom)));
            liquidMaterial.SetFloat(Viscosity, solution.Viscosity);
            liquidMaterial.SetFloat(Meniscus, solution.RefractiveHighlight * .68f);
            Advance(0f, LabAccessibility.ReducedMotion, false);
        }

        public void Tick(float dt, bool reduced, bool fanOn)
        {
            if (profile == null || dt <= 0f) return;
            if (elapsed >= showUntil && previousReduced == reduced && particles.CloudCount == 0
                && particles.BubbleCount == 0 && particles.GrainCount == 0) return;
            using (UpdateMarker.Auto())
            {
                elapsed += dt;
                Advance(dt, reduced, inHood && fanOn);
            }
        }

        private void Advance(float dt, bool reduced, bool extraction)
        {
            previousReduced = reduced;
            var progress = duration > 0f ? Mathf.Clamp01(elapsed / duration) : 1f;
            var presented = reduced ? 1f : progress;
            var activity = duration > 0f
                ? Mathf.Min(1f, .28f + elapsed * 3.3f) * Mathf.Clamp01((1f - progress) * 4f)
                : 0f;
            var warmth = (duration > 0f ? Mathf.Lerp(.72f, 1f, Mathf.Clamp01(elapsed * .8f)) : 1f)
                * (1f - Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(duration + .7f, showUntil, elapsed)));
            var cloud = UpdateSediment(presented, reduced, out var bottomGradient, out var cloudTint);
            var solidSources = UpdateSolids(presented);
            UpdateSolution(presented, activity, warmth, cloud, bottomGradient, cloudTint, reduced);
            UpdateGlass(profile.Thermal.Condensation * warmth * (reduced ? .48f : 1f),
                profile.SilverMirror ? Mathf.SmoothStep(0f, 1f, presented) : 0f);
            glow.intensity = profile.Thermal.Glow * warmth * (reduced ? .20f : .75f);
            glow.color = new Color(1f, .87f, .69f);
            particles.Tick(profile, sources, solidSources, suspension, activity, warmth, elapsed, dt, reduced, extraction);
        }

        private void UpdateSolution(float progress, float activity, float warmth, float cloud,
            float gradient, Color cloudTint, bool reduced)
        {
            var solution = profile.Solution;
            var blend = Mathf.SmoothStep(0f, 1f, progress);
            liquidMaterial.color = Color.Lerp(solution.StartColor, solution.EndColor, blend);
            liquidMaterial.SetVector(AbsorbanceId, Vector3.Lerp(solution.StartAbsorbance, solution.Absorbance, blend));
            var mixing = reduced || mixDuration <= 0f ? 1f : Mathf.Clamp01(elapsed / mixDuration);
            liquidMaterial.SetFloat(MixProgress, mixing);
            liquidMaterial.SetFloat(LayerFraction, Mathf.Lerp(initialLayer, finalLayer, blend)
                * Mathf.SmoothStep(0f, 1f, mixing));
            liquidMaterial.SetColor(LayerColor, Color.Lerp(profile.StartLayer.Color, profile.EndLayer.Color, blend));
            liquidMaterial.SetVector(LayerAbsorbance, Vector3.Lerp(profile.StartLayer.Absorbance, profile.EndLayer.Absorbance, blend));
            var residual = Mathf.Lerp(solution.Turbidity * .24f, solution.ResidualTurbidity, blend);
            liquidMaterial.SetFloat(Turbidity, Mathf.Clamp01(cloud + residual));
            liquidMaterial.SetFloat(SedimentGradient, gradient);
            liquidMaterial.SetColor(SedimentTint, cloudTint);
            liquidMaterial.SetFloat(Gloss, Mathf.Lerp(.84f, .51f, cloud));
            liquidMaterial.SetFloat(Foam, profile.Gas.Foam * activity * (reduced ? .18f : 1f));
            liquidMaterial.SetFloat(Convection, profile.Thermal.Convection * warmth);
            liquidMaterial.SetFloat(Motion, reduced ? 0f : Mathf.Clamp01(activity + warmth * profile.Thermal.Convection));
            liquidMaterial.SetFloat(VisualTime, reduced ? 0f : elapsed);
            if (reduced) impact = 0f;
            liquidMaterial.SetFloat(PourImpact, impact * (1f - Mathf.SmoothStep(0f, 1f,
                Mathf.InverseLerp(.42f, 1.32f, elapsed))));
        }

        private float UpdateSediment(float progress, bool reduced, out float gradient, out Color tint)
        {
            var cloud = 0f;
            gradient = 0f;
            tint = Color.white;
            var dominant = 0f;
            var surfaceOxidation = 0f;
            var oxidizedTint = Color.white;
            var count = Mathf.Min(sediment.Length, profile.Precipitates.Count);
            for (var i = 0; i < count; i++)
            {
                var deposit = profile.Precipitates[i];
                var formation = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(progress * 2.8f + .055f));
                var settled = reduced ? 1f : Mathf.SmoothStep(0f, 1f,
                    Mathf.InverseLerp(.10f, SettlingTime(deposit) + duration * .35f, elapsed));
                var dissolution = deposit.Redissolution * (reduced ? 1f : Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(.41f, 1f, progress)));
                var visible = formation * (1f - dissolution);
                var suspended = visible * (1f - settled);
                suspension[i] = reduced ? 0f : suspended * (.22f + deposit.Turbidity);
                var crystalline = deposit.Morphology == PrecipitateMorphology.CrystallineSparkle;
                var cloudiness = suspended * deposit.Turbidity * (crystalline ? .19f : .72f);
                var oxidationAge = Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(1.2f, 12f, elapsed));
                var oxide = deposit.Compound.SurfaceOxidation * oxidationAge;
                if (cloudiness > dominant)
                {
                    dominant = cloudiness;
                    tint = deposit.Color;
                    oxidizedTint = deposit.Compound.SurfaceOxidationColor;
                    surfaceOxidation = oxide;
                }
                cloud += cloudiness;
                gradient = Mathf.Max(gradient, settled * visible);
                var height = Mathf.Min(deposit.LayerThickness, (geometry.Surface - VesselContentsGeometry.Bottom) * .65f)
                    * visible * settled;
                var layer = sediment[i];
                layer.gameObject.SetActive(height > .00009f);
                if (!layer.gameObject.activeSelf) continue;
                var scale = count == 1 ? 1f : .45f;
                layer.transform.localScale = new Vector3(scale, height, scale);
                var exposure = Mathf.Clamp01(height * 1.4f / (geometry.Surface - VesselContentsGeometry.Bottom));
                sedimentProperties[i].SetFloat(Oxidation, oxide * exposure);
                layer.SetPropertyBlock(sedimentProperties[i]);
            }
            liquidMaterial.SetFloat(SurfaceOxidation, surfaceOxidation);
            liquidMaterial.SetColor(SurfaceTint, oxidizedTint);
            return Mathf.Clamp01(cloud);
        }

        private float SettlingTime(PrecipitateVisualState deposit)
        {
            return Mathf.Clamp((geometry.Surface - VesselContentsGeometry.Bottom) / deposit.SettlingSpeed, 1.4f, 23f);
        }

        private void PrepareSediment()
        {
            var count = Mathf.Min(sediment.Length, profile.Precipitates.Count);
            for (var i = 0; i < sediment.Length; i++)
            {
                var renderer = sediment[i];
                renderer.gameObject.SetActive(false);
                suspension[i] = 0f;
                if (i >= count) continue;
                var deposit = profile.Precipitates[i];
                var gel = deposit.Morphology == PrecipitateMorphology.Gelatinous;
                var crystal = deposit.Morphology == PrecipitateMorphology.CrystallineSparkle;
                renderer.sharedMaterial = gel ? sedimentMaterial : solidMaterial;
                var properties = sedimentProperties[i];
                SetMaterial(properties, deposit.Compound);
                properties.SetFloat(Opacity, gel ? .67f : 1f);
                properties.SetFloat(Gloss, crystal ? .77f : gel ? .51f : .17f);
                var angle = 2f * Mathf.PI * i / count;
                renderer.transform.localPosition = new Vector3(count > 1 ? .019f * Mathf.Cos(angle) : 0f,
                    VesselContentsGeometry.Bottom + .00065f, count > 1 ? .019f * Mathf.Sin(angle) : 0f);
                renderer.SetPropertyBlock(properties);
            }
        }

        private void PrepareSolids()
        {
            fragmentCount = 0;
            foreach (var state in profile.Solids)
            {
                var form = state.Compound.SolidForm;
                var iron = state.Compound.Formula == "Fe";
                var count = form == ChemicalModelKind.Metal ? 1 + Mathf.Min(3, Mathf.FloorToInt(state.Grams / 8f))
                    : 6 + Mathf.Min(8, Mathf.FloorToInt(state.Grams));
                for (var i = 0; i < count && fragmentCount < fragments.Length; i++)
                {
                    var fragmentIndex = fragmentCount++;
                    var fragment = fragments[fragmentIndex];
                    fragment.State = state;
                    fragment.Filter.sharedMesh = iron ? geometry.Nail : geometry.Fragment;
                    var size = Mathf.Lerp(.53f, 1.25f, Mathf.Sqrt(Mathf.Clamp01(state.Grams / 7f)));
                    var variation = i == 0 ? 1f : .48f + (fragmentIndex % 5) * .122f;
                    var shape = iron ? new Vector3(.040f, .0065f, .0075f)
                        : form == ChemicalModelKind.Metal ? new Vector3(.027f, .0055f, .017f)
                        : new Vector3(.009f, .0065f, .007f);
                    if (form != ChemicalModelKind.Metal)
                    {
                        shape.z *= .74f + .12f * (i % 5);
                        shape.y *= .8f + .1f * (i % 4);
                    }
                    fragment.Size = shape * (size * variation);
                    var angle = fragmentIndex * 2.3999632f + .90f;
                    var maxDistance = VesselContentsGeometry.RadiusAt(VesselContentsGeometry.Bottom)
                        - .5f * Mathf.Max(fragment.Size.x, fragment.Size.z) - .002f;
                    var distance = Mathf.Min(maxDistance, fragmentIndex == 0 ? .008f : .015f + (fragmentIndex % 5) * .003f);
                    fragment.Position = new Vector3(Mathf.Cos(angle) * distance, 0f, Mathf.Sin(angle) * distance);
                    fragment.Renderer.transform.localRotation = Quaternion.Euler(0f, 25f + fragmentIndex * 57f, 0f);
                    SetMaterial(fragment.Properties, state.Compound);
                    if (state.Coating != null)
                    {
                        fragment.Properties.SetColor(CoatingColor, state.Coating.SolidColor);
                        fragment.Properties.SetFloat(CoatingGloss, state.Coating.Smoothness);
                    }
                }
            }
            for (var i = fragmentCount; i < fragments.Length; i++) fragments[i].Renderer.enabled = false;
        }

        private int UpdateSolids(float progress)
        {
            var n = 0;
            for (var i = 0; i < fragmentCount; i++)
            {
                var fragment = fragments[i];
                var state = fragment.State;
                var scale = Mathf.Pow(Mathf.Lerp(1f, state.RemainingFraction, progress), 1f / 3f);
                var coverage = 0f;
                if (state.Coating != null)
                {
                    var volumeRatio = state.CoatingGrams * state.Compound.DensityKgM3
                        / Mathf.Max(.0001f, state.Grams * state.Coating.DensityKgM3);
                    var shell = Mathf.Pow(Mathf.Clamp01(volumeRatio * progress), 1f / 3f) * .91f;
                    scale = Mathf.Max(scale, shell);
                    coverage = Mathf.Clamp01(Mathf.Sqrt(progress) * Mathf.Lerp(.24f, 1.17f, Mathf.Clamp01(volumeRatio * 2.7f)));
                    if (state.RemainingFraction <= .001f) coverage = Mathf.Max(coverage, progress);
                }
                var visible = scale > .06f;
                fragment.Renderer.enabled = visible;
                if (!visible) continue;
                var size = fragment.Size * scale;
                var position = fragment.Position;
                position.y = VesselContentsGeometry.Bottom + .00012f + size.y * .45f;
                fragment.Renderer.transform.localPosition = position;
                fragment.Renderer.transform.localScale = size;
                fragment.Properties.SetFloat(CoatingCoverage, coverage);
                fragment.Renderer.SetPropertyBlock(fragment.Properties);
                if (state.Nucleates && position.y < geometry.Surface - .0009f)
                {
                    position.y = Mathf.Min(position.y + size.y * .38f, geometry.Surface - .0008f);
                    sources[n++] = new BubbleSource(position, size.x * .32f);
                }
            }
            return n;
        }

        private void UpdateGlass(float condensation, float silver = 0f)
        {
            glassProperties.SetFloat(SilverMirror, silver);
            glassProperties.SetFloat(Condensation, condensation);
            glassProperties.SetFloat(SolutionSurfaceWorldY, Root.position.y + geometry.Surface);
            glassProperties.SetFloat(NeckWorldY, Root.position.y + VesselContentsGeometry.Mouth - .015f);
            foreach (var renderer in flaskRenderers)
                renderer.SetPropertyBlock(glassProperties);
        }

        private static void SetMaterial(MaterialPropertyBlock properties, ChemicalOpticalProfile compound)
        {
            properties.SetColor(ColorId, compound.SolidColor);
            properties.SetFloat(Morphology, (float)compound.Morphology);
            properties.SetFloat(Metallic, compound.Metallic);
            properties.SetFloat(Gloss, compound.Smoothness);
            properties.SetFloat(CoatingCoverage, 0f);
            properties.SetColor(OxidationColor, compound.SurfaceOxidationColor);
            properties.SetFloat(Oxidation, 0f);
        }

        private static MeshRenderer CreateMesh(string name, Transform parent, Mesh mesh, Material material, out MeshFilter filter)
        {
            var child = new GameObject(name);
            child.transform.SetParent(parent, false);
            filter = child.AddComponent<MeshFilter>();
            filter.sharedMesh = mesh;
            var renderer = child.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = material;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;
            return renderer;
        }

        public void Dispose()
        {
            particles.Dispose();
            geometry.Dispose();
            Object.Destroy(liquidMaterial);
        }
    }
}
