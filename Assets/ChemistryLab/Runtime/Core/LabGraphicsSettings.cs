using System;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    public enum LabGraphicsPreset
    {
        Auto = 0,
        PerformanceIGpu = 1,
        Balanced = 2,
        HighQuality = 3
    }

    public enum LabFrameRateTarget
    {
        Fps60 = 0,
        Fps120 = 1,
        VSync = 2,
        Unlimited = 3
    }

    /// <summary>
    /// Persisted graphics quality presets, hardware detection, and frame-rate policy
    /// for Chemistry Lab 3D (Built-in Render Pipeline, Windows x64).
    /// </summary>
    public static class LabGraphicsSettings
    {
        private const string PresetKey = "chemistryLab.desktop.graphicsPreset";
        private const string FpsTargetKey = "chemistryLab.desktop.fpsTarget";
        private const string RenderScaleKey = "chemistryLab.desktop.renderScale";
        private const string Adaptive60Key = "chemistryLab.desktop.adaptive60";

        public const float MinRenderScale = 0.75f;
        public const float MidRenderScale = 0.85f;
        public const float MaxRenderScale = 1.0f;

        private static bool gpuDetected;
        private static bool isIntegratedGpu;
        private static LabGraphicsPreset recommendedPreset = LabGraphicsPreset.Balanced;

        private static bool hasReviewOverride;
        private static LabGraphicsPreset reviewOverridePreset;

        private static bool effectiveRenderScaleInitialized;
        private static float effectiveRenderScale = MaxRenderScale;

        public static bool BloomTempDisabled { get; set; }
        public static int ShadowReduction { get; private set; }

        public static LabGraphicsPreset SelectedPreset
        {
            get
            {
                var raw = PlayerPrefs.GetInt(PresetKey, (int)LabGraphicsPreset.Auto);
                return ClampPreset(raw);
            }
            set
            {
                var clamped = ClampPreset((int)value);
                hasReviewOverride = false;
                BloomTempDisabled = false;
                ShadowReduction = 0;
                PlayerPrefs.SetInt(PresetKey, (int)clamped);
                PlayerPrefs.Save();
                EffectiveRenderScale = RenderScale;
            }
        }

        public static LabGraphicsPreset EffectivePreset
        {
            get
            {
                if (hasReviewOverride)
                {
                    return reviewOverridePreset;
                }

                var selected = SelectedPreset;
                return selected == LabGraphicsPreset.Auto ? DetectRecommendedPreset() : selected;
            }
        }

        public static LabFrameRateTarget FrameRateTarget
        {
            get
            {
                var raw = PlayerPrefs.GetInt(FpsTargetKey, (int)LabFrameRateTarget.Fps60);
                return ClampFrameRateTarget(raw);
            }
            set
            {
                var clamped = ClampFrameRateTarget((int)value);
                PlayerPrefs.SetInt(FpsTargetKey, (int)clamped);
                PlayerPrefs.Save();
            }
        }

        public static float RenderScale
        {
            get
            {
                var raw = PlayerPrefs.GetFloat(RenderScaleKey, MaxRenderScale);
                if (float.IsNaN(raw) || float.IsInfinity(raw))
                {
                    return MaxRenderScale;
                }

                return Mathf.Clamp(raw, MinRenderScale, MaxRenderScale);
            }
            set
            {
                var clamped = SanitizeRenderScale(value);
                PlayerPrefs.SetFloat(RenderScaleKey, clamped);
                PlayerPrefs.Save();
                effectiveRenderScaleInitialized = true;
                effectiveRenderScale = clamped;
                BloomTempDisabled = false;
            }
        }

        public static float EffectiveRenderScale
        {
            get
            {
                if (!effectiveRenderScaleInitialized)
                {
                    effectiveRenderScale = RenderScale;
                    effectiveRenderScaleInitialized = true;
                }

                return Mathf.Clamp(effectiveRenderScale, MinRenderScale, RenderScale);
            }
            set
            {
                if (float.IsNaN(value) || float.IsInfinity(value))
                {
                    return;
                }

                effectiveRenderScaleInitialized = true;
                effectiveRenderScale = Mathf.Clamp(value, MinRenderScale, RenderScale);
            }
        }

        public static bool Adaptive60Enabled
        {
            get
            {
                var defaultValue = IsIntegratedGpuDetected ? 1 : 0;
                return PlayerPrefs.GetInt(Adaptive60Key, defaultValue) == 1;
            }
            set
            {
                PlayerPrefs.SetInt(Adaptive60Key, value ? 1 : 0);
                PlayerPrefs.Save();
                if (!value)
                {
                    BloomTempDisabled = false;
                    ShadowReduction = 0;
                    EffectiveRenderScale = RenderScale;
                }
            }
        }

        public static float ParticleBudgetScale
        {
            get
            {
                switch (EffectivePreset)
                {
                    case LabGraphicsPreset.PerformanceIGpu:
                        return 0.45f;
                    case LabGraphicsPreset.Balanced:
                        return 0.75f;
                    default:
                        return 1.0f;
                }
            }
        }

        public static bool SsaoEnabled
        {
            get { return EffectivePreset == LabGraphicsPreset.HighQuality; }
        }

        public static int BloomMipLevels
        {
            get
            {
                switch (EffectivePreset)
                {
                    case LabGraphicsPreset.PerformanceIGpu:
                        return 0;
                    case LabGraphicsPreset.Balanced:
                        return 2;
                    default:
                        return 3;
                }
            }
        }

        public static bool IsIntegratedGpuDetected
        {
            get
            {
                EnsureGpuDetected();
                return isIntegratedGpu;
            }
        }

        public static LabGraphicsPreset DetectRecommendedPreset()
        {
            EnsureGpuDetected();
            return recommendedPreset;
        }

        public static void SetEffectivePresetForReview(LabGraphicsPreset preset)
        {
            var resolved = preset == LabGraphicsPreset.Auto
                ? DetectRecommendedPreset()
                : ClampPreset((int)preset);
            if (resolved == LabGraphicsPreset.Auto)
            {
                resolved = DetectRecommendedPreset();
            }

            hasReviewOverride = true;
            reviewOverridePreset = resolved;
            BloomTempDisabled = false;
            ShadowReduction = 0;
            EffectiveRenderScale = RenderScale;
        }

        public static void ClearReviewOverride()
        {
            hasReviewOverride = false;
            BloomTempDisabled = false;
        }

        internal static void SetPerformanceShadows(int reduction)
        {
            ShadowReduction = Mathf.Clamp(reduction, 0, 2);
            QualitySettings.shadows = ShadowReduction == 2 ? ShadowQuality.Disable : ShadowQuality.HardOnly;
            QualitySettings.shadowDistance = ShadowReduction == 0 ? 12f : 6f;
        }

        public static void ApplyQuality(Camera mainCamera, Transform worldRoot, bool overrideFrameRate = false)
        {
            var preset = EffectivePreset;

            switch (preset)
            {
                case LabGraphicsPreset.PerformanceIGpu:
                    QualitySettings.antiAliasing = 0;
                    SetPerformanceShadows(ShadowReduction);
                    QualitySettings.shadowResolution = ShadowResolution.Low;
                    QualitySettings.shadowCascades = 0;
                    QualitySettings.pixelLightCount = 1;
                    QualitySettings.anisotropicFiltering = AnisotropicFiltering.Disable;
                    QualitySettings.lodBias = 0.7f;
                    break;

                case LabGraphicsPreset.Balanced:
                    QualitySettings.antiAliasing = 2;
                    QualitySettings.shadows = ShadowQuality.All;
                    QualitySettings.shadowResolution = ShadowResolution.Medium;
                    QualitySettings.shadowCascades = 2;
                    QualitySettings.shadowDistance = 16f;
                    QualitySettings.pixelLightCount = 2;
                    QualitySettings.anisotropicFiltering = AnisotropicFiltering.Enable;
                    QualitySettings.lodBias = 1.0f;
                    break;

                default:
                    QualitySettings.antiAliasing = 4;
                    QualitySettings.shadows = ShadowQuality.All;
                    QualitySettings.shadowResolution = ShadowResolution.High;
                    QualitySettings.shadowCascades = 2;
                    QualitySettings.shadowDistance = 22f;
                    QualitySettings.pixelLightCount = 4;
                    QualitySettings.anisotropicFiltering = AnisotropicFiltering.ForceEnable;
                    QualitySettings.lodBias = 1.2f;
                    break;
            }

            if (!overrideFrameRate)
            {
                ApplyFrameRatePolicy();
            }

            // Both probes refresh only via script. Keep rendering enabled until all
            // time slices of the one-shot captures have completed on every preset.
            QualitySettings.realtimeReflectionProbes = true;

            if (mainCamera != null)
            {
                var mode = mainCamera.depthTextureMode | DepthTextureMode.Depth;
                if (preset == LabGraphicsPreset.HighQuality)
                {
                    mode |= DepthTextureMode.DepthNormals;
                }
                else
                {
                    mode &= ~DepthTextureMode.DepthNormals;
                }

                mainCamera.depthTextureMode = mode;
            }

            if (worldRoot != null)
            {
                ModernLabArt.ApplyGraphicsQuality(worldRoot);
            }
        }

        public static void CyclePreset()
        {
            var next = ((int)SelectedPreset + 1) % 4;
            SelectedPreset = (LabGraphicsPreset)next;
        }

        public static void CycleFrameRateTarget()
        {
            var next = ((int)FrameRateTarget + 1) % 4;
            FrameRateTarget = (LabFrameRateTarget)next;
        }

        public static void CycleRenderScale()
        {
            var current = RenderScale;
            if (current < 0.80f)
            {
                RenderScale = MidRenderScale;
            }
            else if (current < 0.93f)
            {
                RenderScale = MaxRenderScale;
            }
            else
            {
                RenderScale = MinRenderScale;
            }
        }

        public static string PresetLabel(LabGraphicsPreset preset)
        {
            switch (preset)
            {
                case LabGraphicsPreset.Auto:
                    return LabLocalization.Text("Tự động", "Auto") + " (" + EffectivePresetShortLabel(DetectRecommendedPreset()) + ")";
                case LabGraphicsPreset.PerformanceIGpu:
                    return LabLocalization.Text("Hiệu năng (iGPU)", "Performance (iGPU)");
                case LabGraphicsPreset.Balanced:
                    return LabLocalization.Text("Cân bằng", "Balanced");
                case LabGraphicsPreset.HighQuality:
                    return LabLocalization.Text("Chất lượng cao", "High Quality");
                default:
                    return LabLocalization.Text("Cân bằng", "Balanced");
            }
        }

        public static string EffectivePresetShortLabel()
        {
            return EffectivePresetShortLabel(EffectivePreset);
        }

        public static string FrameRateLabel()
        {
            switch (FrameRateTarget)
            {
                case LabFrameRateTarget.Fps60:
                    return "60 FPS";
                case LabFrameRateTarget.Fps120:
                    return "120 FPS";
                case LabFrameRateTarget.VSync:
                    return "VSync";
                case LabFrameRateTarget.Unlimited:
                    return LabLocalization.Text("Không giới hạn", "Unlimited");
                default:
                    return "60 FPS";
            }
        }

        public static string RenderScaleLabel()
        {
            var current = RenderScale;
            if (current < 0.80f)
            {
                return "75%";
            }

            if (current < 0.93f)
            {
                return "85%";
            }

            return "100%";
        }

        public static void ValidateOrThrow()
        {
            foreach (LabGraphicsPreset preset in Enum.GetValues(typeof(LabGraphicsPreset)))
            {
                var label = PresetLabel(preset);
                if (string.IsNullOrWhiteSpace(label))
                {
                    throw new InvalidOperationException("Empty graphics preset label: " + preset);
                }
            }

            if (string.IsNullOrWhiteSpace(EffectivePresetShortLabel())
                || string.IsNullOrWhiteSpace(FrameRateLabel())
                || string.IsNullOrWhiteSpace(RenderScaleLabel()))
            {
                throw new InvalidOperationException("Empty graphics settings display label.");
            }

            var effective = EffectiveRenderScale;
            if (float.IsNaN(effective) || float.IsInfinity(effective)
                || effective < MinRenderScale || effective > MaxRenderScale)
            {
                throw new InvalidOperationException("EffectiveRenderScale out of bounds: " + effective);
            }

            var particleScale = ParticleBudgetScale;
            if (float.IsNaN(particleScale) || float.IsInfinity(particleScale)
                || particleScale < 0.30f || particleScale > 1.0f)
            {
                throw new InvalidOperationException("ParticleBudgetScale out of bounds: " + particleScale);
            }

            if (ClampPreset(-99) != LabGraphicsPreset.Auto
                || ClampPreset(99) != LabGraphicsPreset.Auto
                || ClampFrameRateTarget(-1) != LabFrameRateTarget.Fps60
                || ClampFrameRateTarget(99) != LabFrameRateTarget.Fps60)
            {
                throw new InvalidOperationException("Graphics enum clamping check failed.");
            }

            if (RefreshInterval(59.94, 60) != 1 || RefreshInterval(119.88, 60) != 2
                || RefreshInterval(240, 60) != 4 || RefreshInterval(144, 60) != 0
                || RefreshInterval(240, 120) != 2 || RefreshInterval(double.NaN, 60) != 0)
                throw new InvalidOperationException("Frame pacing interval check failed.");
        }

        private static string EffectivePresetShortLabel(LabGraphicsPreset preset)
        {
            switch (preset)
            {
                case LabGraphicsPreset.PerformanceIGpu:
                    return LabLocalization.Text("Nhẹ", "Low");
                case LabGraphicsPreset.Balanced:
                    return LabLocalization.Text("Cân bằng", "Balanced");
                case LabGraphicsPreset.HighQuality:
                    return LabLocalization.Text("Cao", "High");
                default:
                    return LabLocalization.Text("Cân bằng", "Balanced");
            }
        }

        private static void ApplyFrameRatePolicy()
        {
            var refreshHz = Screen.currentResolution.refreshRateRatio.value;
            switch (FrameRateTarget)
            {
                case LabFrameRateTarget.Fps60:
                    QualitySettings.vSyncCount = RefreshInterval(refreshHz, 60);
                    Application.targetFrameRate = 60;
                    break;

                case LabFrameRateTarget.Fps120:
                    QualitySettings.vSyncCount = RefreshInterval(refreshHz, 120);
                    Application.targetFrameRate = 120;
                    break;

                case LabFrameRateTarget.VSync:
                    QualitySettings.vSyncCount = 1;
                    Application.targetFrameRate = -1;
                    break;

                case LabFrameRateTarget.Unlimited:
                    QualitySettings.vSyncCount = 0;
                    Application.targetFrameRate = -1;
                    break;
            }
        }

        private static int RefreshInterval(double hz, int target)
        {
            // 59.94, 119.88 and 239.76 Hz panels can present at a regular cadence.
            for (var interval = 1; interval <= 4; interval++)
                if (Math.Abs(hz / interval - target) < 1.0) return interval;
            return 0;
        }

        private static void EnsureGpuDetected()
        {
            if (gpuDetected)
            {
                return;
            }

            gpuDetected = true;
            var rawName = SystemInfo.graphicsDeviceName ?? string.Empty;
            var lower = rawName.ToLowerInvariant();
            var vramMb = SystemInfo.graphicsMemorySize;

            var isSoftware = lower.Contains("microsoft basic render")
                || lower.Contains("swiftshader")
                || lower.Contains("llvmpipe");

            var isLegacyIntel = lower.Contains("uhd")
                || lower.Contains("hd graphics")
                || lower.Contains("intel(r) hd")
                || lower.Contains("intel hd");

            var isIris = lower.Contains("iris");

            var isModernAmdApu = lower.Contains("radeon") && (lower.Contains("680m")
                || lower.Contains("780m")
                || lower.Contains("760m")
                || lower.Contains("660m")
                || lower.Contains("880m")
                || lower.Contains("890m"));

            var isAmdDiscreteVega = lower.Contains("rx vega")
                || lower.Contains("radeon vii")
                || lower.Contains("vega frontier");

            var isAmdIntegrated = !isAmdDiscreteVega
                && (isModernAmdApu
                    || lower.Contains("radeon graphics")
                    || lower.Contains("radeon(tm) graphics")
                    || lower.Contains("vega")
                    || lower.Contains("apu"));

            var isAppleIntegrated = lower.Contains("apple")
                && !lower.Contains("max")
                && !lower.Contains("ultra");

            isIntegratedGpu = isSoftware
                || isLegacyIntel
                || isIris
                || isAmdIntegrated
                || isAppleIntegrated;

            if (isSoftware || isLegacyIntel)
            {
                recommendedPreset = LabGraphicsPreset.PerformanceIGpu;
            }
            else if (isModernAmdApu || isIris)
            {
                recommendedPreset = LabGraphicsPreset.Balanced;
            }
            else if (vramMb < 2500)
            {
                recommendedPreset = LabGraphicsPreset.PerformanceIGpu;
            }
            else if (vramMb <= 4095)
            {
                recommendedPreset = LabGraphicsPreset.Balanced;
            }
            else if (!isIntegratedGpu && vramMb >= 4096)
            {
                recommendedPreset = LabGraphicsPreset.HighQuality;
            }
            else
            {
                recommendedPreset = LabGraphicsPreset.Balanced;
            }
        }

        private static float SanitizeRenderScale(float value)
        {
            if (float.IsNaN(value) || float.IsInfinity(value))
            {
                return MaxRenderScale;
            }

            return Mathf.Clamp(value, MinRenderScale, MaxRenderScale);
        }

        private static LabGraphicsPreset ClampPreset(int raw)
        {
            if (raw < (int)LabGraphicsPreset.Auto || raw > (int)LabGraphicsPreset.HighQuality)
            {
                return LabGraphicsPreset.Auto;
            }

            return (LabGraphicsPreset)raw;
        }

        private static LabFrameRateTarget ClampFrameRateTarget(int raw)
        {
            if (raw < (int)LabFrameRateTarget.Fps60 || raw > (int)LabFrameRateTarget.Unlimited)
            {
                return LabFrameRateTarget.Fps60;
            }

            return (LabFrameRateTarget)raw;
        }
    }
}
