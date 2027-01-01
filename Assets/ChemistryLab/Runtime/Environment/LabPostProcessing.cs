using System;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    /// <summary>
    /// Built-in pipeline HDR post-processing stack: depth-normals contact SSAO,
    /// multi-mip Kawase bloom, ACES filmic tone mapping, and architectural lab grading.
    /// Zero per-frame heap allocations and zero external package dependencies.
    /// </summary>
    [DisallowMultipleComponent]
    [RequireComponent(typeof(Camera))]
    public sealed class LabPostProcessing : MonoBehaviour
    {
        private static readonly int BloomTexId = Shader.PropertyToID("_BloomTex");
        private static readonly int AoTexId = Shader.PropertyToID("_AoTex");
        private static readonly int BlurDirId = Shader.PropertyToID("_BlurDir");
        private static readonly int ExposureId = Shader.PropertyToID("_Exposure");
        private static readonly int BloomThresholdId = Shader.PropertyToID("_BloomThreshold");
        private static readonly int BloomSoftKneeId = Shader.PropertyToID("_BloomSoftKnee");
        private static readonly int BloomIntensityId = Shader.PropertyToID("_BloomIntensity");
        private static readonly int AoStrengthId = Shader.PropertyToID("_AoStrength");
        private static readonly int AoRadiusId = Shader.PropertyToID("_AoRadius");
        private static readonly int SaturationId = Shader.PropertyToID("_Saturation");
        private static readonly int ContrastId = Shader.PropertyToID("_Contrast");
        private static readonly int VignetteId = Shader.PropertyToID("_Vignette");
        private static readonly int ViewScaleId = Shader.PropertyToID("_ViewScale");

        private const float StepDownThresholdMs = 17.8f;
        private const float StepDownHoldSeconds = 1.5f;
        private const float StepUpThresholdMs = 13.0f;
        private const float StepUpHoldSeconds = 3.0f;
        private const float CappedRecoveryBaseSeconds = 15.0f;
        private const float CappedRecoveryMaxSeconds = 120.0f;
        private const float SmoothTauSeconds = 0.25f;

        /// <summary>
        /// Suspends the adaptive 60 FPS governor during deterministic profiling or captures.
        /// </summary>
        public static bool GovernorSuspended { get; set; }

        /// <summary>
        /// Scale applied to the SSAO and bloom buffers. The camera and HUD stay at native resolution.
        /// </summary>
        public static float ActiveRenderedScale { get; private set; } = 1.0f;
        internal int RenderedFrames { get; private set; }

        private Material material;
        private Camera attachedCamera;
        private RenderTextureFormat hdrFormat;
        private bool skipGovernorForCli;
        private float smoothedDeltaMs = 16.67f;
        private float overBudgetSeconds;
        private float underBudgetSeconds;
        private float stableAtCapSeconds;
        private float cappedRecoveryWait = CappedRecoveryBaseSeconds;
        private bool wasUnfocused;

        private void Awake()
        {
            attachedCamera = GetComponent<Camera>();
            hdrFormat = SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.DefaultHDR)
                ? RenderTextureFormat.DefaultHDR
                : RenderTextureFormat.ARGBHalf;

            skipGovernorForCli = HasCliFlag("-profileLab")
                || HasCliFlag("-captureTest")
                || HasCliFlag("-smokeTest");

            if (attachedCamera != null)
            {
                attachedCamera.allowHDR = true;
                SyncDepthMode();
            }

            var template = Resources.Load<Material>("Art/PostProcess");
            if (template != null && template.shader != null && template.shader.isSupported)
            {
                material = new Material(template) { hideFlags = HideFlags.HideAndDontSave };
            }
            else
            {
                var shader = Shader.Find("ChemistryLab/PostProcess");
                if (shader != null && shader.isSupported)
                {
                    material = new Material(shader) { hideFlags = HideFlags.HideAndDontSave };
                }
            }
        }

        private void Update()
        {
            if (GovernorSuspended || skipGovernorForCli || !LabGraphicsSettings.Adaptive60Enabled
                || Time.timeScale <= 0f)
            {
                return;
            }

            if (!Application.isFocused)
            {
                wasUnfocused = true;
                overBudgetSeconds = 0f;
                return;
            }

            var rawDt = Time.unscaledDeltaTime;
            if (wasUnfocused || rawDt > 0.25f)
            {
                // Ignore alt-tab / resume spikes so one hitch does not permanently downgrade quality.
                wasUnfocused = false;
                overBudgetSeconds = 0f;
                return;
            }

            var dt = Mathf.Clamp(rawDt, 0.0001f, 0.1f);
            var dtMs = dt * 1000f;
            var alpha = 1f - Mathf.Exp(-dt / SmoothTauSeconds);
            smoothedDeltaMs = Mathf.Lerp(smoothedDeltaMs, dtMs, alpha);

            if (smoothedDeltaMs > StepDownThresholdMs)
            {
                underBudgetSeconds = 0f;
                stableAtCapSeconds = 0f;
                overBudgetSeconds += dt;
                if (overBudgetSeconds >= StepDownHoldSeconds)
                {
                    overBudgetSeconds = 0f;
                    if (StepDownQuality())
                    {
                        cappedRecoveryWait = Mathf.Min(CappedRecoveryMaxSeconds, cappedRecoveryWait * 2f);
                    }
                }
            }
            else if (smoothedDeltaMs < StepUpThresholdMs)
            {
                overBudgetSeconds = 0f;
                stableAtCapSeconds = 0f;
                underBudgetSeconds += dt;
                if (underBudgetSeconds >= StepUpHoldSeconds)
                {
                    underBudgetSeconds = 0f;
                    cappedRecoveryWait = CappedRecoveryBaseSeconds;
                    StepUpQuality();
                }
            }
            else
            {
                overBudgetSeconds = Mathf.Max(0f, overBudgetSeconds - dt * 0.5f);
                underBudgetSeconds = Mathf.Max(0f, underBudgetSeconds - dt * 0.5f);

                // Under a 60 Hz VSync or 60 FPS cap, frame delta cannot dip below ~16.67 ms.
                // Periodically probe one step back up after sustained stable frames.
                var downgraded = LabGraphicsSettings.ShadowReduction > 0
                    || LabGraphicsSettings.BloomTempDisabled
                    || LabGraphicsSettings.EffectiveRenderScale < LabGraphicsSettings.RenderScale - 0.005f;
                if (downgraded && smoothedDeltaMs <= 17.0f)
                {
                    stableAtCapSeconds += dt;
                    if (stableAtCapSeconds >= cappedRecoveryWait)
                    {
                        stableAtCapSeconds = 0f;
                        StepUpQuality();
                    }
                }
                else
                {
                    stableAtCapSeconds = 0f;
                }
            }
        }

        private void OnDisable()
        {
            ActiveRenderedScale = 1.0f;
        }

        private void OnDestroy()
        {
            ActiveRenderedScale = 1.0f;
            if (material != null)
            {
                Destroy(material);
                material = null;
            }
        }

        private void OnRenderImage(RenderTexture source, RenderTexture destination)
        {
            if (material == null || source == null || attachedCamera == null)
            {
                ActiveRenderedScale = 1.0f;
                Graphics.Blit(source, destination);
                return;
            }

            SyncDepthMode();

            RenderedFrames++;
            var reduced = LabAccessibility.ReducedMotion;
            var ssaoEnabled = LabGraphicsSettings.SsaoEnabled;
            var bloomMips = LabGraphicsSettings.BloomTempDisabled ? 0 : LabGraphicsSettings.BloomMipLevels;
            // Sample the HDR camera directly. Scaling a copy of the entire image first
            // added a blit, softened labels and lost the source's MSAA orientation.
            ActiveRenderedScale = ssaoEnabled || bloomMips > 0 ? LabGraphicsSettings.EffectiveRenderScale : 1f;

            // UV-to-view scale stays in metres across zoom and ultrawide captures.
            var heightAtUnitDepth = 2f * Mathf.Tan(attachedCamera.fieldOfView * 0.5f * Mathf.Deg2Rad);
            material.SetVector(ViewScaleId, new Vector4(heightAtUnitDepth * attachedCamera.aspect,
                heightAtUnitDepth, 0f, 0f));
            material.SetFloat(ExposureId, 0.96f);
            material.SetFloat(BloomThresholdId, 1.15f);
            material.SetFloat(BloomSoftKneeId, 0.45f);
            material.SetFloat(BloomIntensityId, bloomMips > 0 ? (reduced ? 0.055f : 0.12f) : 0f);
            material.SetFloat(AoStrengthId, ssaoEnabled ? 0.92f : 0f);
            material.SetFloat(AoRadiusId, 0.16f);
            material.SetFloat(SaturationId, 1.055f);
            material.SetFloat(ContrastId, 1.01f);
            material.SetFloat(VignetteId, reduced ? 0.04f : 0.10f);

            // Fast path: PerformanceIGpu or both SSAO and Bloom disabled -> zero temporary RTs
            if (!ssaoEnabled && bloomMips <= 0)
            {
                material.SetTexture(AoTexId, Texture2D.whiteTexture);
                material.SetTexture(BloomTexId, Texture2D.blackTexture);
                Graphics.Blit(source, destination, material, 5);
                return;
            }

            var width = Mathf.RoundToInt(source.width * ActiveRenderedScale);
            var height = Mathf.RoundToInt(source.height * ActiveRenderedScale);
            var halfW = Mathf.Max(1, width / 2);
            var halfH = Mathf.Max(1, height / 2);

            RenderTexture aoRaw = null;
            RenderTexture aoTmp = null;
            RenderTexture bloom1 = null;
            RenderTexture bloom2 = null;
            RenderTexture bloom3 = null;
            try
            {
                // 1. Half-resolution contact SSAO + separable bilateral blur (HighQuality only)
                if (ssaoEnabled)
                {
                    aoRaw = RenderTexture.GetTemporary(halfW, halfH, 0, RenderTextureFormat.RHalf);
                    aoTmp = RenderTexture.GetTemporary(halfW, halfH, 0, RenderTextureFormat.RHalf);
                    aoRaw.filterMode = FilterMode.Bilinear;
                    aoTmp.filterMode = FilterMode.Bilinear;

                    Graphics.Blit(source, aoRaw, material, 0);
                    material.SetVector(BlurDirId, new Vector4(1f, 0f, 0f, 0f));
                    Graphics.Blit(aoRaw, aoTmp, material, 1);
                    material.SetVector(BlurDirId, new Vector4(0f, 1f, 0f, 0f));
                    Graphics.Blit(aoTmp, aoRaw, material, 1);
                    material.SetTexture(AoTexId, aoRaw);
                }
                else
                {
                    material.SetTexture(AoTexId, Texture2D.whiteTexture);
                }

                // 2. Multi-mip soft HDR bloom (0, 2, or 3 mip levels)
                if (bloomMips >= 2)
                {
                    var qtrW = Mathf.Max(1, width / 4);
                    var qtrH = Mathf.Max(1, height / 4);
                    bloom1 = RenderTexture.GetTemporary(halfW, halfH, 0, hdrFormat);
                    bloom2 = RenderTexture.GetTemporary(qtrW, qtrH, 0, hdrFormat);
                    bloom1.filterMode = FilterMode.Bilinear;
                    bloom2.filterMode = FilterMode.Bilinear;

                    Graphics.Blit(source, bloom1, material, 2); // Prefilter
                    Graphics.Blit(bloom1, bloom2, material, 3); // Downsample 1/4

                    if (bloomMips >= 3)
                    {
                        var eighthW = Mathf.Max(1, width / 8);
                        var eighthH = Mathf.Max(1, height / 8);
                        bloom3 = RenderTexture.GetTemporary(eighthW, eighthH, 0, hdrFormat);
                        bloom3.filterMode = FilterMode.Bilinear;
                        Graphics.Blit(bloom2, bloom3, material, 3); // Downsample 1/8
                        Graphics.Blit(bloom3, bloom2, material, 4); // Additive tent upsample -> 1/4
                    }

                    Graphics.Blit(bloom2, bloom1, material, 4); // Additive tent upsample -> 1/2
                    material.SetTexture(BloomTexId, bloom1);
                }
                else
                {
                    material.SetTexture(BloomTexId, Texture2D.blackTexture);
                }

                // 3. Final composite (AO + HDR Bloom + ACES Filmic + Lab Color Grading)
                Graphics.Blit(source, destination, material, 5);
            }
            finally
            {
                if (bloom3 != null) RenderTexture.ReleaseTemporary(bloom3);
                if (bloom2 != null) RenderTexture.ReleaseTemporary(bloom2);
                if (bloom1 != null) RenderTexture.ReleaseTemporary(bloom1);
                if (aoTmp != null) RenderTexture.ReleaseTemporary(aoTmp);
                if (aoRaw != null) RenderTexture.ReleaseTemporary(aoRaw);
            }
        }

        private void SyncDepthMode()
        {
            if (attachedCamera == null)
            {
                return;
            }

            var wantDepthNormals = LabGraphicsSettings.SsaoEnabled;
            var current = attachedCamera.depthTextureMode | DepthTextureMode.Depth;
            var hasDepthNormals = (current & DepthTextureMode.DepthNormals) != 0;
            if (wantDepthNormals && !hasDepthNormals)
            {
                current |= DepthTextureMode.DepthNormals;
            }
            else if (!wantDepthNormals && hasDepthNormals)
            {
                current &= ~DepthTextureMode.DepthNormals;
            }

            if (attachedCamera.depthTextureMode != current)
            {
                attachedCamera.depthTextureMode = current;
            }
        }

        private bool StepDownQuality()
        {
            if (LabGraphicsSettings.EffectivePreset == LabGraphicsPreset.PerformanceIGpu)
            {
                // Neither SSAO nor bloom is present. Preserve the warning and reaction effects.
                if (LabGraphicsSettings.ShadowReduction >= 2) return false;
                LabGraphicsSettings.SetPerformanceShadows(LabGraphicsSettings.ShadowReduction + 1);
                return true;
            }
            if (!LabGraphicsSettings.SsaoEnabled && LabGraphicsSettings.BloomTempDisabled)
            {
                return false;
            }

            var currentScale = LabGraphicsSettings.EffectiveRenderScale;
            if (currentScale > 0.92f)
            {
                LabGraphicsSettings.EffectiveRenderScale = LabGraphicsSettings.MidRenderScale;
                return true;
            }
            if (!LabGraphicsSettings.BloomTempDisabled && LabGraphicsSettings.BloomMipLevels > 0)
            {
                LabGraphicsSettings.BloomTempDisabled = true;
                return true;
            }
            if (currentScale > 0.80f)
            {
                LabGraphicsSettings.EffectiveRenderScale = LabGraphicsSettings.MinRenderScale;
                return true;
            }
            return false;
        }

        private void StepUpQuality()
        {
            if (LabGraphicsSettings.EffectivePreset == LabGraphicsPreset.PerformanceIGpu)
            {
                if (LabGraphicsSettings.ShadowReduction > 0)
                    LabGraphicsSettings.SetPerformanceShadows(LabGraphicsSettings.ShadowReduction - 1);
                return;
            }
            var targetMax = LabGraphicsSettings.RenderScale;
            var currentScale = LabGraphicsSettings.EffectiveRenderScale;
            if (currentScale < 0.80f && currentScale < targetMax - 0.005f)
            {
                LabGraphicsSettings.EffectiveRenderScale = Mathf.Min(LabGraphicsSettings.MidRenderScale, targetMax);
                return;
            }
            if (LabGraphicsSettings.BloomTempDisabled)
            {
                LabGraphicsSettings.BloomTempDisabled = false;
                return;
            }
            if (currentScale >= targetMax - 0.005f)
            {
                return;
            }

            LabGraphicsSettings.EffectiveRenderScale = targetMax;
        }

        private static bool HasCliFlag(string flag)
        {
            var args = Environment.GetCommandLineArgs();
            for (var i = 0; i < args.Length; i++)
            {
                if (string.Equals(args[i], flag, StringComparison.OrdinalIgnoreCase))
                {
                    return true;
                }
            }

            return false;
        }
    }
}
