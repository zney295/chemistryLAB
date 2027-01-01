using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using Unity.Profiling;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    // Explicit command-line measurement in the built player; never runs in normal gameplay.
    public static class LabPerformanceReview
    {
        [Serializable]
        private sealed class Report
        {
            public string unityVersion, cpu, gpu, graphicsApi, scenario, measurement;
            public string preset, detectedHardwareTier;
            public int width, height, samples, timingSamples, cpuTimingSamples, gpuTimingSamples, renderedFrames;
            public int msaa, bloomMips;
            public float renderScale, activeRenderedScale;
            public double meanCpuMs, meanGpuMs, p95GpuMs, p95FrameMs, p99FrameMs, meanFrameMs, fps, p95Fps;
            public long drawCalls, batches, triangles, setPassCalls;
            public bool ssaoEnabled, isIntegratedGpu, reducedMotion;
            public bool gpuTimingAvailable, drawCallCounterAvailable, meets60FpsTarget;
            public bool backbuffer, reactionsVerified, frameBudgetMet;
        }

        public static IEnumerator Run(DesktopLabGame game)
        {
            game.ResumeFromUi();
            game.Player.enabled = false;
            Application.runInBackground = true;

            var args = Environment.GetCommandLineArgs();
            var backbuffer = Array.Exists(args, arg => string.Equals(arg, "-profileBackbuffer", StringComparison.OrdinalIgnoreCase));
            var path = Path.Combine(Application.persistentDataPath, "lab-performance.json");
            var detectedTier = LabGraphicsSettings.DetectRecommendedPreset();
            var reviewPreset = detectedTier;
            for (var i = 0; i + 1 < args.Length; i++)
            {
                if (args[i] == "-profileOutput")
                {
                    path = args[i + 1];
                }
                else if (string.Equals(args[i], "-profilePreset", StringComparison.OrdinalIgnoreCase)
                    && Enum.TryParse(args[i + 1], true, out LabGraphicsPreset parsed))
                {
                    reviewPreset = parsed == LabGraphicsPreset.Auto ? detectedTier : parsed;
                }
            }

            var camera = game.Player.ViewCamera;
            var post = camera.GetComponent<LabPostProcessing>();
            var worldRoot = game.transform.Find("Procedural Laboratory");
            LabPostProcessing.GovernorSuspended = true;
            LabGraphicsSettings.SetEffectivePresetForReview(reviewPreset);
            LabGraphicsSettings.ApplyQuality(camera, worldRoot, overrideFrameRate: true);
            QualitySettings.vSyncCount = 0;
            Application.targetFrameRate = -1;
            Screen.SetResolution(1920, 1080, FullScreenMode.Windowed);
            yield return null;

            // Hidden Windows players skip their backbuffer. Force a real 1080p HDR
            // offscreen render per sampled frame instead of timing an idle window.
            var hdrFormat = SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.DefaultHDR)
                ? RenderTextureFormat.DefaultHDR
                : RenderTextureFormat.ARGBHalf;
            var hdrDesc = new RenderTextureDescriptor(1920, 1080, hdrFormat, 24)
            {
                msaaSamples = Mathf.Max(1, QualitySettings.antiAliasing)
            };
            var supportedMsaa = Mathf.Max(1, SystemInfo.GetRenderTextureSupportedMSAASampleCount(hdrDesc));
            RenderTexture renderTarget = null;
            if (!backbuffer)
            {
                hdrDesc.msaaSamples = supportedMsaa;
                renderTarget = new RenderTexture(hdrDesc);
                if (!renderTarget.Create())
                {
                    Debug.LogError("LAB_PERFORMANCE_FAILED: HDR camera target unavailable.");
                    UnityEngine.Object.Destroy(renderTarget);
                    Application.Quit(1);
                    yield break;
                }
                camera.targetTexture = renderTarget;
                camera.enabled = false;
            }

            var draws = ProfilerRecorder.StartNew(ProfilerCategory.Render, "Draw Calls Count");
            var triangles = ProfilerRecorder.StartNew(ProfilerCategory.Render, "Triangles Count");
            var passes = ProfilerRecorder.StartNew(ProfilerCategory.Render, "SetPass Calls Count");
            var batches = ProfilerRecorder.StartNew(ProfilerCategory.Render, "Batches Count");
            try
            {
                game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
                foreach (var chemical in new[] { "calcium-carbonate", "hydrochloric-acid" })
                {
                    game.SelectChemical(chemical);
                    game.ToggleSampleOnPreparationSurface(LabStation.Workbench);
                    game.AddSelectedToVessel(LabStation.Workbench);
                }
                var benchReady = game.GetVesselAdditionCount(LabStation.Workbench) == 2
                    && game.CurrentOutcome?.Status == ReactionStatus.Reaction;
                game.SkipReactionCamera();
                yield return null;

                game.Player.transform.position = new Vector3(0f, .02f, -2.9f);
                foreach (var chemical in new[] { "copper-sulfate", "sodium-hydroxide" })
                {
                    game.SelectChemical(chemical);
                    game.ToggleSampleOnPreparationSurface(LabStation.FumeHood);
                    game.AddSelectedToVessel(LabStation.FumeHood);
                }
                var hoodReady = game.GetVesselAdditionCount(LabStation.FumeHood) == 2
                    && game.CurrentOutcome?.Status == ReactionStatus.Reaction;
                game.SkipReactionCamera();
                yield return null;

                game.ToggleInspector(false);
                camera.transform.position = new Vector3(4.6f, 1.64f, 4.8f);
                camera.transform.LookAt(new Vector3(-.8f, 1.1f, -1.8f));
                camera.fieldOfView = 66f;

                // Freeze neither chemistry nor VFX: measure both stations through their lifecycle.
                for (var i = 0; i < 90; i++)
                {
                    if (!backbuffer) camera.Render();
                    FrameTimingManager.CaptureFrameTimings();
                    yield return null;
                }

                var report = new Report
                {
                    unityVersion = Application.unityVersion,
                    cpu = SystemInfo.processorType,
                    gpu = SystemInfo.graphicsDeviceName,
                    graphicsApi = SystemInfo.graphicsDeviceType.ToString(),
                    preset = LabGraphicsSettings.EffectivePreset.ToString(),
                    detectedHardwareTier = detectedTier.ToString(),
                    renderScale = LabGraphicsSettings.EffectiveRenderScale,
                    activeRenderedScale = LabPostProcessing.ActiveRenderedScale,
                    msaa = backbuffer ? Mathf.Max(1, QualitySettings.antiAliasing) : renderTarget.antiAliasing,
                    ssaoEnabled = LabGraphicsSettings.SsaoEnabled,
                    bloomMips = LabGraphicsSettings.BloomTempDisabled ? 0 : LabGraphicsSettings.BloomMipLevels,
                    isIntegratedGpu = LabGraphicsSettings.IsIntegratedGpuDetected,
                    reducedMotion = LabAccessibility.ReducedMotion,
                    width = backbuffer ? Screen.width : renderTarget.width,
                    height = backbuffer ? Screen.height : renderTarget.height,
                    reactionsVerified = benchReady && hoodReady,
                    backbuffer = backbuffer,
                    scenario = "room overview, gas at bench and precipitate in hood",
                    measurement = (backbuffer ? "Windowed Windows player with HUD and backbuffer" :
                        "Windows player, forced 1920x1080 HDR camera render, excludes backbuffer presentation")
                        + ", uncapped, 90 warmup and 300 sampled frames, scale applies to SSAO/bloom only"
                };

                var times = new List<float>(300);
                var gpuTimes = new List<double>(300);
                var timings = new FrameTiming[1];
                ulong lastFrameStart = 0;
                var rendersBefore = post.RenderedFrames;
                double cpu = 0, gpu = 0;
                long drawSum = 0, batchSum = 0, triangleSum = 0, passSum = 0;
                int drawSamples = 0, batchSamples = 0, triangleSamples = 0, passSamples = 0;
                for (var i = 0; i < 300; i++)
                {
                    if (!backbuffer) camera.Render();
                    FrameTimingManager.CaptureFrameTimings();
                    yield return null;
                    times.Add(Mathf.Max(0.001f, Time.unscaledDeltaTime * 1000f));
                    if (FrameTimingManager.GetLatestTimings(1, timings) > 0
                        && (timings[0].frameStartTimestamp == 0 || timings[0].frameStartTimestamp > lastFrameStart))
                    {
                        lastFrameStart = timings[0].frameStartTimestamp;
                        var cpuMs = timings[0].cpuFrameTime;
                        if (cpuMs > 0 && !double.IsInfinity(cpuMs))
                        {
                            cpu += cpuMs;
                            report.cpuTimingSamples++;
                        }
                        var gpuMs = timings[0].gpuFrameTime;
                        if (gpuMs > 0 && !double.IsInfinity(gpuMs))
                        {
                            gpu += gpuMs;
                            gpuTimes.Add(gpuMs);
                        }
                        report.timingSamples++;
                    }
                    if (draws.Valid && draws.LastValue >= 0) { drawSum += draws.LastValue; drawSamples++; }
                    if (triangles.Valid && triangles.LastValue >= 0) { triangleSum += triangles.LastValue; triangleSamples++; }
                    if (passes.Valid && passes.LastValue >= 0) { passSum += passes.LastValue; passSamples++; }
                    if (batches.Valid && batches.LastValue >= 0) { batchSum += batches.LastValue; batchSamples++; }
                }

                times.Sort();
                gpuTimes.Sort();
                report.renderedFrames = post.RenderedFrames - rendersBefore;
                report.samples = times.Count;
                foreach (var time in times) report.meanFrameMs += time / times.Count;
                report.p95FrameMs = times[Mathf.FloorToInt((times.Count - 1) * .95f)];
                report.p99FrameMs = times[Mathf.FloorToInt((times.Count - 1) * .99f)];
                report.fps = report.meanFrameMs > 0.0001 ? 1000.0 / report.meanFrameMs : 0.0;
                report.p95Fps = report.p95FrameMs > 0.0001 ? 1000.0 / report.p95FrameMs : 0.0;
                report.gpuTimingSamples = gpuTimes.Count;
                report.gpuTimingAvailable = gpuTimes.Count > 0;
                report.meanCpuMs = report.cpuTimingSamples > 0 ? cpu / report.cpuTimingSamples : 0;
                report.meanGpuMs = report.gpuTimingAvailable ? gpu / gpuTimes.Count : 0;
                report.p95GpuMs = report.gpuTimingAvailable ? gpuTimes[Mathf.CeilToInt(gpuTimes.Count * .95f) - 1] : 0;
                report.frameBudgetMet = report.renderedFrames == report.samples && report.reactionsVerified
                    && report.meanFrameMs <= 16.67 && report.p95FrameMs <= 16.67;
                report.meets60FpsTarget = backbuffer && report.frameBudgetMet
                    && report.gpuTimingSamples >= report.samples * .95 && report.p95GpuMs <= 16.67;
                report.drawCalls = drawSamples > 0 ? drawSum / drawSamples : 0;
                report.triangles = triangleSamples > 0 ? triangleSum / triangleSamples : 0;
                report.setPassCalls = passSamples > 0 ? passSum / passSamples : 0;
                report.batches = batchSamples > 0 ? batchSum / batchSamples : 0;
                report.drawCallCounterAvailable = drawSamples > 0 && drawSum > 0;

                Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path)));
                File.WriteAllText(path, JsonUtility.ToJson(report, true));
                Debug.Log("LAB_PERFORMANCE_CAPTURE " + JsonUtility.ToJson(report));
            }
            finally
            {
                LabPostProcessing.GovernorSuspended = false;
                LabGraphicsSettings.ClearReviewOverride();
                draws.Dispose();
                triangles.Dispose();
                passes.Dispose();
                batches.Dispose();
                camera.targetTexture = null;
                camera.enabled = true;
                if (renderTarget != null)
                {
                    renderTarget.Release();
                    UnityEngine.Object.Destroy(renderTarget);
                }
            }
            Application.Quit();
        }
    }
}
