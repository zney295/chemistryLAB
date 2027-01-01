using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Text;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    public sealed partial class DesktopLabGame : MonoBehaviour
    {
        private static readonly string[] QuickChemicalIds = {
            "water", "copper-sulfate", "sodium-hydroxide", "hydrochloric-acid",
            "sulfuric-acid", "sodium-carbonate", "calcium-carbonate",
            "silver-nitrate", "zinc"
        };
        private const float BaselineTemperatureC = 24f;
        private const string MissionReactionId = "copper-hydroxide";
        private const string FullscreenPreferenceKey = "chemistryLab.desktop.fullscreen";
        private const int PreferredWindowWidth = 1600;
        private const int PreferredWindowHeight = 900;
        private const float VesselOperationReachMeters = 3.35f;
        private const string ErlenmeyerModelResource = "Models/Glassware/ErlenmeyerFlask";
        private const string TestTubeModelResource = "Models/Glassware/TestTube";

        private readonly Dictionary<LabStation, List<VesselAddition>> vesselAdditions =
            new Dictionary<LabStation, List<VesselAddition>>();
        private readonly Dictionary<LabStation, ReactionEnvironment> vesselEnvironments =
            new Dictionary<LabStation, ReactionEnvironment>();
        private readonly Dictionary<LabStation, VesselReactionVisual> vesselVisuals =
            new Dictionary<LabStation, VesselReactionVisual>();
        private readonly Dictionary<LabStation, StagedSample> stagedSamples =
            new Dictionary<LabStation, StagedSample>();
        private readonly Dictionary<LabStation, VesselReactionLifecycle> vesselLifecycles =
            new Dictionary<LabStation, VesselReactionLifecycle>();
        private readonly Dictionary<LabStation, Transform> stagedSampleVisualRoots =
            new Dictionary<LabStation, Transform>();

        private readonly Dictionary<string, Material> materials =
            new Dictionary<string, Material>(StringComparer.Ordinal);

        private Transform worldRoot;
        private Font worldLabelFont;
        private Material worldLabelInk;
        private readonly List<(TextMesh Label, string Vietnamese, string English)> roomSigns =
            new List<(TextMesh Label, string Vietnamese, string English)>();
        private Vector3 starterBottleAim;
        private Transform heldSampleRoot;
        private Transform heldBottle;
        private readonly Dictionary<LabStation, SampleTransferVisual> transfers =
            new Dictionary<LabStation, SampleTransferVisual>();
        private LabFlowVisual rinse;
        private Transform tap;
        private float rinseTime = -1f;
        private DesktopLabHud hud;
        private LabLoadingScreen loadingScreen;
        internal bool IsLoading => loadingScreen != null && loadingScreen.Visible;
        private bool automated;
        private bool startedLab;
        private FirstPersonChemistController player;
        private DesktopLabAudio audioSystem;
        private DesktopLabDiagnostics diagnostics;
        private ChemicalDefinition selectedChemical;
        private string selectedBatchId;
        private SynthesizedInventory synthesizedInventory;
        private float selectedAmountGrams = 10f;
        private LabStation currentZone = LabStation.Workbench;
        private LabStation currentVesselStation = LabStation.Workbench;
        private ReactionOutcome currentOutcome;
        private LabSafetySystem labSafety;
        private int starterChemicalCount;
        private int proceduralReferencePropCount;
        private RespiratorStationInteractable respiratorStation;
        private GasTrapInteractable gasTrapStation;
        private Coroutine reactionPresentation;
        private bool reactionCameraActive;
        private bool skipReactionCamera;
        private bool missionComplete;
        private int committedReactionCount;
        private double lastCleanupUnallocatedGrams;
        private bool staleBatchLoadBlockedVerified;
        private bool conditionCommitVerified;
        private bool onceOnlyCollectionVerified;
        private bool inspectorOpen, restoreInspectorLock, onboardingReturnToLobby;

        public DesktopLabHud Hud
        {
            get { return hud; }
        }

        public ChemicalDefinition SelectedChemical
        {
            get { return selectedChemical; }
        }

        public float SelectedAmountGrams
        {
            get { return selectedAmountGrams; }
        }

        public bool InspectorOpen
        {
            get { return inspectorOpen; }
        }

        public DesktopLabAudio AudioSystem
        {
            get { return audioSystem; }
        }

        public FirstPersonChemistController Player
        {
            get { return player; }
        }

        public ReactionOutcome CurrentOutcome
        {
            get { return currentOutcome; }
        }

        public LabSafetySystem SafetySystem
        {
            get { return labSafety; }
        }

        public LabStation CurrentZone
        {
            get { return currentZone; }
        }

        public LabStation CurrentVesselStation
        {
            get { return currentVesselStation; }
        }

        public int SynthesizedBatchCount
        {
            get { return synthesizedInventory == null ? 0 : synthesizedInventory.Count; }
        }

        public int StarterChemicalCount
        {
            get { return starterChemicalCount; }
        }

        public bool ReactionCameraActive
        {
            get { return reactionCameraActive; }
        }

        public bool HasStagedSample(LabStation station)
        {
            return stagedSamples.ContainsKey(station);
        }

        public string GetStagedSampleLabel(LabStation station)
        {
            StagedSample staged;
            if (!stagedSamples.TryGetValue(station, out staged))
            {
                return "mẫu";
            }

            var chemical = RuntimeChemicalRegistry.GetChemical(staged.ChemicalId);
            var batch = string.IsNullOrEmpty(staged.BatchId) ? null : synthesizedInventory.Find(staged.BatchId);
            var grams = batch == null ? staged.Grams : Math.Min(staged.Grams, batch.AvailableGrams);
            return grams.ToString("0.###") + " g "
                + (chemical == null ? staged.ChemicalId : chemical.Formula);
        }

        public ReactionEnvironment CurrentEnvironment
        {
            get
            {
                ReactionEnvironment environment;
                return vesselEnvironments.TryGetValue(currentVesselStation, out environment)
                    ? environment
                    : null;
            }
        }

        public bool CanOperateVesselStation(LabStation station)
        {
            VesselReactionVisual visual;
            if (!vesselVisuals.TryGetValue(station, out visual) || visual.Root == null)
            {
                return false;
            }

            if (player == null)
            {
                return false;
            }

            var playerPosition = player.transform.position;
            var vesselPosition = visual.Root.position;
            playerPosition.y = 0f;
            vesselPosition.y = 0f;
            return (playerPosition - vesselPosition).sqrMagnitude
                <= VesselOperationReachMeters * VesselOperationReachMeters;
        }

        public int GetVesselAdditionCount(LabStation station)
        {
            List<VesselAddition> additions;
            return vesselAdditions.TryGetValue(station, out additions) ? additions.Count : 0;
        }

        private void Awake()
        {
            MissionGuideEnabled = PlayerPrefs.GetInt(GuidePreference, 1) == 1;
            var reviewMethod = GetCommandLineValue("-executeMethod");
            automated = HasCommandLineFlag("-smokeTest")
                || HasCommandLineFlag("-profileLab")
                || HasCommandLineFlag("-captureTest")
                || string.Equals(reviewMethod, "ChemistryLab.Desktop.Editor.LabVisualReview.Capture", StringComparison.Ordinal);

            // Smoke tests exercise the actual multi-frame startup, including the loading overlay.
            if (automated && !HasCommandLineFlag("-smokeTest"))
            {
                RunBootstrapSync();
                StartAutomatedOrMenu();
            }
            else
            {
                loadingScreen = LabLoadingScreen.Create();
                loadingScreen.SetProgress(0.06f, "Khởi tạo engine hóa học…", "Initialising chemistry engine…",
                    LabGraphicsSettings.EffectivePresetShortLabel());
                StartCoroutine(BootAsync());
            }
        }

        private void RunBootstrapSync()
        {
            ValidateRuntimeSystems();
            ConfigureDesktopPresentation();
            PrepareVesselContainers();
            InitialiseLabOperations();
            CreateHud();
            BuildWorld();
            BuildLabModules();
            BuildAudio();
            BuildPlayer();
            BuildTransfers();
            BuildDiagnostics();
            BuildAccidentVisuals();
            LabGraphicsSettings.ApplyQuality(player.ViewCamera, worldRoot);
            ModernLabArt.CombineStaticEnvironment(worldRoot);
            FinaliseBootstrapState();
        }

        private bool RunBootStep(Action step, string label)
        {
            try
            {
                step();
                return true;
            }
            catch (Exception ex)
            {
                Debug.LogException(ex);
                Cursor.lockState = CursorLockMode.None;
                Cursor.visible = true;
                loadingScreen?.ShowFatalError(label + ": " + ex.Message);
                if (automated) Application.Quit(2);
                return false;
            }
        }

        private IEnumerator BootAsync()
        {
            yield return null;
            loadingScreen.SetProgress(0.18f, "Kiểm chứng dữ liệu phản ứng & an toàn…", "Validating reaction & safety data…",
                LabGraphicsSettings.EffectivePresetShortLabel());
            if (!RunBootStep(() =>
            {
#if UNITY_EDITOR || DEVELOPMENT_BUILD
                ValidateRuntimeSystems();
#else
                if (automated || HasCommandLineFlag("-validate")) ValidateRuntimeSystems();
#endif
                ConfigureDesktopPresentation();
            }, "Startup validation")) yield break;
            yield return null;

            loadingScreen.SetProgress(0.36f, "Nạp hồ sơ, kho lô và cửa hàng…", "Loading profile, inventory and shop…",
                LabGraphicsSettings.EffectivePresetShortLabel());
            if (!RunBootStep(() =>
            {
                PrepareVesselContainers();
                InitialiseLabOperations();
                CreateHud();
            }, "Profile & HUD")) yield break;
            yield return null;

            loadingScreen.SetProgress(0.58f, "Dựng mô hình phòng thí nghiệm 3D…", "Constructing 3D laboratory…",
                LabGraphicsSettings.EffectivePresetShortLabel());
            if (!RunBootStep(() =>
            {
                BuildWorld();
                BuildLabModules();
            }, "3D laboratory")) yield break;
            yield return null;

            loadingScreen.SetProgress(0.76f, "Tổng hợp âm thanh phòng thí nghiệm…", "Synthesising laboratory audio…",
                LabGraphicsSettings.EffectivePresetShortLabel());
            if (automated && !string.IsNullOrEmpty(GetCommandLineValue("-loadingCapture")))
                ScreenCapture.CaptureScreenshot(GetCommandLineValue("-loadingCapture"));
            if (!RunBootStep(() =>
            {
                BuildAudio();
            }, "Audio synthesis")) yield break;
            yield return null;

            loadingScreen.SetProgress(0.88f, "Khởi tạo điều khiển & tối ưu đồ họa…", "Initialising controls & graphics…",
                LabGraphicsSettings.EffectivePresetShortLabel());
            if (!RunBootStep(() =>
            {
                BuildPlayer();
                // Keep player paused and cursor unlocked until Lobby / gameplay actually starts.
                player.SetPausedFromUi(true);
                BuildTransfers();
                BuildDiagnostics();
                BuildAccidentVisuals();
                LabGraphicsSettings.ApplyQuality(player.ViewCamera, worldRoot);
                ModernLabArt.CombineStaticEnvironment(worldRoot);
            }, "Controls & graphics")) yield break;
            yield return null;

            loadingScreen.SetProgress(0.96f, "Hoàn tất chuẩn bị trạm thí nghiệm…", "Finalising lab stations…",
                LabGraphicsSettings.EffectivePresetShortLabel());
            if (!RunBootStep(FinaliseBootstrapState, "Finalise stations")) yield break;
            yield return null;

            loadingScreen.SetProgress(1f, "Sẵn sàng", "Ready", LabGraphicsSettings.EffectivePresetShortLabel());
            if (!RunBootStep(() => hud.ShowMainMenu(), "Lobby")) yield break;
            loadingScreen.Hide(LabAccessibility.ReducedMotion);
            while (IsLoading) yield return null;
            if (automated || HasCommandLineFlag("-openOnboarding")) StartAutomatedOrMenu();
        }

        private void ValidateRuntimeSystems()
        {
            DesktopChemistryDatabase.ValidateOrThrow();
            HighSchoolPeriodicTable.ValidateOrThrow();
            CompoundGenerationMatrix.ValidateOrThrow();
            DynamicReactionEngine.ValidateOrThrow();
            AirborneHazardCatalog.ValidateOrThrow();
            ReactionConditionEngine.ValidateOrThrow();
            RedoxReactionEngine.ValidateOrThrow();
            SynthesizedInventory.ValidateOrThrow();
            LabSafetySystem.ValidateOrThrow();
            DesktopLabAudio.ValidateSignalGenerationOrThrow();
        }

        private void PrepareVesselContainers()
        {
            vesselAdditions[LabStation.Workbench] = new List<VesselAddition>();
            vesselAdditions[LabStation.FumeHood] = new List<VesselAddition>();
            vesselEnvironments[LabStation.Workbench] =
                new ReactionEnvironment(BaselineTemperatureC, .100d);
            vesselEnvironments[LabStation.FumeHood] =
                new ReactionEnvironment(BaselineTemperatureC, .100d);
        }

        private void FinaliseBootstrapState()
        {
            RefreshOutcome(LabStation.Workbench);
            hud.SetSelectedChemical(null, selectedAmountGrams, null, SynthesizedBatchCount);
            RefreshGuidance();
            hud.SetZone(ZoneLabel(currentZone));
            hud.SetAudioState(audioSystem != null && !audioSystem.IsMuted);
            hud.SetFullscreenState(Screen.fullScreenMode != FullScreenMode.Windowed);
            hud.SetSafetySystem(labSafety);
            hud.RefreshLobbySummary();
            GrantRecoveryIfNeeded();
        }

        private void StartAutomatedOrMenu()
        {
            if (HasCommandLineFlag("-profileLab"))
            {
                StartCoroutine(LabPerformanceReview.Run(this));
            }
            else if (HasCommandLineFlag("-captureTest"))
            {
                int captureWidth;
                int captureHeight;
                if (!int.TryParse(GetCommandLineValue("-captureWidth"), out captureWidth)
                    || captureWidth < 800) captureWidth = 1600;
                if (!int.TryParse(GetCommandLineValue("-captureHeight"), out captureHeight)
                    || captureHeight < 600) captureHeight = 900;
                Screen.fullScreenMode = FullScreenMode.Windowed;
                Screen.SetResolution(captureWidth, captureHeight, false);
                StartCoroutine(RunCaptureTest());
            }
            else if (HasCommandLineFlag("-smokeTest"))
            {
                StartCoroutine(RunSmokeTest());
            }
            else
            {
                if (!automated && HasCommandLineFlag("-openOnboarding"))
                {
                    startedLab = true;
                    onboardingReturnToLobby = false;
                    hud.HideMenus();
                    hud.ShowOnboarding(0);
                    player.SetPausedFromUi(true);
                }
                else
                {
                    hud.ShowMainMenu();
                    player.SetPausedFromUi(true);
                }
            }
        }

        private void Update()
        {
            if (IsLoading) return;
            var paused = Time.timeScale <= 0f;
            if (paused) hud?.TickOperations();
            UpdateVesselPause(paused);
            var dt = Time.deltaTime;
            if (paused || dt <= 0f) return;
            var reduced = LabAccessibility.ReducedMotion;
            foreach (var transfer in transfers.Values) transfer.Tick(dt, reduced);
            if (rinseTime >= 0f)
            {
                rinseTime += dt;
                if (reduced || !rinse.Show(rinseTime)) StopRinse();
            }
            foreach (var visual in vesselVisuals.Values)
                visual.Tick(dt, reduced, labSafety.FumeHoodFanOn);
            var activeIntensity = reactionCameraActive ? 1f
                : currentOutcome != null && currentOutcome.Status == ReactionStatus.Reaction ? 0.55f : 0f;
            audioSystem?.SetReactionIntensity(activeIntensity);
            TickLabOperations(dt, reduced);
        }

        private bool vesselPresentationPaused;

        private void UpdateVesselPause(bool paused)
        {
            if (vesselPresentationPaused == paused) return;
            vesselPresentationPaused = paused;
            foreach (var visual in vesselVisuals.Values) visual.SetPaused(paused);
        }

        private void OnDestroy()
        {
            if (labProfile != null && labProfile.SavePending) labProfile.Save();
            if (worldLabelInk != null)
            {
                Font.textureRebuilt -= UpdateWorldLabelAtlas;
                Destroy(worldLabelInk);
            }
            foreach (var visual in vesselVisuals.Values) visual.Dispose();
            foreach (var transfer in transfers.Values) transfer.Dispose();
            builderVisuals?.Dispose();
            rinse?.Dispose();
            foreach (var visual in accidentVisuals.Values) visual.Dispose();
            foreach (var material in materials.Values) if (material != null) Destroy(material);
        }

        public void SelectChemical(string chemicalId)
        {
            SelectChemical(chemicalId, null);
        }

        internal void SelectChemical(string chemicalId, Transform source)
        {
            if (OrganicLabChemistry.IsSampleId(chemicalId) && !OrganicLab.IsOpen) return;
            var next = RuntimeChemicalRegistry.GetChemical(chemicalId);
            if (next == null)
            {
                hud.ShowTransient(
                    LabLocalization.Text("Không tìm thấy dữ liệu hóa chất: ", "Chemical data not found: ")
                    + chemicalId,
                    true);
                audioSystem.PlayError();
                return;
            }

            selectedChemical = next;
            selectedBatchId = null;
            UpdateHeldSample();
            if (source != null && heldBottle != null)
            {
                var towardShelf = Vector3.ProjectOnPlane(source.position - player.transform.position, Vector3.up);
                var facing = towardShelf.sqrMagnitude > .001f ? Quaternion.LookRotation(towardShelf) : player.transform.rotation;
                player.PickUp(heldBottle, new Pose(source.position, facing));
            }
            hud.SetSelectedChemical(
                selectedChemical,
                selectedAmountGrams,
                null,
                SynthesizedBatchCount);
            hud.ShowChemicalSection();
            var hazard = ChemicalHazardClassifier.Classify(next);
            if (hazard.Severity >= HazardSeverity.Dangerous)
            {
                hud.SetSafety(false, hazard.Message);
                hud.ShowTransient(
                    LabLocalization.Text(
                        "CẢNH BÁO HÓA CHẤT · " + hazard.Message,
                        "CHEMICAL WARNING · PPE and ventilation may be required."),
                    true);
                audioSystem.PlayError();
            }
            else
            {
                hud.ShowTransient(
                    LabLocalization.Text("Đã lấy ", "Picked up ")
                    + next.Formula + " · " + (OrganicLabChemistry.GetSample(next.Id)?.Name ?? next.Name));
                audioSystem.PlaySamplePickup();
            }
        }

        public void SelectQuickChemical(int slot)
        {
            if (slot < 0 || slot >= QuickChemicalIds.Length) return;
            SelectChemical(QuickChemicalIds[slot]);
            if (selectedChemical != null && hud != null)
            {
                hud.SetQuickSelection(slot, selectedChemical.Formula);
                ToggleInspector(false);
                if (audioSystem != null)
                {
                    audioSystem.PlayUiClick();
                }
            }
        }

        public string QuickChemicalLegend()
        {
            var legend = new StringBuilder(128);
            for (var slot = 0; slot < QuickChemicalIds.Length; slot++)
            {
                var chemical = RuntimeChemicalRegistry.GetChemical(QuickChemicalIds[slot]);
                if (chemical == null) continue;
                if (slot > 0) legend.Append(slot % 3 == 0 ? "\n" : "   ");
                legend.Append(slot + 1).Append(' ').Append(chemical.Formula);
            }
            return legend.ToString();
        }

        public void ClearSelectedChemical()
        {
            selectedChemical = null;
            selectedBatchId = null;
            UpdateHeldSample();
            hud.SetSelectedChemical(null, selectedAmountGrams, null, SynthesizedBatchCount);
            hud.ShowTransient(LabLocalization.Text("Đã cất mẫu đang cầm.", "Returned the held sample."));
            audioSystem.PlayUiClick();
        }

        public void ToggleSampleOnPreparationSurface(LabStation station)
        {
            if (selectedChemical != null)
            {
                if (stagedSamples.ContainsKey(station))
                {
                    hud.ShowTransient(
                        LabLocalization.Text("Khay đã có ", "The tray already holds ")
                        + GetStagedSampleLabel(station)
                        + LabLocalization.Text(
                            ". Hãy cầm lại hoặc nạp mẫu đó trước.",
                            ". Pick it up again or load it first."),
                        true);
                    audioSystem.PlayError();
                    return;
                }

                stagedSamples[station] = new StagedSample
                {
                    ChemicalId = selectedChemical.Id,
                    BatchId = selectedBatchId,
                    Grams = selectedAmountGrams
                };
                var placedFormula = selectedChemical.Formula;
                selectedChemical = null;
                selectedBatchId = null;
                transfers[station].Place(heldBottle);
                player.ReleaseToTray(heldBottle);
                heldBottle = null;
                heldSampleRoot.gameObject.SetActive(false);
                guideDirty = true;
                hud.SetSelectedChemical(null, selectedAmountGrams, null, SynthesizedBatchCount);
                hud.ShowTransient(
                    LabLocalization.Text("Đã đặt ", "Placed ")
                    + placedFormula
                    + LabLocalization.Text(
                        " xuống khay. Bây giờ hãy nhắm vào bình và nhấn E.",
                        " on the tray. Now aim at the vessel and press E."));
                return;
            }

            StagedSample staged;
            if (!stagedSamples.TryGetValue(station, out staged))
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Khay đặt mẫu đang trống.",
                    "The preparation tray is empty."), true);
                audioSystem.PlayError();
                return;
            }

            selectedChemical = RuntimeChemicalRegistry.GetChemical(staged.ChemicalId);
            selectedBatchId = staged.BatchId;
            selectedAmountGrams = staged.Grams;
            stagedSamples.Remove(station);
            heldSampleRoot.gameObject.SetActive(true);
            heldBottle = transfers[station].Take();
            if (heldBottle != null)
            {
                var from = new Pose(heldBottle.position, heldBottle.rotation);
                heldBottle.SetParent(heldSampleRoot, false);
                player.PickUp(heldBottle, from);
            }
            guideDirty = true;
            hud.SetSelectedChemical(
                selectedChemical,
                selectedAmountGrams,
                GetSelectedBatch(),
                SynthesizedBatchCount);
            hud.ShowChemicalSection();
            hud.ShowTransient(
                LabLocalization.Text("Đã cầm lại ", "Picked up ")
                + (selectedChemical == null ? staged.ChemicalId : selectedChemical.Formula)
                + LabLocalization.Text(" từ khay.", " from the tray."));
            audioSystem.PlaySamplePickup();
        }

        public void AdjustSelectedAmount(float deltaGrams)
        {
            selectedAmountGrams = Mathf.Clamp(selectedAmountGrams + deltaGrams, 1f, 25f);
            hud.SetSelectedChemical(
                selectedChemical,
                selectedAmountGrams,
                GetSelectedBatch(),
                SynthesizedBatchCount);
            audioSystem.PlayUiClick();
        }

        public void AddSelectedToVessel(LabStation station)
        {
            if (!EnsureVesselAcceptsChanges(station))
            {
                return;
            }
            if (selectedChemical != null)
            {
                hud.ShowTransient(
                    LabLocalization.Text(
                        "Không nạp trực tiếp từ tay. Hãy đặt ",
                        "You cannot load directly from your hand. Place ")
                    + selectedChemical.Formula
                    + LabLocalization.Text(
                        " xuống khay cạnh bình trước.",
                        " on the tray beside the vessel first."),
                    true);
                audioSystem.PlayError();
                return;
            }

            StagedSample staged;
            if (!stagedSamples.TryGetValue(station, out staged))
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Hãy đặt một mẫu xuống khay cạnh bình trước khi nạp.",
                    "Place a sample on the tray beside the vessel before loading it."), true);
                audioSystem.PlayError();
                return;
            }

            var stagedChemical = RuntimeChemicalRegistry.GetChemical(staged.ChemicalId);
            if (stagedChemical == null)
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Dữ liệu mẫu trên khay không còn hợp lệ.",
                    "The staged sample data is no longer valid."), true);
                audioSystem.PlayError();
                return;
            }

            List<VesselAddition> additions;
            if (!vesselAdditions.TryGetValue(station, out additions))
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Vị trí này không có cốc phản ứng.",
                    "There is no reaction vessel at this station."), true);
                audioSystem.PlayError();
                return;
            }

            if (!EnsureCanOperateVesselStation(station, "nạp hóa chất vào bình"))
            {
                return;
            }

            var organicSample = OrganicLabChemistry.IsSampleId(stagedChemical.Id);
            if (organicSample && !OrganicLab.IsOpen) return;
            var additionGrams = staged.Grams;
            var sourceBatch = synthesizedInventory == null || string.IsNullOrWhiteSpace(staged.BatchId)
                ? null
                : synthesizedInventory.Find(staged.BatchId);
            if (!string.IsNullOrWhiteSpace(staged.BatchId) && sourceBatch == null)
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Lô trên khay đã hết hoặc không còn tồn tại. Cầm lại mẫu rồi cất bằng Backspace.",
                    "The staged batch is depleted or missing. Retrieve it and return it with Backspace."), true);
                audioSystem.PlayError();
                return;
            }
            if (sourceBatch != null)
            {
                additionGrams = (float)Math.Min(additionGrams, sourceBatch.AvailableGrams);
                if (additionGrams <= .0001f)
                {
                    hud.ShowTransient(LabLocalization.Text(
                        "Lô sản phẩm này đã hết.",
                        "This product batch is depleted."), true);
                    audioSystem.PlayError();
                    return;
                }
            }

            ReactionEnvironment environment;
            if (!vesselEnvironments.TryGetValue(station, out environment))
            {
                environment = new ReactionEnvironment(BaselineTemperatureC, .100d);
                vesselEnvironments[station] = environment;
            }

            var candidate = new List<VesselAddition>(additions)
            {
                new VesselAddition(stagedChemical.Id, additionGrams)
            };
            if (sourceBatch != null)
            {
                double consumed;
                if (!synthesizedInventory.TryConsume(sourceBatch.BatchId, additionGrams, out consumed, persist: false))
                {
                    hud.ShowTransient(LabLocalization.Text(
                        "Không thể lấy mẫu từ lô này; khay được giữ nguyên.",
                        "This batch could not be withdrawn; the tray is unchanged."), true);
                    return;
                }
                candidate[candidate.Count - 1] = new VesselAddition(stagedChemical.Id, consumed, sourceBatch);
            }
            else if (!organicSample && !economy.TryWithdraw(stagedChemical.Id, additionGrams))
            {
                if (!GrantRecoveryIfNeeded())
                    hud.ShowTransient(LabLocalization.Text("Tồn kho chưa đủ. Mẫu vẫn ở khay.",
                        "Insufficient stock. The sample remains on the tray."), true);
                return;
            }
            additions.Add(candidate[candidate.Count - 1]);
            stagedSamples.Remove(station);
            bool committedNow;
            var nextOutcome = GetVesselLifecycle(station).Advance(additions, station, environment, out committedNow);
            if (economy.HasModule(LabModuleId.AutoFumeScrubber) && station == LabStation.FumeHood && !labSafety.FumeHoodFanOn)
            {
                var loadHazard = ChemicalHazardClassifier.Classify(stagedChemical);
                var needsFan = loadHazard.Severity >= HazardSeverity.Caution
                    || (nextOutcome.Hazard != null && nextOutcome.Hazard.IsHazardous)
                    || nextOutcome.SafetyViolation;
                if (needsFan)
                {
                    labSafety.ToggleFumeHoodFan();
                    hud.SetSafetySystem(labSafety);
                    hud.ShowTransient(LabLocalization.Text(
                        "Hệ lọc tự động đã bật quạt tủ hút.",
                        "Auto fume scrubber started the hood fan."));
                }
            }
            currentVesselStation = station;
            currentOutcome = nextOutcome;
            transfers[station].Load(stagedChemical, GetChemicalMaterial(stagedChemical), nextOutcome, additions.Count, committedNow);
            if (!committedNow) player.PlayReach(false);
            AssessStationRisk(station, nextOutcome, additions, environment);
            hud.SetVessel(additions, nextOutcome, station);
            hud.SetTemperature(nextOutcome.TemperatureC);
            hud.SetSafety(!nextOutcome.SafetyViolation, nextOutcome.Safety);
            hud.ShowVesselSection();

            if (committedNow)
            {
                ApplyCommittedReaction(station, nextOutcome, soundOnContact: true);
            }
            else
            {
                hud.ShowTransient(
                    LabLocalization.Text("Đã nạp ", "Loaded ")
                    + additionGrams.ToString("0.#")
                    + " g " + stagedChemical.Formula
                    + LabLocalization.Text(" từ khay.", " from the tray."),
                    nextOutcome.Status == ReactionStatus.Blocked);
                SaveOperations();
            }
        }

        public bool CanCollectProduct(LabStation station)
        {
            List<VesselAddition> additions;
            ReactionEnvironment environment;
            if (!vesselAdditions.TryGetValue(station, out additions)
                || !vesselEnvironments.TryGetValue(station, out environment))
            {
                return false;
            }

            return catastrophes.Stage(station) == LabWarningStage.Clear && GetVesselLifecycle(station).CanCollect;
        }

        public void CollectProduct(LabStation station)
        {
            List<VesselAddition> additions;
            ReactionEnvironment environment;
            if (!vesselAdditions.TryGetValue(station, out additions)
                || !vesselEnvironments.TryGetValue(station, out environment))
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Không tìm thấy bình phản ứng để thu sản phẩm.",
                    "No reaction vessel is available for product collection."), true);
                audioSystem.PlayError();
                return;
            }

            if (!EnsureCanOperateVesselStation(station, "thu sản phẩm"))
            {
                return;
            }

            var lifecycle = GetVesselLifecycle(station);
            var outcome = lifecycle.CommittedOutcome;
            if (catastrophes.Stage(station) != LabWarningStage.Clear)
            {
                hud.ShowTransient(LabLocalization.Text("Ổn định trạm trước khi thu mẫu.",
                    "Stabilize the station before collection."), true);
                return;
            }
            if (!lifecycle.CanCollect)
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Chưa có sản phẩm đủ điều kiện để thu hồi.",
                    "No product is ready for collection."), true);
                audioSystem.PlayError();
                return;
            }

            if (outcome.Effect == ReactionEffect.Gas
                && (station != LabStation.FumeHood
                    || labSafety == null
                    || !labSafety.GasTrapConnected
                    || !labSafety.FumeHoodFanOn))
            {
                hud.ShowTransient(
                    LabLocalization.Text(
                        "Sản phẩm khí chỉ được thu trong tủ hút khi quạt bật và hệ rửa khí đã nối. Ngắm công tắc và nhấn F hoặc E.",
                        "Gas collection requires the fume hood fan on and gas trap connected. Aim at each control and press F or E."),
                    true);
                audioSystem.PlayHazardAlarm();
                return;
            }

            if (synthesizedInventory.Count >= economy.Capacity)
            {
                hud.ShowTransient(LabLocalization.Text("Kho lô đã đầy. Bán hoặc dùng bớt lô trong bảng B.",
                    "Batch storage is full. Sell or reuse batches from the B console."), true);
                return;
            }
            outcome.HealthSafe &= outcome.SafetyCheckpoint == labSafety.IncidentCount && labSafety.Health >= outcome.HealthCheckpoint;
            if (outcome.Effect == ReactionEffect.Gas) outcome.ProtectiveEquipmentVerified &= labSafety.RespiratorEquipped;
            var batch = synthesizedInventory.AddProduct(outcome, vesselAdditions[station],
                economy.Capacity, economy.RecoveryBonus, persist: false);
            if (batch == null)
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Không thể tạo lô sản phẩm từ kết quả hiện tại.",
                    "A product batch cannot be created from the current result."), true);
                audioSystem.PlayError();
                return;
            }

            lifecycle.MarkCollected(batch.AvailableGrams);
            progression.RecordCollection(batch);
            SaveOperations();
            var previousHeld = selectedChemical != null && string.IsNullOrEmpty(selectedBatchId)
                ? selectedChemical.Formula : null;
            selectedBatchId = batch.BatchId;
            selectedChemical = RuntimeChemicalRegistry.GetChemical(batch.ChemicalId);
            currentVesselStation = station;
            UpdateHeldSample();
            RefreshOutcome(station);
            hud.SetSelectedChemical(
                selectedChemical,
                selectedAmountGrams,
                batch,
                SynthesizedBatchCount);
            hud.ShowChemicalSection();
            hud.ShowTransient(
                LabLocalization.Text("Đã lưu lô ", "Saved batch ") + batch.Formula + " · "
                + batch.AvailableGrams.ToString("0.000")
                + LabLocalization.Text(" g · độ tinh khiết ", " g · purity ")
                + (batch.PurityFraction * 100f).ToString("0.0") + "%."
                + (previousHeld != null
                    ? LabLocalization.Text(" Đã cất mẫu ", " Put away ") + previousHeld + "."
                    : string.Empty)
                + LabLocalization.Text(
                    " Phần còn lại được giữ trong bình; đến bồn rửa để dọn trước lần thử tiếp theo.",
                    " Remaining mixture stays in the vessel; clean up at the sink before the next experiment."));
            RefreshGuidance();
            audioSystem.PlaySamplePickup();
        }

        public void AdjustVesselTemperature(float deltaC)
        {
            if (deltaC < 0f && TryCoolPendingStation(currentVesselStation, deltaC)) return;
            if (!EnsureVesselAcceptsChanges(currentVesselStation))
            {
                return;
            }
            ReactionEnvironment environment;
            if (!vesselEnvironments.TryGetValue(currentVesselStation, out environment))
            {
                return;
            }

            if (!EnsureCanOperateVesselStation(currentVesselStation, "điều chỉnh nhiệt độ"))
            {
                return;
            }

            environment.ChangeTemperature(deltaC);
            var committedNow = RefreshOutcome(currentVesselStation);
            hud.ShowVesselSection();
            if (!committedNow)
            {
                hud.ShowTransient(
                    (deltaC >= 0f
                        ? LabLocalization.Text("Đã gia nhiệt · ", "Heated · ")
                        : LabLocalization.Text("Đã làm nguội · ", "Cooled · "))
                    + environment.TemperatureC.ToString("0.#") + " °C.");
            }
            audioSystem?.PlayThermalAdjust(deltaC >= 0f);
        }

        public void AdjustVesselTemperature(LabStation station, float deltaC)
        {
            if (!EnsureCanOperateVesselStation(station, deltaC >= 0f ? "gia nhiệt" : "làm nguội")) return;
            currentVesselStation = station;
            AdjustVesselTemperature(deltaC);
        }

        public void DiluteCurrentVessel(double addedMillilitres = 50d)
        {
            if (!EnsureVesselAcceptsChanges(currentVesselStation))
            {
                return;
            }
            ReactionEnvironment environment;
            if (!vesselEnvironments.TryGetValue(currentVesselStation, out environment))
            {
                return;
            }

            if (!EnsureCanOperateVesselStation(currentVesselStation, "pha loãng"))
            {
                return;
            }

            environment.Dilute(Math.Max(0d, addedMillilitres) / 1000d);
            var committedNow = RefreshOutcome(currentVesselStation);
            hud.ShowVesselSection();
            if (!committedNow)
            {
                hud.ShowTransient(
                    LabLocalization.Text("Đã thêm dung môi · thể tích ", "Added solvent · volume ")
                    + (environment.VolumeLitres * 1000d).ToString("0") + " mL.");
            }
            audioSystem.PlayPour(GetVesselPosition(currentVesselStation));
        }

        public void CycleSynthesizedBatch()
        {
            if (synthesizedInventory == null || synthesizedInventory.Count == 0)
            {
                hud.ShowTransient(LabLocalization.Text(
                    "Kho sản phẩm điều chế đang trống.",
                    "The synthesized-product inventory is empty."), true);
                audioSystem.PlayError();
                return;
            }

            var nextIndex = 0;
            if (!string.IsNullOrWhiteSpace(selectedBatchId))
            {
                for (var index = 0; index < synthesizedInventory.Count; index++)
                {
                    if (string.Equals(
                            synthesizedInventory.Batches[index].BatchId,
                            selectedBatchId,
                            StringComparison.Ordinal))
                    {
                        nextIndex = (index + 1) % synthesizedInventory.Count;
                        break;
                    }
                }
            }

            var batch = synthesizedInventory.Batches[nextIndex];
            selectedBatchId = batch.BatchId;
            selectedChemical = RuntimeChemicalRegistry.GetChemical(batch.ChemicalId);
            UpdateHeldSample();
            hud.SetSelectedChemical(
                selectedChemical,
                selectedAmountGrams,
                batch,
                SynthesizedBatchCount);
            hud.ShowChemicalSection();
            hud.ShowTransient(
                LabLocalization.Text("Kho ", "Inventory ")
                + (nextIndex + 1) + "/" + synthesizedInventory.Count + " · "
                + batch.Formula + LabLocalization.Text(" · còn ", " · remaining ")
                + batch.AvailableGrams.ToString("0.000") + " g.");
            audioSystem.PlaySamplePickup();
        }

        public void WashVessels()
        {
            lastCleanupUnallocatedGrams = 0d;
            var blockedStations = new List<string>();
            foreach (var pair in vesselAdditions)
            {
                var committed = GetVesselLifecycle(pair.Key).CommittedOutcome;
                if (committed != null)
                {
                    lastCleanupUnallocatedGrams += committed.UnallocatedInputGrams;
                }
                else
                {
                    foreach (var addition in pair.Value)
                    {
                        lastCleanupUnallocatedGrams += addition.Grams;
                    }
                }
                pair.Value.Clear();
                GetVesselLifecycle(pair.Key).Reset();
                ReactionEnvironment environment;
                if (vesselEnvironments.TryGetValue(pair.Key, out environment))
                {
                    environment.Reset(BaselineTemperatureC, .100d);
                }
                UpdateVesselVisual(pair.Key, pair.Value, null);
                catastrophes.ResetVessel(pair.Key, true);
                if (catastrophes.Broken(pair.Key))
                {
                    if (catastrophes.TimeToRepair(pair.Key) > 0f)
                    {
                        var secs = Mathf.CeilToInt(catastrophes.TimeToRepair(pair.Key));
                        blockedStations.Add(ZoneLabel(pair.Key) + " (" + secs + " s)");
                    }
                    else
                    {
                        RepairStation(pair.Key);
                    }
                }
            }

            currentVesselStation = LabStation.Workbench;
            RefreshOutcome(currentVesselStation);
            hud.ShowVesselSection();
            var summary = LabLocalization.Text(
                "Đã dọn hỗn hợp còn lại ở cả hai bình và đưa về 24 °C. ",
                "Remaining mixtures in both vessels were cleared and reset to 24 °C. ")
                + (blockedStations.Count > 0
                    ? LabLocalization.Text("Trạm còn hỏng, chờ: ", "Damaged station still locked: ")
                        + string.Join(", ", blockedStations)
                        + LabLocalization.Text(" (hoặc thay bình dự phòng trong Tab). ", " (or replace using a spare in Tab). ")
                    : LabLocalization.Text("Có thể lặp lại thí nghiệm. ", "Ready to repeat an experiment. "))
                + LabLocalization.Text("Chênh lệch khối lượng ghi nhận: ", "Recorded mass difference: ")
                + lastCleanupUnallocatedGrams.ToString("0.000")
                + LabLocalization.Text(" g (chưa mô hình hóa dung môi/sản phẩm phụ).", " g (solvent/byproducts are not modelled).");
            hud.ShowTransient(summary, blockedStations.Count > 0);
            RefreshGuidance();
            SaveOperations();
            audioSystem.PlayWash(tap.position);
            player.PlayReach(false);
            if (!LabAccessibility.ReducedMotion) rinseTime = 0f;
        }

        public void InspectElement(int atomicNumber)
        {
            var element = HighSchoolPeriodicTable.Get(atomicNumber);
            if (element == null)
            {
                hud.ShowTransient(LabLocalization.Text("Không tìm thấy nguyên tố Z = ", "No element data for Z = ") + atomicNumber + ".", true);
                audioSystem.PlayError();
                return;
            }

            hud.SetSelectedElement(element);
            ToggleInspector(true);
            audioSystem.PlaySamplePickup();
        }

        public void ToggleInspector()
        {
            ToggleInspector(!inspectorOpen);
        }

        public void ToggleInspector(bool visible)
        {
            if (inspectorOpen != visible && player != null && !hud.TouchControlsEnabled && Time.timeScale > 0f)
            {
                if (visible) restoreInspectorLock = Cursor.lockState == CursorLockMode.Locked;
                if (restoreInspectorLock) player.SetCursorLocked(!visible);
            }
            if (inspectorOpen == visible && hud.InspectorVisible == visible) return;
            inspectorOpen = visible;
            hud.SetInspectorVisible(visible);
        }

        public void SetPaused(bool paused)
        {
            Time.timeScale = paused ? 0f : 1f;
            UpdateVesselPause(paused);
            if (!IsLoading && hud != null && !hud.OperationsVisible && !hud.OnboardingVisible
                && !(paused && (hud.MainMenuVisible || hud.SettingsVisible)))
            {
                hud.SetPaused(paused);
            }

            if (audioSystem != null)
            {
                var showPauseCue = paused && !IsLoading && hud != null && hud.PauseMenuVisible
                    && !hud.OnboardingVisible && !hud.OperationsVisible && !hud.MainMenuVisible;
                audioSystem.SetPaused(paused, showPauseCue);
            }
        }

        public void ResumeFromUi()
        {
            if (player != null)
            {
                hud.HideMenus();
                var firstEntry = !startedLab;
                startedLab = true;
                if (firstEntry && !automated && LabOnboardingOverlay.ShouldShowOnFirstPlay)
                {
                    onboardingReturnToLobby = false;
                    // Show onboarding BEFORE pausing so SetPaused sees OnboardingVisible and never opens Pause underneath.
                    hud.ShowOnboarding(0);
                    player.SetPausedFromUi(true);
                    return;
                }
                player.SetPausedFromUi(false);
            }
        }

        public void OpenHelpFromUi()
        {
            if (hud != null)
            {
                OpenOnboarding(0);
            }
        }

        public void OpenHelpFromUiPause()
        {
            if (player != null)
            {
                onboardingReturnToLobby = false;
                hud.HideOnboarding();
                player.SetPausedFromUi(true);
                hud.ShowPauseMenu();
            }
        }

        public void OpenOnboarding(int tab = 0)
        {
            if (hud == null || player == null) return;
            onboardingReturnToLobby = hud.MainMenuVisible;
            hud.HideMenus();
            ToggleInspector(false);
            // Set OnboardingVisible first so SetPaused suppresses Pause Menu underneath.
            hud.ShowOnboarding(tab, onboardingReturnToLobby);
            player.SetPausedFromUi(true);
            audioSystem?.PlayUiClick();
        }

        public void ToggleOnboarding()
        {
            if (hud == null || player == null) return;
            if (hud.OnboardingVisible)
            {
                hud.HideOnboarding();
                if (onboardingReturnToLobby)
                {
                    onboardingReturnToLobby = false;
                    hud.ShowMainMenu();
                    player.SetPausedFromUi(true);
                }
                else if (!hud.MainMenuVisible && !hud.PauseMenuVisible && !hud.SettingsVisible && !hud.OperationsVisible)
                {
                    player.SetPausedFromUi(false);
                }
                audioSystem?.PlayUiClick();
                return;
            }
            OpenOnboarding(0);
        }

        public void SetLobbyCameraPreset(int preset)
        {
            player?.SetTitleViewPreset(preset);
            audioSystem?.PlayUiClick();
        }

        public void CycleGraphicsPreset()
        {
            LabGraphicsSettings.CyclePreset();
            LabGraphicsSettings.ApplyQuality(player?.ViewCamera, worldRoot);
            hud?.RefreshSettingsValues();
            hud?.RefreshLobbySummary();
            audioSystem?.PlayUiClick();
        }

        public void CycleFrameRateTarget()
        {
            LabGraphicsSettings.CycleFrameRateTarget();
            LabGraphicsSettings.ApplyQuality(player?.ViewCamera, worldRoot);
            hud?.RefreshSettingsValues();
            audioSystem?.PlayUiClick();
        }

        public void CycleRenderScale()
        {
            LabGraphicsSettings.CycleRenderScale();
            LabGraphicsSettings.ApplyQuality(player?.ViewCamera, worldRoot);
            hud?.RefreshSettingsValues();
            audioSystem?.PlayUiClick();
        }

        public void ToggleAdaptive60()
        {
            LabGraphicsSettings.Adaptive60Enabled = !LabGraphicsSettings.Adaptive60Enabled;
            LabGraphicsSettings.ApplyQuality(player?.ViewCamera, worldRoot);
            hud?.RefreshSettingsValues();
            audioSystem?.PlayUiClick();
        }

        public void SetAudioBusVolume(AudioBus bus, float value01)
        {
            audioSystem?.SetBusVolume(bus, value01);
        }

        public void SetMouseSensitivity(float value)
        {
            FirstPersonChemistController.MouseSensitivity = value;
        }

        public void ReturnToMainMenuFromUi()
        {
            hud.ShowMainMenu();
            player?.SetPausedFromUi(true);
        }

        public void HandleEscape()
        {
            if (hud != null && hud.OnboardingVisible)
            {
                ToggleOnboarding();
                return;
            }
            if (hud.OperationsVisible)
            {
                CloseOperations();
                return;
            }
            if (hud == null || player == null)
            {
                return;
            }

            if (hud.SettingsVisible)
            {
                hud.ReturnFromSettings();
                return;
            }

            if (hud.MainMenuVisible)
            {
                return;
            }

            if (hud.PauseMenuVisible)
            {
                ResumeFromUi();
                return;
            }

            player.SetPausedFromUi(true);
            hud.ShowPauseMenu();
        }

        public void ToggleAudio()
        {
            if (audioSystem == null)
            {
                return;
            }

            audioSystem.ToggleMuted();
            hud.SetAudioState(!audioSystem.IsMuted);
        }

        public void ToggleReducedMotion()
        {
            LabAccessibility.ReducedMotion = !LabAccessibility.ReducedMotion;
            if (LabAccessibility.ReducedMotion)
            {
                foreach (var transfer in transfers.Values) transfer.Finish();
                StopRinse();
                player.ClearMotionOffsets();
                if (reactionCameraActive) SkipReactionCamera();
            }
            hud.SetAccessibilityState(LabAccessibility.ReducedMotion);
        }

        public void ToggleLanguage()
        {
            LabLocalization.Toggle();
            RefreshLocalizedPresentation();
            hud.ShowTransient(LabLocalization.Text(
                "Đã chuyển sang Tiếng Việt.",
                "Language changed to English."));
            if (audioSystem != null)
            {
                audioSystem.PlayUiClick();
            }
        }

        public void SkipReactionCamera()
        {
            if (reactionCameraActive) transfers[currentVesselStation].EndPour();
            skipReactionCamera = true;
        }

        public void ToggleFullscreen()
        {
            var fullscreen = Screen.fullScreenMode == FullScreenMode.Windowed;
            ApplyDisplayMode(fullscreen);
            PlayerPrefs.SetInt(FullscreenPreferenceKey, fullscreen ? 1 : 0);
            PlayerPrefs.Save();
            hud.SetFullscreenState(fullscreen);
        }

        private void ConfigureDesktopPresentation()
        {
            LabGraphicsSettings.ApplyQuality(null, null);
            // Preserve the test runner's window size instead of applying the user's fullscreen setting.
            if (automated) return;

            var fullscreen = PlayerPrefs.GetInt(FullscreenPreferenceKey, 1) == 1;
            ApplyDisplayMode(fullscreen);
        }

        private static void ApplyDisplayMode(bool fullscreen)
        {
            if (fullscreen)
            {
                var display = Display.main;
                var width = display != null && display.systemWidth > 0
                    ? display.systemWidth
                    : Screen.currentResolution.width;
                var height = display != null && display.systemHeight > 0
                    ? display.systemHeight
                    : Screen.currentResolution.height;
                Screen.SetResolution(width, height, FullScreenMode.FullScreenWindow);
                return;
            }

            var availableWidth = Mathf.Max(960, Screen.currentResolution.width - 80);
            var availableHeight = Mathf.Max(540, Screen.currentResolution.height - 80);
            var widthWindowed = Mathf.Min(PreferredWindowWidth, availableWidth);
            var heightWindowed = Mathf.RoundToInt(widthWindowed * 9f / 16f);
            if (heightWindowed > availableHeight)
            {
                heightWindowed = Mathf.Min(PreferredWindowHeight, availableHeight);
                widthWindowed = Mathf.RoundToInt(heightWindowed * 16f / 9f);
            }

            Screen.SetResolution(widthWindowed, heightWindowed, FullScreenMode.Windowed);
        }

        public void ToggleRespirator()
        {
            if (labSafety == null)
            {
                return;
            }

            var message = labSafety.RespiratorOwned ? labSafety.BuyOrToggleRespirator()
                : economy.BuyRespirator()
                    ? LabLocalization.Text("Đã mua và đeo mặt nạ lọc độc.", "Respirator purchased and equipped.")
                    : LabLocalization.Text("Không đủ tín dụng để mua mặt nạ.", "Insufficient credits for a respirator.");
            deskDocuments?.Refresh(progression.PinnedObjective, economy.Receipts);
            SaveOperations();
            hud.SetSafetySystem(labSafety);
            hud.ShowTransient(message, !labSafety.RespiratorOwned);
            if (labSafety.RespiratorOwned)
            {
                audioSystem.PlayUiClick();
            }
            else
            {
                audioSystem.PlayError();
            }
        }

        public void ToggleGasTrap()
        {
            if (labSafety == null)
            {
                return;
            }

            var message = labSafety.ToggleGasTrap();
            SaveOperations();
            hud.SetSafetySystem(labSafety);
            hud.ShowTransient(message);
            audioSystem.PlayUiClick();
        }

        public void ToggleFumeHoodFan()
        {
            if (labSafety == null) return;
            var enabled = labSafety.ToggleFumeHoodFan();
            SaveOperations();
            hud.SetSafetySystem(labSafety);
            hud.ShowTransient(enabled
                ? LabLocalization.Text("Quạt tủ hút khí đã bật.", "Fume hood fan is on.")
                : LabLocalization.Text("Quạt tủ hút khí đã tắt. Khí nguy hiểm sẽ không được hút.",
                    "Fume hood fan is off. Hazardous gas will not be captured."), !enabled);
            if (enabled) audioSystem.PlayUiClick();
            else audioSystem.PlayHazardAlarm();
        }

        public void ToggleDiagnostics()
        {
            if (diagnostics != null)
            {
                diagnostics.Toggle();
            }
        }

        public void QuitToDesktop()
        {
            if (audioSystem != null)
            {
                audioSystem.PlayUiClick();
            }

#if UNITY_EDITOR
            UnityEditor.EditorApplication.isPlaying = false;
#else
            Application.Quit(0);
#endif
        }

        public void UpdatePlayerZone(Vector3 position)
        {
            var next = GetZone(position);
            if (next == currentZone)
            {
                return;
            }

            currentZone = next;
            hud.SetZone(ZoneLabel(currentZone));
        }

        public static string ZoneLabel(LabStation station)
        {
            switch (station)
            {
                case LabStation.FumeHood:
                    return LabLocalization.Text("Tủ hút khí độc", "Fume hood");
                case LabStation.Sink:
                    return LabLocalization.Text("Bồn rửa", "Wash station");
                case LabStation.Storage:
                    return LabLocalization.Text("Kho hóa chất", "Chemical storage");
                case LabStation.Analysis:
                    return LabLocalization.Text("Bàn phân tích", "Analysis bench");
                default:
                    return LabLocalization.Text("Bàn phản ứng", "Reaction bench");
            }
        }

        private static string MissionTitle()
        {
            return LabLocalization.Text(
                "Tạo kết tủa xanh Cu(OH)₂",
                "Create blue Cu(OH)₂ precipitate");
        }

        private void RefreshLocalizedPresentation()
        {
            if (hud == null)
            {
                return;
            }

            hud.RefreshLanguage();
            foreach (var sign in roomSigns)
                sign.Label.text = LabLocalization.Text(sign.Vietnamese, sign.English);
            RefreshGuidance();
            hud.SetZone(ZoneLabel(currentZone));
            hud.SetAudioState(audioSystem != null && !audioSystem.IsMuted);
            hud.SetAccessibilityState(LabAccessibility.ReducedMotion);
            hud.SetFullscreenState(Screen.fullScreenMode != FullScreenMode.Windowed);
            hud.SetSafetySystem(labSafety);
            if (!hud.RefreshElement())
                hud.SetSelectedChemical(selectedChemical, selectedAmountGrams, GetSelectedBatch(), SynthesizedBatchCount);

            List<VesselAddition> additions;
            if (currentOutcome != null
                && vesselAdditions.TryGetValue(currentVesselStation, out additions))
            {
                hud.SetVessel(additions, currentOutcome, currentVesselStation);
                hud.SetTemperature(currentOutcome.TemperatureC);
                if (reactionCameraActive)
                {
                    hud.ShowReactionPresentation(currentOutcome, currentVesselStation);
                }
            }
        }

        private void CreateHud()
        {
            var hudObject = new GameObject("Native Desktop HUD");
            hudObject.transform.SetParent(transform, false);
            hud = hudObject.AddComponent<DesktopLabHud>();
            hud.Initialise(this);
        }

        private void BuildAudio()
        {
            var audioObject = new GameObject("Procedural Laboratory Audio");
            audioObject.transform.SetParent(transform, false);
            audioSystem = audioObject.AddComponent<DesktopLabAudio>();
            audioSystem.Initialise();
        }

        private void BuildDiagnostics()
        {
            var diagnosticsObject = new GameObject("Runtime Diagnostics");
            diagnosticsObject.transform.SetParent(transform, false);
            diagnostics = diagnosticsObject.AddComponent<DesktopLabDiagnostics>();
            diagnostics.Initialise(this, player, audioSystem, hud);
        }

        private void BuildWorld()
        {
            worldRoot = new GameObject("Procedural Laboratory").transform;
            worldRoot.SetParent(transform, false);
            proceduralReferencePropCount = 0;
            stagedSamples.Clear();
            stagedSampleVisualRoots.Clear();
            respiratorStation = null;
            gasTrapStation = null;

            ConfigureEnvironment();
            BuildRoomShell();
            BuildCentralWorkbench();
            BuildFumeHood();
            BuildChemicalStorage(-1);
            BuildChemicalStorage(1);
            BuildAnalysisBench();
            BuildPeriodicTableWall();
            BuildSink();
            BuildSafetyEquipment();
            BuildCeilingLights();
            ModernLabArt.Install(worldRoot);
            foreach (var visual in vesselVisuals.Values) visual.BindGlass();
        }

        private void ConfigureEnvironment()
        {
            RenderSettings.fog = false;
            RenderSettings.fogMode = FogMode.Linear;
            RenderSettings.fogColor = LabTheme.Wall;
            RenderSettings.fogStartDistance = 14f;
            RenderSettings.fogEndDistance = 32f;
            RenderSettings.ambientMode = UnityEngine.Rendering.AmbientMode.Trilight;
            // Balanced bright architectural daylight bounce for Linear Color Space + ACES
            RenderSettings.ambientSkyColor = new Color(.64f, .73f, .84f);
            RenderSettings.ambientEquatorColor = new Color(.44f, .50f, .55f);
            RenderSettings.ambientGroundColor = new Color(.28f, .30f, .32f);
            RenderSettings.ambientIntensity = 0.92f;
            RenderSettings.reflectionIntensity = 1.05f;
        }

        private void BuildRoomShell()
        {
            CreatePrimitive(
                PrimitiveType.Cube,
                "Floor",
                worldRoot,
                new Vector3(0f, -0.12f, 0f),
                new Vector3(14f, 0.24f, 12f),
                GetMaterial("Floor", LabTheme.Floor, 0.08f, 0.42f),
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Back Wall",
                worldRoot,
                new Vector3(0f, 1.8f, -6f),
                new Vector3(14f, 3.6f, 0.24f),
                GetMaterial("Wall", LabTheme.Wall, 0f, 0.18f),
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Left Wall",
                worldRoot,
                new Vector3(-7f, 1.8f, 0f),
                new Vector3(0.24f, 3.6f, 12f),
                GetMaterial("WallSecondary", LabTheme.WallSecondary, 0f, 0.16f),
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Right Wall",
                worldRoot,
                new Vector3(7f, 1.8f, 0f),
                new Vector3(0.24f, 3.6f, 12f),
                GetMaterial("WallSecondary", LabTheme.WallSecondary, 0f, 0.16f),
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Front Collision",
                worldRoot,
                new Vector3(0f, 1.8f, 6f),
                new Vector3(14f, 3.6f, 0.2f),
                GetMaterial("InvisibleBarrier", LabTheme.WithAlpha(LabTheme.Wall, 0f), 0f, 0f, true),
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Ceiling",
                worldRoot,
                new Vector3(0f, 3.58f, 0f),
                new Vector3(14f, 0.16f, 12f),
                GetMaterial("Ceiling", LabTheme.PaperRaised, 0f, 0.24f),
                true);

            var trimMaterial = GetMaterial("ArchitecturalTrim", LabTheme.SteelDark, 0.36f, 0.34f);
            foreach (var x in new[] { -6.84f, 6.84f })
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Wall Base Trim",
                    worldRoot,
                    new Vector3(x, 0.12f, 0f),
                    new Vector3(0.08f, 0.24f, 11.7f),
                    trimMaterial,
                    false);
            }

            var ruleMaterial = GetMaterial("FloorRule", LabTheme.FloorRule, 0.1f, 0.35f);
            for (var x = -6; x <= 6; x++)
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Floor Grid X " + x,
                    worldRoot,
                    new Vector3(x, 0.012f, 0f),
                    new Vector3(0.018f, 0.008f, 12f),
                    ruleMaterial,
                    false);
            }

            for (var z = -5; z <= 5; z++)
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Floor Grid Z " + z,
                    worldRoot,
                    new Vector3(0f, 0.014f, z),
                    new Vector3(14f, 0.008f, 0.018f),
                    ruleMaterial,
                    false);
            }

            var windowMaterial = GetMaterial(
                "WindowGlass",
                LabTheme.WithAlpha(LabTheme.Glass, 0.34f),
                0f,
                0.88f,
                true);
            for (var index = -1; index <= 1; index++)
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Back Window " + index,
                    worldRoot,
                    new Vector3(index * 2.05f, 2.48f, -5.82f),
                    new Vector3(1.8f, 1.45f, 0.08f),
                    windowMaterial,
                    false);
            }
        }

        private void BuildCentralWorkbench()
        {
            var bench = new GameObject("Central Workbench").transform;
            bench.SetParent(worldRoot, false);
            var frameMaterial = GetMaterial("GraphiteRaised", LabTheme.GraphiteRaised, 0.48f, 0.44f);
            var topMaterial = GetMaterial("BenchTop", LabTheme.BenchTop, 0.04f, 0.5f);

            CreatePrimitive(
                PrimitiveType.Cube,
                "Bench Top",
                bench,
                new Vector3(0f, 0.92f, 0f),
                new Vector3(5.4f, 0.18f, 2.2f),
                topMaterial,
                true);
            foreach (var x in new[] { -2.25f, 2.25f })
            {
                foreach (var z in new[] { -0.78f, 0.78f })
                {
                    CreatePrimitive(
                        PrimitiveType.Cube,
                        "Bench Leg",
                        bench,
                        new Vector3(x, 0.44f, z),
                        new Vector3(0.18f, 0.88f, 0.18f),
                        frameMaterial,
                        true);
                }
            }

            BuildTestTubeRack(bench, new Vector3(-1.55f, 1.02f, 0.2f));
            BuildHotplate(bench, new Vector3(1.45f, 1.02f, 0.18f));
            BuildVessel(bench, LabStation.Workbench, new Vector3(0f, 1.02f, 0f));
            BuildSamplePreparationSurface(
                bench,
                LabStation.Workbench,
                new Vector3(-0.82f, 1.025f, -0.72f));
            BuildStarterChemicalTray(bench);
        }

        private void BuildStarterChemicalTray(Transform bench)
        {
            starterChemicalCount = 0;
            CreatePrimitive(
                PrimitiveType.Cube,
                "Starter Chemical Tray",
                bench,
                new Vector3(0f, 1.035f, 0.78f),
                new Vector3(4.1f, 0.08f, 0.55f),
                GetMaterial("StarterTray", LabTheme.GraphiteRaised, 0.32f, 0.38f),
                false);

            var starterIds = new[]
            {
                "water",
                "copper-sulfate",
                "sodium-hydroxide",
                "hydrochloric-acid"
            };
            for (var index = 0; index < starterIds.Length; index++)
            {
                var chemical = RuntimeChemicalRegistry.GetChemical(starterIds[index]);
                if (chemical == null)
                {
                    continue;
                }

                var position = new Vector3(-0.72f + index * 0.48f, 1.075f, 0.78f);
                BuildChemicalBottle(bench, chemical, position, 0, true);
                if (chemical.Id == "copper-sulfate") starterBottleAim = position + Vector3.up * .17f;
                starterChemicalCount++;
            }

            CreateWorldLabel(
                "KHAY HÓA CHẤT KHỞI ĐỘNG · E",
                bench,
                new Vector3(0f, 1.35f, 0.78f),
                Quaternion.Euler(0f, 180f, 0f),
                LabTheme.Graphite,
                0.006f);
        }

        private void BuildFumeHood()
        {
            var hood = new GameObject("Fume Hood").transform;
            hood.SetParent(worldRoot, false);
            var frame = GetMaterial("Graphite", LabTheme.Graphite, 0.36f, 0.42f);
            var interior = GetMaterial("HoodInterior", LabTheme.GraphiteRaised, 0.12f, 0.28f);
            var glass = GetMaterial("HoodGlass", LabTheme.WithAlpha(LabTheme.Glass, 0.28f), 0f, 0.88f, true);

            CreatePrimitive(
                PrimitiveType.Cube,
                "Hood Back",
                hood,
                new Vector3(0f, 1.87f, -5.35f),
                new Vector3(4.3f, 1.82f, 0.38f),
                interior,
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Hood Header",
                hood,
                new Vector3(0f, 3.08f, -4.78f),
                new Vector3(4.5f, 0.46f, 1.5f),
                frame,
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Hood Base",
                hood,
                new Vector3(0f, 0.92f, -4.65f),
                new Vector3(4.5f, 0.18f, 1.75f),
                GetMaterial("Bench", LabTheme.Bench, 0.08f, 0.44f),
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Hood Sash",
                hood,
                new Vector3(0f, 2.08f, -4.15f),
                new Vector3(3.95f, 1.12f, 0.06f),
                glass,
                false);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Hood Left",
                hood,
                new Vector3(-2.1f, 1.98f, -4.65f),
                new Vector3(0.22f, 2.16f, 1.75f),
                frame,
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Hood Right",
                hood,
                new Vector3(2.1f, 1.98f, -4.65f),
                new Vector3(0.22f, 2.16f, 1.75f),
                frame,
                true);

            BuildVessel(hood, LabStation.FumeHood, new Vector3(0f, 1.02f, -4.62f));
            BuildSamplePreparationSurface(
                hood,
                LabStation.FumeHood,
                new Vector3(-1.18f, 1.025f, -4.62f));
            var gasWashTrain = ProceduralLabPropFactory.CreateGasWashTrain(
                hood,
                new Vector3(1.25f, 1.02f, -4.62f),
                frame,
                glass,
                GetMaterial("GasTubing", LabTheme.WithAlpha(LabTheme.Glass, 0.72f), 0f, 0.76f, true),
                GetMaterial("ScrubberLiquid", LabTheme.WithAlpha(LabTheme.Safe, 0.76f), 0f, 0.64f, true));
            var gasTrapFocus = CreatePrimitive(
                PrimitiveType.Cube,
                "Gas Wash Focus",
                gasWashTrain.transform,
                new Vector3(0f, 0.035f, 0.17f),
                new Vector3(0.84f, 0.025f, 0.04f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);
            gasTrapStation = gasWashTrain.AddComponent<GasTrapInteractable>();
            gasTrapStation.Initialise(this, gasTrapFocus);
            var fanSwitch = CreatePrimitive(PrimitiveType.Cube, "Fume Hood Fan Switch", hood,
                new Vector3(1.76f, 1.50f, -3.76f), new Vector3(0.28f, 0.18f, 0.12f),
                GetMaterial("HoodFanSwitch", LabTheme.GraphiteRaised, 0.18f, 0.48f), true);
            var fanLight = CreatePrimitive(PrimitiveType.Cube, "Fan Switch Focus", fanSwitch.transform,
                new Vector3(0f, 0.04f, -0.07f), new Vector3(0.16f, 0.025f, 0.02f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f), false);
            guideFan = fanSwitch.transform;
            fanSwitch.AddComponent<HoodVentilationInteractable>().Initialise(this, fanLight);
            proceduralReferencePropCount++;
            var hoodLabel = CreateWorldLabel("Fume hood", hood,
                new Vector3(0f, 3.12f, -4.0f),
                Quaternion.Euler(0f, 180f, 0f),
                LabTheme.GraphiteInk,
                0.04f);
            LocalizeRoomSign(hoodLabel, "TỦ HÚT", "FUME HOOD");
        }

        private void BuildChemicalStorage(int side)
        {
            var label = side < 0 ? "Storage Left" : "Storage Right";
            var storage = new GameObject(label).transform;
            storage.SetParent(worldRoot, false);
            var x = side * 6.42f;
            var frame = GetMaterial("StorageFrame", LabTheme.GraphiteRaised, 0.4f, 0.4f);
            var shelf = GetMaterial("Shelf", LabTheme.Steel, 0.68f, 0.48f);

            CreatePrimitive(
                PrimitiveType.Cube,
                "Cabinet Back",
                storage,
                new Vector3(x, 1.55f, -0.9f),
                new Vector3(0.38f, 3.1f, 9.2f),
                frame,
                true);
            for (var row = 0; row < 4; row++)
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Shelf " + row,
                    storage,
                    new Vector3(x - side * 0.38f, 0.42f + row * 0.72f, -0.9f),
                    new Vector3(0.72f, 0.08f, 9.0f),
                    shelf,
                    true);
            }

            foreach (var z in new[] { -5.1f, 3.3f })
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Cabinet End",
                    storage,
                    new Vector3(x - side * 0.38f, 1.55f, z),
                    new Vector3(0.72f, 3.1f, 0.12f),
                    frame,
                    true);
            }

            var perSide = Mathf.CeilToInt(DesktopChemistryDatabase.AllChemicals.Count / 2f);
            var firstIndex = side < 0 ? 0 : perSide;
            var lastIndex = Mathf.Min(firstIndex + perSide, DesktopChemistryDatabase.AllChemicals.Count);
            for (var chemicalIndex = firstIndex; chemicalIndex < lastIndex; chemicalIndex++)
            {
                var localIndex = chemicalIndex - firstIndex;
                var chemical = DesktopChemistryDatabase.AllChemicals[chemicalIndex];
                var row = localIndex / 5;
                var column = localIndex % 5;
                var z = -2.5f + column * 0.8f;
                var position = new Vector3(x - side * 0.78f, 0.47f + row * 0.72f, z);
                BuildChemicalBottle(storage, chemical, position, side);
            }

            CreateRoomSign(
                side < 0 ? "KHO A · DUNG DỊCH VÀ MUỐI" : "KHO B · KIM LOẠI VÀ CHẤT OXI HÓA",
                side < 0 ? "SHELF A · SOLUTIONS AND SALTS" : "SHELF B · METALS AND OXIDIZERS",
                storage,
                new Vector3(x - side * 1.02f, 3.22f, -0.65f),
                Quaternion.Euler(0f, side < 0 ? -90f : 90f, 0f),
                new Vector2(4.95f, .38f), .030f);
        }

        private void BuildPeriodicTableWall()
        {
            var table = new GameObject("Interactive High School Periodic Table").transform;
            table.SetParent(worldRoot, false);
            var elements = HighSchoolPeriodicTable.All;
            CreatePrimitive(PrimitiveType.Cube, "Periodic Table Backing", table,
                new Vector3(0f, 1.80f, 5.61f), new Vector3(11.82f, 3.31f, .10f),
                GetMaterial("Periodic Table Backing", LabTheme.Graphite, 0f, .16f), false);
            CreateRoomSign(
                "BẢNG TUẦN HOÀN · " + elements.Count + " NGUYÊN TỐ",
                "PERIODIC TABLE · " + elements.Count + " ELEMENTS",
                table,
                new Vector3(0f, 3.24f, 5.52f),
                Quaternion.identity,
                new Vector2(4.2f, .27f), .025f);

            for (var index = 0; index < elements.Count; index++)
            {
                var element = elements[index];
                var displayGroup = element.Group <= 0 ? 4 : element.Group;
                var position = new Vector3(
                    -5.53f + (displayGroup - 1) * 0.65f,
                    2.88f - (element.Period - 1) * 0.43f,
                    5.50f);
                var categoryColour = HighSchoolPeriodicTable.CategoryColour(element.Category);
                var tile = CreatePrimitive(
                    PrimitiveType.Cube,
                    "Element " + element.AtomicNumber + " " + element.Symbol,
                    table,
                    position,
                    new Vector3(0.56f, 0.36f, 0.07f),
                    GetMaterial(
                        "ElementCategory_" + element.Category,
                        Color.Lerp(categoryColour, LabTheme.PaperRaised, .40f),
                        0f,
                        0.22f),
                    true);

                CreateWorldLabel(element.AtomicNumber.ToString(), table,
                    position + new Vector3(-.177f, .104f, -.041f), Quaternion.identity, LabTheme.Ink, .013f)
                    .fontStyle = FontStyle.Bold;
                CreateWorldLabel(element.Symbol, table,
                    position + new Vector3(0f, -.032f, -.041f), Quaternion.identity, LabTheme.Ink, .033f)
                    .fontStyle = FontStyle.Bold;

                var interaction = tile.AddComponent<ElementTileInteractable>();
                interaction.AtomicNumber = element.AtomicNumber;
                interaction.Initialise(this);
            }
        }

        private void BuildChemicalBottle(
            Transform parent,
            ChemicalDefinition chemical,
            Vector3 position,
            int wallSide)
        {
            BuildChemicalBottle(parent, chemical, position, wallSide, false);
        }

        private void BuildChemicalBottle(
            Transform parent,
            ChemicalDefinition chemical,
            Vector3 position,
            int wallSide,
            bool facePlayer)
        {
            var bottle = new GameObject("Bottle " + chemical.Formula);
            bottle.transform.SetParent(parent, false);
            bottle.transform.localPosition = position;

            var collider = bottle.AddComponent<CapsuleCollider>();
            collider.radius = 0.09f;
            collider.height = 0.34f;
            collider.center = new Vector3(0f, 0.17f, 0f);

            var glass = GetMaterial(
                "BottleGlass",
                LabTheme.WithAlpha(LabTheme.Glass, 0.3f),
                0f,
                0.9f,
                true);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Reagent Bottle Body",
                bottle.transform,
                new Vector3(0f, 0.115f, 0f),
                new Vector3(0.085f, 0.105f, 0.085f),
                glass,
                false);
            CreatePrimitive(
                PrimitiveType.Sphere,
                "Reagent Bottle Shoulder",
                bottle.transform,
                new Vector3(0f, 0.215f, 0f),
                new Vector3(0.088f, 0.042f, 0.088f),
                glass,
                false);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Reagent Bottle Neck",
                bottle.transform,
                new Vector3(0f, 0.255f, 0f),
                new Vector3(0.04f, 0.04f, 0.04f),
                glass,
                false);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Cap",
                bottle.transform,
                new Vector3(0f, 0.305f, 0f),
                new Vector3(0.048f, 0.022f, 0.048f),
                GetMaterial("BottleCap", LabTheme.Graphite, 0.12f, 0.34f),
                false);
            CreateChemicalContents(
                bottle.transform,
                chemical,
                new Vector3(0f, 0.105f, 0f),
                0.11f);

            var highlight = CreatePrimitive(
                PrimitiveType.Cylinder,
                "Focus Ring",
                bottle.transform,
                new Vector3(0f, 0.008f, 0f),
                new Vector3(0.12f, 0.004f, 0.12f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);

            var interactable = bottle.AddComponent<ChemicalBottleInteractable>();
            // Prefer the starter bottle on the bench over a duplicate on a shelf.
            if (facePlayer || !guideBottles.ContainsKey(chemical.Id))
                guideBottles[chemical.Id] = collider;
            interactable.ChemicalId = chemical.Id;
            interactable.Initialise(this, highlight);

            ModernLabArt.ReplaceBottle(bottle.transform,chemical.ModelKind);
            var labelOffset = facePlayer
                ? new Vector3(0f, 0.135f, 0.0472f)
                : new Vector3(-wallSide * 0.0472f, 0.135f, 0f);
            var labelRotation = facePlayer
                ? Quaternion.Euler(0f, 180f, 0f)
                : Quaternion.Euler(0f, wallSide < 0 ? -90f : 90f, 0f);
            var curvedFacing = facePlayer
                ? Quaternion.identity
                : Quaternion.Euler(0f, wallSide < 0 ? 90f : -90f, 0f);
            var labelPlate = CreatePrimitive(
                PrimitiveType.Cube,
                "Bottle Label Plate",
                bottle.transform,
                new Vector3(0f, 0.135f, 0f),
                Vector3.one,
                GetMaterial("BottleLabel", LabTheme.PaperRaised, 0f, 0.22f),
                false);
            ModernLabArt.ApplyCurvedLabelMesh(labelPlate, curvedFacing);
            var bottleLabel = CreateWorldLabel(
                chemical.Formula,
                bottle.transform,
                labelOffset,
                labelRotation,
                LabTheme.Ink,
                facePlayer ? 0.0095f : 0.0105f);
            FitFormulaLabel(bottleLabel, .068f);
        }

        private void BuildAnalysisBench()
        {
            var analysis = new GameObject("Analysis Bench").transform;
            analysis.SetParent(worldRoot, false);
            var top = GetMaterial("BenchTop", LabTheme.BenchTop, 0.04f, 0.5f);
            var dark = GetMaterial("Graphite", LabTheme.Graphite, 0.36f, 0.42f);

            CreatePrimitive(
                PrimitiveType.Cube,
                "Analysis Counter",
                analysis,
                new Vector3(5.35f, 0.92f, -2.5f),
                new Vector3(2.6f, 0.22f, 2.5f),
                top,
                true);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Microscope Base",
                analysis,
                new Vector3(5.1f, 1.12f, -2.65f),
                new Vector3(0.45f, 0.09f, 0.45f),
                dark,
                false);
            var arm = CreatePrimitive(
                PrimitiveType.Cube,
                "Microscope Arm",
                analysis,
                new Vector3(5.05f, 1.62f, -2.7f),
                new Vector3(0.15f, 0.9f, 0.16f),
                dark,
                false);
            arm.transform.rotation = Quaternion.Euler(0f, 0f, -18f);
            var eyepiece = CreatePrimitive(
                PrimitiveType.Cylinder,
                "Microscope Eyepiece",
                analysis,
                new Vector3(4.9f, 2.05f, -2.7f),
                new Vector3(0.13f, 0.3f, 0.13f),
                dark,
                false);
            eyepiece.transform.rotation = Quaternion.Euler(0f, 0f, 72f);

            var screen = CreatePrimitive(
                PrimitiveType.Cube,
                "Analysis Screen",
                analysis,
                new Vector3(5.8f, 1.72f, -2.65f),
                new Vector3(0.09f, 1.02f, 1.4f),
                dark,
                false);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Analysis Screen Signal",
                screen.transform,
                new Vector3(-0.052f, 0f, 0f),
                new Vector3(0.01f, 0.78f, 1.15f),
                GetMaterial("ScreenSignal", LabTheme.Accent, 0f, 0.55f),
                false);
            ProceduralLabPropFactory.CreateReagentRack(
                analysis,
                new Vector3(5.72f, 1.04f, -3.42f),
                Quaternion.identity,
                dark,
                GetMaterial("ReferenceClearGlass", LabTheme.WithAlpha(LabTheme.Glass, 0.24f), 0f, 0.9f, true),
                GetMaterial(
                    "ReferenceAmberGlass",
                    LabTheme.WithAlpha(new Color(0.43f, 0.21f, 0.08f), 0.64f),
                    0f,
                    0.82f,
                    true),
                GetMaterial("BottleCap", LabTheme.Graphite, 0.12f, 0.34f),
                GetMaterial("BottleLabel", LabTheme.PaperRaised, 0f, 0.24f));
            proceduralReferencePropCount++;

            var interaction = new GameObject("Analysis Interaction");
            interaction.transform.SetParent(analysis, false);
            interaction.transform.position = new Vector3(5.15f, 1.2f, -1.65f);
            var collider = interaction.AddComponent<BoxCollider>();
            collider.size = new Vector3(2.7f, 1.2f, 0.5f);
            var highlight = CreatePrimitive(
                PrimitiveType.Cube,
                "Analysis Focus",
                interaction.transform,
                new Vector3(0f, -0.5f, 0f),
                new Vector3(2.5f, 0.025f, 0.08f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);
            var interactable = interaction.AddComponent<AnalysisInteractable>();
            interactable.Initialise(this, highlight);
            deskDocuments = analysis.gameObject.AddComponent<LabDeskDocuments>();
            deskDocuments.Build(this);
        }

        private void BuildSink()
        {
            var sink = new GameObject("Sink Station").transform;
            sink.SetParent(worldRoot, false);
            var counter = GetMaterial("Bench", LabTheme.Bench, 0.08f, 0.44f);
            var metal = GetMaterial("Steel", LabTheme.Steel, 0.82f, 0.7f);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Sink Counter",
                sink,
                new Vector3(5.25f, 0.92f, 3.35f),
                new Vector3(2.9f, 0.24f, 2.2f),
                counter,
                true);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Sink Basin",
                sink,
                new Vector3(5.25f, 1.05f, 3.35f),
                new Vector3(1.5f, 0.08f, 1.05f),
                GetMaterial("SinkWater", LabTheme.WithAlpha(LabTheme.Glass, 0.72f), 0f, 0.88f, true),
                false);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Sink Tap",
                sink,
                new Vector3(5.25f, 1.48f, 4.05f),
                new Vector3(0.09f, 0.45f, 0.09f),
                metal,
                false);

            var interaction = new GameObject("Sink Interaction");
            interaction.transform.SetParent(sink, false);
            interaction.transform.position = new Vector3(5.25f, 1.2f, 2.45f);
            var collider = interaction.AddComponent<BoxCollider>();
            collider.size = new Vector3(2.8f, 1.2f, 0.45f);
            var highlight = CreatePrimitive(
                PrimitiveType.Cube,
                "Sink Focus",
                interaction.transform,
                new Vector3(0f, -0.5f, 0f),
                new Vector3(2.4f, 0.025f, 0.08f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);
            var interactable = interaction.AddComponent<SinkInteractable>();
            guideSink = collider;
            interactable.Initialise(this, highlight);
        }

        private void BuildSafetyEquipment()
        {
            var safety = new GameObject("Safety Equipment").transform;
            safety.SetParent(worldRoot, false);
            var safeMaterial = GetMaterial("Safe", LabTheme.Safe, 0.18f, 0.5f);
            var steel = GetMaterial("Steel", LabTheme.Steel, 0.82f, 0.7f);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Emergency Shower Pipe",
                safety,
                new Vector3(-5.25f, 1.65f, 4.95f),
                new Vector3(0.055f, 1.5f, 0.055f),
                steel,
                false);
            CreatePrimitive(
                PrimitiveType.Cylinder,
                "Emergency Shower Head",
                safety,
                new Vector3(-5.25f, 3.12f, 4.95f),
                new Vector3(0.28f, 0.06f, 0.28f),
                safeMaterial,
                false);
            var ppeDisplay = ProceduralLabPropFactory.CreatePpeDisplay(
                safety,
                new Vector3(-6.72f, 0.04f, 4.65f),
                Quaternion.Euler(0f, -90f, 0f),
                GetMaterial("PpeCabinet", LabTheme.GraphiteRaised, 0.4f, 0.4f),
                GetMaterial("HazmatSuit", new Color(0.94f, 0.72f, 0.16f), 0f, 0.36f),
                GetMaterial("HazmatDark", LabTheme.Graphite, 0.22f, 0.36f),
                GetMaterial("HazmatVisor", LabTheme.WithAlpha(LabTheme.Glass, 0.58f), 0f, 0.9f, true),
                safeMaterial);
            var ppeFocus = new GameObject("PPE Focus Outline");
            ppeFocus.transform.SetParent(ppeDisplay.transform, false);
            var focusMaterial = GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f);
            CreatePrimitive(
                PrimitiveType.Cube,
                "PPE Focus Top",
                ppeFocus.transform,
                new Vector3(0f, 2.16f, -0.22f),
                new Vector3(1.18f, 0.025f, 0.025f),
                focusMaterial,
                false);
            CreatePrimitive(
                PrimitiveType.Cube,
                "PPE Focus Bottom",
                ppeFocus.transform,
                new Vector3(0f, 0.04f, -0.22f),
                new Vector3(1.18f, 0.025f, 0.025f),
                focusMaterial,
                false);
            foreach (var focusX in new[] { -0.58f, 0.58f })
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "PPE Focus Side",
                    ppeFocus.transform,
                    new Vector3(focusX, 1.1f, -0.22f),
                    new Vector3(0.025f, 2.1f, 0.025f),
                    focusMaterial,
                    false);
            }
            respiratorStation = ppeDisplay.AddComponent<RespiratorStationInteractable>();
            respiratorStation.Initialise(this, ppeFocus);
            proceduralReferencePropCount++;
            CreateRoomSign(
                "BẢO HỘ · VÒI TẮM KHẨN CẤP", "PPE · EMERGENCY SHOWER",
                safety,
                new Vector3(-6.80f, 2.71f, 4.72f),
                Quaternion.Euler(0f, -90f, 0f),
                new Vector2(2.30f, .38f), .025f);

            // Center the text on the aisle-facing part of the baked plaque, ahead of the periodic table backing.
            var showerSign = CreateWorldLabel("Safety shower", safety, new Vector3(-3.686f, 2.55f, 5.35f),
                Quaternion.Euler(0f, -90f, 0f), Color.white, .018f);
            LocalizeRoomSign(showerSign, "VÒI TẮM\nKHẨN CẤP", "SAFETY\nSHOWER");
        }

        private void BuildCeilingLights()
        {
            var lightMaterial = GetMaterial("CeilingLight", LabTheme.PaperRaised, 0f, 0.82f);
            for (var xIndex = -1; xIndex <= 1; xIndex++)
            {
                for (var zIndex = -1; zIndex <= 1; zIndex++)
                {
                    var position = new Vector3(xIndex * 4f, 3.46f, zIndex * 3.6f);
                    CreatePrimitive(
                        PrimitiveType.Cube,
                        "Ceiling Panel",
                        worldRoot,
                        position,
                        new Vector3(2.1f, 0.08f, 0.62f),
                        lightMaterial,
                        false);
                    var pointObject = new GameObject("Ceiling Point Light");
                    pointObject.transform.SetParent(worldRoot, false);
                    pointObject.transform.position = position + Vector3.down * 0.22f;
                    var point = pointObject.AddComponent<Light>();
                    point.type = LightType.Point;
                    point.color = new Color(0.98f, 0.99f, 1.0f);
                    point.intensity = 0.34f;
                    point.range = 6.0f;
                    point.shadows = LightShadows.None;
                    point.renderMode = LightRenderMode.ForceVertex;
                }
            }

            var sunObject = new GameObject("Laboratory Sun");
            sunObject.transform.SetParent(worldRoot, false);
            sunObject.transform.rotation = Quaternion.Euler(44f, -34f, 0f);
            var sun = sunObject.AddComponent<Light>();
            sun.type = LightType.Directional;
            sun.color = new Color(1.0f, 0.96f, 0.90f);
            sun.intensity = 1.05f;
            sun.shadows = LightShadows.Soft;
            sun.shadowStrength = 0.58f;
            sun.shadowBias = 0.018f;
            sun.shadowNormalBias = 0.25f;
        }

        private void BuildTestTubeRack(Transform parent, Vector3 position)
        {
            var rack = new GameObject("Test Tube Rack").transform;
            rack.SetParent(parent, false);
            rack.localPosition = position;
            var rackCollider = rack.gameObject.AddComponent<BoxCollider>();
            rackCollider.center = new Vector3(0f, 0.10f, 0f);
            rackCollider.size = new Vector3(0.58f, 0.22f, 0.19f);
            var frame = GetMaterial("Graphite", LabTheme.Graphite, 0.36f, 0.42f);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Rack Base",
                rack,
                Vector3.zero,
                new Vector3(0.55f, 0.025f, 0.16f),
                frame,
                false);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Rack Upper Rail",
                rack,
                new Vector3(0f, 0.112f, 0f),
                new Vector3(0.55f, 0.025f, 0.14f),
                frame,
                false);
            foreach (var x in new[] { -0.26f, 0.26f })
            {
                CreatePrimitive(
                    PrimitiveType.Cube,
                    "Rack Support",
                    rack,
                    new Vector3(x, 0.06f, 0f),
                    new Vector3(0.025f, 0.12f, 0.16f),
                    frame,
                    false);
            }

            for (var index = 0; index < 4; index++)
            {
                var x = -0.18f + index * 0.12f;
                var tube = InstantiateApprovedModel(
                    TestTubeModelResource,
                    "Test Tube " + index,
                    rack,
                    new Vector3(x, 0.014f, 0f),
                    Quaternion.identity,
                    Vector3.one);
                if (tube == null)
                {
                    CreatePrimitive(
                        PrimitiveType.Cylinder,
                        "Test Tube Fallback " + index,
                        rack,
                        new Vector3(x, 0.089f, 0f),
                        new Vector3(0.012f, 0.075f, 0.012f),
                        GetMaterial(
                            "BottleGlass",
                            LabTheme.WithAlpha(LabTheme.Glass, 0.3f),
                            0f,
                            0.9f,
                            true),
                        false);
                }
            }
            rack.gameObject.AddComponent<TestTubeRackInteractable>().Initialise(this);
        }

        private void BuildHotplate(Transform parent, Vector3 position)
        {
            var plate = ProceduralLabPropFactory.CreateHotplateStirrer(
                parent,
                position,
                GetMaterial("Graphite", LabTheme.Graphite, 0.36f, 0.42f),
                GetMaterial("SteelDark", LabTheme.SteelDark, 0.84f, 0.62f),
                GetMaterial("HotplateDisplay", new Color(0.05f, 0.09f, 0.10f), 0.1f, 0.58f),
                GetMaterial("HotplateAccent", LabTheme.Accent, 0f, 0.62f));
            proceduralReferencePropCount++;
            var interactable = plate.AddComponent<ThermalControlInteractable>();
            interactable.Station = LabStation.Workbench;
            interactable.Initialise(this);
        }

        private void BuildVessel(Transform parent, LabStation station, Vector3 worldPosition)
        {
            var vessel = new GameObject(station == LabStation.FumeHood ? "Fume Hood Vessel" : "Workbench Vessel");
            vessel.transform.SetParent(parent, false);
            vessel.transform.position = worldPosition;
            var collider = vessel.AddComponent<BoxCollider>();
            collider.size = new Vector3(0.42f, 0.46f, 0.42f);
            collider.center = new Vector3(0f, 0.19f, 0f);

            var glass = InstantiateApprovedModel(
                ErlenmeyerModelResource,
                "Erlenmeyer Reaction Flask",
                vessel.transform,
                new Vector3(0f, 0.012f, 0f),
                Quaternion.identity,
                Vector3.one);
            if (glass == null)
            {
                CreatePrimitive(
                    PrimitiveType.Cylinder,
                    "Reaction Flask Fallback",
                    vessel.transform,
                    new Vector3(0f, 0.092f, 0f),
                    new Vector3(0.075f, 0.08f, 0.075f),
                    GetMaterial(
                        "BeakerGlass",
                        LabTheme.WithAlpha(LabTheme.Glass, 0.26f),
                        0f,
                        0.92f,
                        true),
                    false);
            }

            var highlight = CreatePrimitive(
                PrimitiveType.Cylinder,
                "Vessel Focus",
                vessel.transform,
                new Vector3(0f, 0.002f, 0f),
                new Vector3(0.17f, 0.005f, 0.17f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);
            var interactable = vessel.AddComponent<VesselInteractable>();
            interactable.Station = station;
            interactable.Initialise(this, highlight);

            vesselVisuals[station] = new VesselReactionVisual(vessel.transform, station == LabStation.FumeHood);
        }

        private void BuildSamplePreparationSurface(
            Transform parent,
            LabStation station,
            Vector3 worldPosition)
        {
            var root = new GameObject(
                station == LabStation.FumeHood
                    ? "Fume Hood Sample Preparation Tray"
                    : "Workbench Sample Preparation Tray");
            root.transform.SetParent(parent, false);
            root.transform.position = worldPosition;

            var collider = root.AddComponent<BoxCollider>();
            collider.center = new Vector3(0f, 0.06f, 0f);
            collider.size = new Vector3(0.86f, 0.14f, 0.58f);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Preparation Mat",
                root.transform,
                new Vector3(0f, 0.015f, 0f),
                new Vector3(0.78f, 0.03f, 0.5f),
                GetMaterial("PreparationMat", new Color(0.14f, 0.20f, 0.22f), 0.18f, 0.36f),
                false);
            CreatePrimitive(
                PrimitiveType.Cube,
                "Preparation Mat Accent",
                root.transform,
                new Vector3(0f, 0.038f, 0.245f),
                new Vector3(0.78f, 0.018f, 0.02f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);
            var focus = CreatePrimitive(
                PrimitiveType.Cube,
                "Preparation Mat Focus",
                root.transform,
                new Vector3(0f, 0.034f, 0f),
                new Vector3(0.84f, 0.012f, 0.56f),
                GetMaterial("Focus", LabTheme.Focus, 0f, 0.66f),
                false);

            var visualRoot = new GameObject("Placed Sample Visual").transform;
            visualRoot.SetParent(root.transform, false);
            visualRoot.localPosition = new Vector3(0f, 0.032f, 0f);
            visualRoot.gameObject.SetActive(false);
            stagedSampleVisualRoots[station] = visualRoot;

            var interactable = root.AddComponent<SamplePreparationInteractable>();
            interactable.Station = station;
            interactable.Initialise(this, focus);
        }

        private void BuildTransfers()
        {
            var steel = GetMaterial("Steel", LabTheme.Steel, .82f, .7f);
            var teal = GetMaterial("Dosing clamp", new Color(.04f, .39f, .43f), .25f, .52f);
            foreach (var station in ReactionStations)
                transfers.Add(station, new SampleTransferVisual(station, stagedSampleVisualRoots[station],
                    vesselVisuals[station], audioSystem, PlayReactionEffect, steel, teal));

            // Coordinates are relative to the authored Sink (nozzle and basin in metres).
            var sink = worldRoot.Find("Sink Station/Authored Sink");
            tap = new GameObject("Tap outlet").transform;
            tap.SetParent(sink != null ? sink : worldRoot, false);
            tap.localPosition = new Vector3(0f, 1.307f, .22f);
            if (sink == null) tap.position = new Vector3(5.25f, 1.307f, 3.57f);
            rinse = new LabFlowVisual(tap, Vector3.zero, true);
            rinse.Begin(GetMaterial("Running water", new Color(.66f, .89f, .97f, .73f), .06f, .95f, true),
                false, -.53f, .78f);
        }

        private void StopRinse()
        {
            rinseTime = -1f;
            rinse.Hide();
        }

        private void BuildPlayer()
        {
            var playerObject = new GameObject("First Person Chemist");
            playerObject.transform.SetParent(transform, false);
            playerObject.transform.position = new Vector3(.38f, .02f, 2.72f);
            var heading = Vector3.ProjectOnPlane(starterBottleAim - playerObject.transform.position, Vector3.up);
            playerObject.transform.rotation = Quaternion.LookRotation(heading);

            var character = playerObject.AddComponent<CharacterController>();
            character.height = 1.82f;
            character.radius = 0.32f;
            character.center = new Vector3(0f, 0.91f, 0f);
            character.stepOffset = 0.28f;
            character.slopeLimit = 50f;

            var cameraObject = new GameObject("Chemist Camera");
            cameraObject.transform.SetParent(playerObject.transform, false);
            cameraObject.transform.localPosition = new Vector3(0f, 1.63f, 0f);
            cameraObject.transform.LookAt(starterBottleAim);
            var camera = cameraObject.AddComponent<Camera>();
            camera.fieldOfView = 66f;
            camera.nearClipPlane = 0.03f;
            camera.farClipPlane = 70f;
            camera.clearFlags = CameraClearFlags.SolidColor;
            camera.backgroundColor = new Color(0.76f, 0.85f, 0.92f);
            camera.allowHDR = true;
            camera.allowMSAA = true;
            camera.allowDynamicResolution = false;
            camera.depthTextureMode = DepthTextureMode.DepthNormals;
            cameraObject.AddComponent<LabPostProcessing>();
            cameraObject.AddComponent<AudioListener>();

            var hands = BuildChemistHands(cameraObject.transform);
            player = playerObject.AddComponent<FirstPersonChemistController>();
            player.Initialise(this, camera, hands);
        }

        private Transform BuildChemistHands(Transform cameraTransform)
        {
            var root = new GameObject("POV Chemist Arms").transform;
            root.SetParent(cameraTransform, false);
            root.localPosition = new Vector3(0f, -0.52f, 0.83f);

            var coat = GetMaterial("Coat", LabTheme.Coat, 0f, 0.32f);
            var glove = GetMaterial("Glove", LabTheme.Glove, 0f, 0.29f);

            BuildArm(root, "Left Arm", new Vector3(-0.31f, -0.045f, -0.03f), -16f, coat, glove);
            var right = BuildArm(root, "Right Arm", new Vector3(0.32f, -0.03f, 0f), 14f, coat, glove);

            heldSampleRoot = new GameObject("Held Sample").transform;
            heldSampleRoot.SetParent(right, false);
            heldSampleRoot.localPosition = ChemistGrip.Anchor;
            heldSampleRoot.localRotation = Quaternion.Euler(0f, 27f, 0f);
            heldSampleRoot.gameObject.SetActive(false);
            return root;
        }

        private Transform BuildArm(
            Transform parent,
            string name,
            Vector3 localPosition,
            float roll,
            Material coat,
            Material glove)
        {
            var arm = new GameObject(name).transform;
            arm.SetParent(parent, false);
            arm.localPosition = localPosition;
            // Subtle ergonomic inward wrist rotation so gloved palms cradle equipment naturally
            arm.localRotation = Quaternion.Euler(14f, roll < 0f ? 26f : -32f, roll);

            var sleeve = CreatePrimitive(
                PrimitiveType.Capsule,
                "Lab Coat Sleeve",
                arm,
                new Vector3(0f, -0.08f, 0.03f),
                new Vector3(0.12f, 0.28f, 0.12f),
                coat,
                false);
            sleeve.transform.localRotation = Quaternion.Euler(0f, 0f, -roll * 0.28f);
            CreatePrimitive(
                PrimitiveType.Sphere,
                "Nitrile Glove",
                arm,
                new Vector3(0f, 0.2f, 0.02f),
                new Vector3(0.13f, 0.085f, 0.16f),
                glove,
                false);
            CreatePrimitive(
                PrimitiveType.Sphere,
                "Glove Thumb",
                arm,
                new Vector3(roll < 0f ? 0.08f : -0.08f, 0.18f, 0.035f),
                new Vector3(0.055f, 0.045f, 0.09f),
                glove,
                false);
            ModernLabArt.InstallChemistArm(arm, roll < 0f);
            return arm;
        }

        private SynthesizedBatch GetSelectedBatch()
        {
            return synthesizedInventory == null || string.IsNullOrWhiteSpace(selectedBatchId)
                ? null
                : synthesizedInventory.Find(selectedBatchId);
        }

        private void UpdateHeldSample()
        {
            guideDirty = true;
            if (heldBottle != null)
            {
                heldBottle.gameObject.SetActive(false);
                Destroy(heldBottle.gameObject);
                heldBottle = null;
            }
            heldSampleRoot.gameObject.SetActive(selectedChemical != null);
            player.PlayReach(selectedChemical != null);
            if (selectedChemical == null) return;

            var model = ModernLabArt.Attach(heldSampleRoot, "ReagentBottle", ChemistGrip.BottleOffset);
            if (model == null) return;
            heldBottle = model.transform;
            var contents = new GameObject("Measured contents").transform;
            contents.SetParent(heldBottle, false);
            CreateChemicalContents(contents, selectedChemical, new Vector3(0f, .058f, 0f), .11f);
            var labelPlate = CreatePrimitive(PrimitiveType.Cube, "Sample formula label", heldBottle,
                new Vector3(0f, .135f, 0f), Vector3.one,
                GetMaterial("BottleLabel", LabTheme.PaperRaised, 0f, .22f), false);
            ModernLabArt.ApplyCurvedLabelMesh(labelPlate, Quaternion.Euler(0f, 180f, 0f));
            var label = CreateWorldLabel(selectedChemical.Formula, heldBottle, new Vector3(0f, .135f, -.0472f),
                Quaternion.identity, LabTheme.Ink, .0088f);
            FitFormulaLabel(label, .068f);
        }

        private static void FitFormulaLabel(TextMesh label,float width)
        {
            // Hydrate notation remains universal, with line wrapping at the dot.
            label.text=label.text.Replace("·","·\n");
            label.font.RequestCharactersInTexture(label.text,label.fontSize);
            var maximumAdvance=0f;
            foreach(var line in label.text.Split('\n'))
            {
                var advance=0f;
                foreach(var character in line)
                    if(label.font.GetCharacterInfo(character,out var info,label.fontSize)) advance+=info.advance;
                maximumAdvance=Mathf.Max(maximumAdvance,advance);
            }
            if(maximumAdvance>0f) label.characterSize=Mathf.Min(label.characterSize,width*10f/maximumAdvance);
        }

        private void CreateChemicalContents(
            Transform parent,
            ChemicalDefinition chemical,
            Vector3 centre,
            float scale)
        {
            var material = GetChemicalMaterial(chemical);
            if (chemical.ModelKind == ChemicalModelKind.Liquid)
            {
                CreatePrimitive(
                    PrimitiveType.Cylinder,
                    chemical.Formula + " Liquid",
                    parent,
                    centre,
                    new Vector3(scale * 0.68f, scale * 0.42f, scale * 0.68f),
                    material,
                    false);
                return;
            }

            if (chemical.ModelKind == ChemicalModelKind.Metal)
            {
                for (var index = 0; index < 5; index++)
                {
                    var pellet = CreatePrimitive(
                        PrimitiveType.Cylinder,
                        chemical.Formula + " Metal " + index,
                        parent,
                        centre + new Vector3(
                            ((index % 2) - 0.5f) * scale * 0.28f,
                            (index / 2) * scale * 0.12f - scale * 0.16f,
                            ((index % 3) - 1f) * scale * 0.1f),
                        Vector3.one * scale * 0.14f,
                        material,
                        false);
                    pellet.transform.localRotation = Quaternion.Euler(90f, index * 31f, 0f);
                }

                return;
            }

            if (chemical.ModelKind == ChemicalModelKind.Powder)
            {
                for (var index = 0; index < 8; index++)
                {
                    CreatePrimitive(
                        PrimitiveType.Sphere,
                        chemical.Formula + " Powder " + index,
                        parent,
                        centre + new Vector3(
                            Mathf.Sin(index * 2.7f) * scale * 0.24f,
                            -scale * 0.2f + (index % 3) * scale * 0.07f,
                            Mathf.Cos(index * 1.9f) * scale * 0.18f),
                        Vector3.one * scale * 0.09f,
                        material,
                        false);
                }

                return;
            }

            for (var index = 0; index < 7; index++)
            {
                var crystal = CreatePrimitive(
                    PrimitiveType.Cube,
                    chemical.Formula + " Crystal " + index,
                    parent,
                    centre + new Vector3(
                        Mathf.Sin(index * 2.2f) * scale * 0.22f,
                        -scale * 0.17f + (index % 3) * scale * 0.12f,
                        Mathf.Cos(index * 1.7f) * scale * 0.16f),
                    new Vector3(scale * 0.12f, scale * 0.18f, scale * 0.11f),
                    material,
                    false);
                crystal.transform.localRotation = Quaternion.Euler(index * 17f, index * 29f, index * 11f);
            }
        }

        private VesselReactionLifecycle GetVesselLifecycle(LabStation station)
        {
            VesselReactionLifecycle lifecycle;
            if (!vesselLifecycles.TryGetValue(station, out lifecycle))
            {
                lifecycle = new VesselReactionLifecycle();
                vesselLifecycles[station] = lifecycle;
            }
            return lifecycle;
        }

        private bool EnsureVesselAcceptsChanges(LabStation station)
        {
            if (catastrophes.Broken(station))
            {
                hud.ShowTransient(LabLocalization.Text("Trạm đã hỏng. Dùng bồn rửa để dọn và thay bình.",
                    "Station damaged. Use the sink to clean up and replace the vessel."), true);
                return false;
            }
            if (!GetVesselLifecycle(station).RequiresCleanup)
            {
                return true;
            }
            hud.ShowTransient(LabLocalization.Text(
                "Bình đã phản ứng. Thu sản phẩm nếu có, rồi dọn ở bồn rửa trước thí nghiệm tiếp theo.",
                "This vessel has reacted. Collect the product if available, then clean up at the sink before another experiment."), true);
            audioSystem.PlayError();
            return false;
        }

        private void ApplyCommittedReaction(LabStation station, ReactionOutcome outcome, bool soundOnContact = false)
        {
            committedReactionCount++;
            var incident = labSafety.Apply(outcome, station);
            outcome.Station = station;
            outcome.ExtractionVerified = station == LabStation.FumeHood && labSafety.FumeHoodFanOn && labSafety.GasTrapConnected;
            outcome.ProtectiveEquipmentVerified = labSafety.RespiratorEquipped;
            outcome.Controlled = incident.Controlled && !outcome.SafetyViolation;
            outcome.HealthSafe = incident.HealthLost <= .0001f && outcome.Controlled;
            outcome.SafetyCheckpoint = labSafety.IncidentCount;
            outcome.HealthCheckpoint = labSafety.Health;
            if (outcome.Hazard != null)
                catastrophes.ObserveAirRelease(station, outcome.Hazard.Kind, outcome.ExtractionVerified);
            if (!outcome.OrganicLab) progression.RecordReaction(outcome);
            SaveOperations();
            hud.SetSafetySystem(labSafety);
            if (!soundOnContact) PlayReactionEffect(station, outcome);
            StartReactionPresentation(station, outcome);
            if (!incident.Controlled)
            {
                hud.ShowTransient(incident.Title + " · " + incident.Message, true);
                audioSystem.PlayHazardAlarm();
            }
            else
            {
                hud.ShowTransient(LabLocalization.Text("Đã ghi nhận phản ứng  ·  V xem chi tiết", "Reaction recorded  ·  V for details"));
            }
            if (outcome.Reaction != null
                && string.Equals(outcome.Reaction.Id, MissionReactionId, StringComparison.Ordinal))
            {
                missionComplete = true;
            }
            RefreshGuidance();
        }

        private void RefreshGuidance()
        {
            deskDocuments?.Refresh(progression?.PinnedObjective, economy.Receipts);
            if (progression != null && progression.CampaignIndex > lastKnownCampaignIndex)
            {
                lastKnownCampaignIndex = progression.CampaignIndex;
                audioSystem?.PlayMissionComplete();
            }
            guideDirty = true;
            hud.RefreshOperations();
            hud.RefreshLobbySummary();
        }

        private bool RefreshOutcome(LabStation station)
        {
            List<VesselAddition> additions;
            ReactionEnvironment environment;
            if (!vesselAdditions.TryGetValue(station, out additions)
                || !vesselEnvironments.TryGetValue(station, out environment))
            {
                return false;
            }

            bool committedNow;
            currentOutcome = GetVesselLifecycle(station).Advance(additions, station, environment, out committedNow);
            UpdateVesselVisual(station, additions, currentOutcome);
            AssessStationRisk(station, currentOutcome, additions, environment);
            currentVesselStation = station;
            hud.SetVessel(additions, currentOutcome, station);
            hud.SetTemperature(currentOutcome.TemperatureC);
            hud.SetSafety(!currentOutcome.SafetyViolation, currentOutcome.Safety);
            hud.SetSafetySystem(labSafety);
            if (committedNow)
            {
                ApplyCommittedReaction(station, currentOutcome);
            }
            return committedNow;
        }

        private void UpdateVesselVisual(
            LabStation station, IReadOnlyList<VesselAddition> additions, ReactionOutcome outcome)
        {
            transfers[station].EndPour(discard: outcome == null);
            if (vesselVisuals.TryGetValue(station, out var visual))
                visual.SetOutcome(outcome, additions.Count);
        }

        private void PlayReactionEffect(LabStation station, ReactionOutcome outcome)
        {
            if (audioSystem != null && vesselVisuals.TryGetValue(station, out var visual))
            {
                audioSystem.PlayReaction(outcome.Effect, visual.Root.position,
                    outcome.TemperatureC - BaselineTemperatureC);
            }
        }

        private void StartReactionPresentation(LabStation station, ReactionOutcome outcome)
        {
            if (outcome == null || outcome.Status != ReactionStatus.Reaction)
            {
                return;
            }

            if (reactionPresentation != null)
            {
                StopCoroutine(reactionPresentation);
            }

            reactionPresentation = StartCoroutine(ShowReactionPresentation(station, outcome));
        }

        private IEnumerator ShowReactionPresentation(LabStation station, ReactionOutcome outcome)
        {
            reactionCameraActive = true;
            skipReactionCamera = false;
            hud.ShowReactionPresentation(outcome, station);

            var camera = player == null ? null : player.ViewCamera;
            VesselReactionVisual visual;
            if (camera == null || !vesselVisuals.TryGetValue(station, out visual) || visual.Root == null)
            {
                yield return WaitForReactionPresentation(2.8f);
                FinishReactionPresentation();
                yield break;
            }

            player.SetCinematicMode(true);
            var startLocalPosition = camera.transform.localPosition;
            var startLocalRotation = camera.transform.localRotation;
            var startFov = camera.fieldOfView;

            if (!LabAccessibility.ReducedMotion)
            {
                var vesselPosition = visual.Root.position;
                var pouring = transfers[station].IsPouring;
                if (pouring)
                {
                    // Keep the bottle, lip and liquid in frame until the last drops.
                    hud.SetEquationVisibility(0f);
                    yield return MoveReactionCamera(camera, vesselPosition + new Vector3(.29f, .415f, .60f),
                        vesselPosition + new Vector3(-.056f, .202f, 0f), 46f, .54f);
                    yield return WaitForReactionPresentation(.28f);
                }
                var surface = VesselContentsGeometry.SurfaceForVolume((float)outcome.VolumeLitres);
                // Keep the 0.18 m flask and its rim below the equation band, even at low fill.
                var focus = vesselPosition + Vector3.up * (.134f + surface * .03f);
                yield return MoveReactionCamera(camera, focus + new Vector3(.17f, .15f, .40f),
                    focus, 42f, pouring ? .56f : .65f, revealBoard: pouring);
                yield return WaitForReactionPresentation(2.25f);
                if (!skipReactionCamera)
                {
                    yield return RestoreReactionCamera(
                        camera,
                        startLocalPosition,
                        startLocalRotation,
                        startFov,
                        0.46f);
                }
            }
            else
            {
                yield return WaitForReactionPresentation(2.8f);
            }

            camera.transform.localPosition = startLocalPosition;
            camera.transform.localRotation = startLocalRotation;
            camera.fieldOfView = startFov;
            FinishReactionPresentation();
        }

        private IEnumerator MoveReactionCamera(
            Camera camera,
            Vector3 targetPosition,
            Vector3 focus,
            float targetFov,
            float duration,
            bool revealBoard = false)
        {
            var startPosition = camera.transform.position;
            var startRotation = camera.transform.rotation;
            var startFov = camera.fieldOfView;
            var targetRotation = Quaternion.LookRotation(focus - targetPosition, Vector3.up);
            var elapsed = 0f;
            while (elapsed < duration && !skipReactionCamera)
            {
                if (LabAccessibility.ReducedMotion) { skipReactionCamera = true; yield break; }
                elapsed += Time.deltaTime;
                var t = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(elapsed / duration));
                if (revealBoard) hud.SetEquationVisibility(Mathf.SmoothStep(0f, 1f, t * 1.6f));
                camera.transform.position = Vector3.Lerp(startPosition, targetPosition, t);
                camera.transform.rotation = Quaternion.Slerp(startRotation, targetRotation, t);
                camera.fieldOfView = Mathf.Lerp(startFov, targetFov, t);
                yield return null;
            }
        }

        private IEnumerator RestoreReactionCamera(
            Camera camera,
            Vector3 targetLocalPosition,
            Quaternion targetLocalRotation,
            float targetFov,
            float duration)
        {
            var startPosition = camera.transform.localPosition;
            var startRotation = camera.transform.localRotation;
            var startFov = camera.fieldOfView;
            var elapsed = 0f;
            while (elapsed < duration && !skipReactionCamera)
            {
                if (LabAccessibility.ReducedMotion) { skipReactionCamera = true; yield break; }
                elapsed += Time.deltaTime;
                var t = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(elapsed / duration));
                camera.transform.localPosition = Vector3.Lerp(startPosition, targetLocalPosition, t);
                camera.transform.localRotation = Quaternion.Slerp(startRotation, targetLocalRotation, t);
                camera.fieldOfView = Mathf.Lerp(startFov, targetFov, t);
                yield return null;
            }
        }

        private IEnumerator WaitForReactionPresentation(float duration)
        {
            var elapsed = 0f;
            while (elapsed < duration && !skipReactionCamera)
            {
                elapsed += Time.deltaTime;
                yield return null;
            }
        }

        private void FinishReactionPresentation()
        {
            hud.HideReactionPresentation();
            if (player != null)
            {
                player.SetCinematicMode(false);
            }

            reactionCameraActive = false;
            skipReactionCamera = false;
            reactionPresentation = null;
        }

        private Vector3 GetVesselPosition(LabStation station)
        {
            VesselReactionVisual visual;
            return vesselVisuals.TryGetValue(station, out visual) && visual.Root != null
                ? visual.Root.position
                : Vector3.zero;
        }

        private bool EnsureCanOperateVesselStation(LabStation station, string operation)
        {
            if (CanOperateVesselStation(station))
            {
                return true;
            }

            if (hud != null)
            {
                hud.ShowTransient(
                    LabLocalization.Text("Không thể " + operation + " từ xa. Hãy đứng cạnh bình trên bàn hoặc trong tủ hút.",
                        "Out of reach. Move closer to the vessel at the bench or fume hood."),
                    true);
            }

            if (audioSystem != null)
            {
                audioSystem.PlayError();
            }

            return false;
        }

        private LabStation GetZone(Vector3 position)
        {
            if (position.z < -3.35f)
            {
                return LabStation.FumeHood;
            }

            if (position.x < -4.75f || (position.x > 4.75f && position.z < 0.7f))
            {
                return LabStation.Storage;
            }

            if (position.x > 4.15f && position.z > 1.7f)
            {
                return LabStation.Sink;
            }

            if (position.x > 4.15f)
            {
                return LabStation.Analysis;
            }

            return LabStation.Workbench;
        }

        private GameObject CreatePrimitive(
            PrimitiveType type,
            string name,
            Transform parent,
            Vector3 position,
            Vector3 scale,
            Material material,
            bool keepCollider)
        {
            var instance = GameObject.CreatePrimitive(type);
            instance.name = name;
            instance.transform.SetParent(parent, false);
            instance.transform.localPosition = position;
            instance.transform.localScale = scale;
            var renderer = instance.GetComponent<Renderer>();
            if (renderer != null)
            {
                renderer.sharedMaterial = material;
                renderer.shadowCastingMode = material.renderQueue >= 3000
                    ? UnityEngine.Rendering.ShadowCastingMode.Off
                    : UnityEngine.Rendering.ShadowCastingMode.On;
                renderer.receiveShadows = material.renderQueue < 3000;
            }

            if (!keepCollider)
            {
                var collider = instance.GetComponent<Collider>();
                if (collider != null)
                {
                    collider.enabled = false;
                    Destroy(collider);
                }
            }

            return instance;
        }

        private static GameObject InstantiateApprovedModel(
            string resourcePath,
            string name,
            Transform parent,
            Vector3 localPosition,
            Quaternion localRotation,
            Vector3 localScale)
        {
            var template = Resources.Load<GameObject>(resourcePath);
            if (template == null)
            {
                return null;
            }

            var instance = Instantiate(template, parent, false);
            instance.name = name;
            instance.transform.localPosition = localPosition;
            instance.transform.localRotation = localRotation;
            instance.transform.localScale = localScale;
            return instance;
        }

        private void CreateRoomSign(string vietnamese, string english, Transform parent,
            Vector3 position, Quaternion rotation, Vector2 size, float textSize)
        {
            var sign = new GameObject("Room Sign " + english).transform;
            sign.SetParent(parent, false);
            sign.SetLocalPositionAndRotation(position, rotation);
            CreatePrimitive(PrimitiveType.Cube, "Sign Backing", sign, Vector3.zero,
                new Vector3(size.x, size.y, .06f), GetMaterial("Room Sign", LabTheme.Graphite, 0f, .16f), false);
            var label = CreateWorldLabel(english, sign,
                new Vector3(0f, 0f, -.036f), Quaternion.identity, LabTheme.GraphiteInk, textSize);
            LocalizeRoomSign(label, vietnamese, english);
        }

        private void LocalizeRoomSign(TextMesh label, string vietnamese, string english)
        {
            label.text = LabLocalization.Text(vietnamese, english);
            label.fontStyle = FontStyle.Bold;
            roomSigns.Add((label, vietnamese, english));
        }

        private TextMesh CreateWorldLabel(
            string content,
            Transform parent,
            Vector3 position,
            Quaternion rotation,
            Color colour,
            float characterSize)
        {
            if (worldLabelFont == null)
            {
                worldLabelFont = LabTheme.CreateBodyFont(24);
                var ink = Resources.Load<Material>("Art/Studio/WorldInk");
                if (ink != null)
                {
                    worldLabelInk = new Material(ink);
                    UpdateWorldLabelAtlas(worldLabelFont);
                    Font.textureRebuilt += UpdateWorldLabelAtlas;
                }
            }
            var label = new GameObject("Label " + content);
            label.transform.SetParent(parent, false);
            label.transform.localPosition = position;
            label.transform.localRotation = rotation;
            var text = label.AddComponent<TextMesh>();
            text.text = content;
            text.font = worldLabelFont;
            text.fontSize = 48;
            text.characterSize = characterSize;
            text.anchor = TextAnchor.MiddleCenter;
            text.alignment = TextAlignment.Center;
            text.color = colour;
            var renderer = label.GetComponent<MeshRenderer>();
            renderer.sharedMaterial = worldLabelInk != null ? worldLabelInk : worldLabelFont.material;
            return text;
        }

        private void UpdateWorldLabelAtlas(Font font)
        {
            if (font == worldLabelFont) worldLabelInk.mainTexture = font.material.mainTexture;
        }

        private Material GetChemicalMaterial(ChemicalDefinition chemical)
        {
            var key = "Chemical_" + chemical.Id;
            Material material;
            if (materials.TryGetValue(key, out material))
            {
                return material;
            }

            var colour = chemical.ModelColour;
            colour.a = chemical.Transparent ? 0.68f : 1f;
            material = CreateMaterial(
                key,
                colour,
                chemical.Metallic,
                chemical.Smoothness,
                chemical.Transparent);
            materials[key] = material;
            return material;
        }

        private Material GetMaterial(
            string key,
            Color colour,
            float metallic,
            float smoothness,
            bool transparent = false)
        {
            Material material;
            if (materials.TryGetValue(key, out material))
            {
                return material;
            }

            var authored = ModernLabArt.MaterialFor(key);
            material = authored == null
                ? CreateMaterial(key, colour, metallic, smoothness, transparent)
                : new Material(authored);
            materials[key] = material;
            return material;
        }

        private static Material CreateMaterial(
            string name,
            Color colour,
            float metallic,
            float smoothness,
            bool transparent)
        {
            var template = Resources.Load<Material>("DesktopLabStandard");
            Material material;
            if (template != null)
            {
                material = new Material(template);
            }
            else
            {
                var shader = Shader.Find("Standard");
                if (shader == null)
                {
                    shader = Shader.Find("Universal Render Pipeline/Lit");
                }

                if (shader == null)
                {
                    shader = Shader.Find("UI/Default");
                }

                if (shader == null)
                {
                    throw new InvalidOperationException(
                        "Không tìm thấy shader vật liệu DesktopLabStandard trong Resources.");
                }

                material = new Material(shader);
            }

            material.name = name;
            material.color = colour;
            if (material.HasProperty("_Metallic"))
            {
                material.SetFloat("_Metallic", metallic);
            }

            if (material.HasProperty("_Glossiness"))
            {
                material.SetFloat("_Glossiness", smoothness);
            }

            if (transparent)
            {
                material.SetFloat("_Mode", 3f);
                material.SetInt("_SrcBlend", (int)UnityEngine.Rendering.BlendMode.SrcAlpha);
                material.SetInt("_DstBlend", (int)UnityEngine.Rendering.BlendMode.OneMinusSrcAlpha);
                material.SetInt("_ZWrite", 0);
                material.DisableKeyword("_ALPHATEST_ON");
                material.EnableKeyword("_ALPHABLEND_ON");
                material.DisableKeyword("_ALPHAPREMULTIPLY_ON");
                material.renderQueue = 3000;
            }

            return material;
        }

        private static bool HasCommandLineFlag(string flag)
        {
            var arguments = Environment.GetCommandLineArgs();
            for (var index = 0; index < arguments.Length; index++)
            {
                if (string.Equals(arguments[index], flag, StringComparison.OrdinalIgnoreCase))
                {
                    return true;
                }
            }

            return false;
        }

        private static string GetCommandLineValue(string key)
        {
            var arguments = Environment.GetCommandLineArgs();
            for (var index = 0; index < arguments.Length - 1; index++)
            {
                if (string.Equals(arguments[index], key, StringComparison.OrdinalIgnoreCase))
                {
                    return arguments[index + 1];
                }
            }

            return null;
        }

        private IEnumerator RunCaptureTest()
        {
            var captureView = GetCommandLineValue("-captureView");
            var reactionCapture = false;
            var hoverCapture = false;
            if (string.Equals(captureView, "periodic", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(0f, 0.02f, -1.7f);
                player.transform.rotation = Quaternion.identity;
            }
            else if (string.Equals(captureView, "safety", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(-3.9f, 0.02f, 4.65f);
                player.transform.rotation = Quaternion.Euler(0f, 270f, 0f);
            }
            else if (string.Equals(captureView, "analysis", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(3.8f, 0.02f, -4.6f);
                player.transform.rotation = Quaternion.Euler(0f, 43f, 0f);
            }
            else if (string.Equals(captureView, "reaction", StringComparison.OrdinalIgnoreCase))
            {
                reactionCapture = true;
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(0f, 0.02f, 2.1f);
                player.transform.rotation = Quaternion.Euler(0f, 180f, 0f);
                SelectChemical("copper-sulfate");
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                AddSelectedToVessel(LabStation.Workbench);
                SelectChemical("sodium-hydroxide");
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                AddSelectedToVessel(LabStation.Workbench);
            }
            else if (string.Equals(captureView, "gas", StringComparison.OrdinalIgnoreCase)
                || string.Equals(captureView, "fumes", StringComparison.OrdinalIgnoreCase))
            {
                reactionCapture = true;
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(0f, 0.02f, 2.1f);
                player.transform.rotation = Quaternion.Euler(0f, 180f, 0f);
                SelectChemical(string.Equals(captureView, "fumes", StringComparison.OrdinalIgnoreCase)
                    ? "sodium-sulfide" : "calcium-carbonate");
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                AddSelectedToVessel(LabStation.Workbench);
                SelectChemical("hydrochloric-acid");
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                AddSelectedToVessel(LabStation.Workbench);
            }
            else if (string.Equals(captureView, "staged", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(0f, 0.02f, 2.1f);
                player.transform.rotation = Quaternion.Euler(0f, 180f, 0f);
                SelectChemical("copper-sulfate");
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                ToggleInspector(false);
            }
            else if (string.Equals(captureView, "mission", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                hud.ToggleMissionBoard();
            }
            else if (string.Equals(captureView, "hover", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                VesselReactionVisual visual;
                if (vesselVisuals.TryGetValue(LabStation.Workbench, out visual))
                {
                    player.transform.position = new Vector3(visual.Root.position.x, 0.02f,
                        visual.Root.position.z + 1.5f);
                    hoverCapture = true;
                }
            }
            else if (string.Equals(captureView, "pause", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(true);
                hud.ShowPauseMenu();
            }
            else if (string.Equals(captureView, "main", StringComparison.OrdinalIgnoreCase)
                || string.Equals(captureView, "lobby", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(true);
                hud.ShowMainMenu();
            }
            else if (string.Equals(captureView, "onboarding", StringComparison.OrdinalIgnoreCase))
            {
                hud.HideMenus();
                hud.ShowOnboarding(0);
                player.SetPausedFromUi(true);
            }
            else if (string.Equals(captureView, "onboarding-controls", StringComparison.OrdinalIgnoreCase))
            {
                hud.HideMenus();
                hud.ShowOnboarding(1);
                player.SetPausedFromUi(true);
            }
            else if (string.Equals(captureView, "shop", StringComparison.OrdinalIgnoreCase))
            {
                OpenOperationsFromLobby(LabOperationsPage.Store);
            }
            else if (string.Equals(captureView, "builder", StringComparison.OrdinalIgnoreCase))
            {
                labProfile.Data.Credits = 2500;
                labProfile.Data.Experience = 1200;
                BuildLabModule(LabModuleId.PrecisionHotplate);
                BuildLabModule(LabModuleId.SafetyAlarmBeacon);
                BuildLabModule(LabModuleId.QuickReagentCarousel);
                OpenOperationsFromLobby(LabOperationsPage.Store);
                hud.ShowStoreBuilderMode();
            }
            else if (string.Equals(captureView, "builder3d", StringComparison.OrdinalIgnoreCase))
            {
                labProfile.Data.Credits = 9999;
                labProfile.Data.Experience = 5000;
                foreach (var offer in LabEconomySystem.Modules) BuildLabModule(offer.Id);
                player.SetPausedFromUi(false);
                player.transform.position = new Vector3(3.9f, 0.02f, 2.85f);
                player.ViewCamera.transform.position = new Vector3(3.9f, 1.68f, 2.85f);
                player.ViewCamera.transform.LookAt(new Vector3(-0.35f, 1.15f, -1.2f));
                player.ViewCamera.fieldOfView = 62f;
            }
            else if (string.Equals(captureView, "alert", StringComparison.OrdinalIgnoreCase))
            {
                labProfile.Data.Credits = 2500;
                labProfile.Data.Experience = 1200;
                BuildLabModule(LabModuleId.SafetyAlarmBeacon);
                player.SetPausedFromUi(false);
                hud.SetStationWarning(LabStation.Workbench, LabWarningStage.Critical, CatastropheTrigger.ViolentExothermicRunaway);
                hud.SetStationWarningProgress(LabWarningStage.Critical, 0.68f, 1.05f, LabWarningStage.Clear, 0f, 0f);
                hud.TickStationWarning(true, 1f);
                builderVisuals?.SetAlarmBeaconState(LabWarningStage.Critical, LabWarningStage.Clear, true, 1f);
            }
            else if (string.Equals(captureView, "settings", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(true);
                hud.ShowMainMenu();
                hud.ShowSettingsFromMainMenu();
            }
            else if (string.Equals(captureView, "debug", StringComparison.OrdinalIgnoreCase))
            {
                player.SetPausedFromUi(false);
                diagnostics.SetVisible(true);
            }
            else
            {
                player.SetPausedFromUi(false);
            }

            if (reactionCapture)
            {
                yield return new WaitForSecondsRealtime(0.85f);
                if (vesselVisuals.TryGetValue(LabStation.Workbench, out var visual))
                {
                    Debug.Log("DESKTOP_LAB_VFX_CAPTURE elapsed=" + visual.Elapsed.ToString("0.00")
                        + " bubbles=" + visual.BubbleCount + " suspended=" + visual.GrainCount
                        + " airborne=" + visual.CloudCount);
                }
            }
            else
            {
                yield return null;
            }
            if (hoverCapture)
            {
                VesselReactionVisual visual;
                if (vesselVisuals.TryGetValue(LabStation.Workbench, out visual))
                {
                    player.ViewCamera.transform.LookAt(visual.Root.position + Vector3.up * 0.12f);
                    var target = visual.Root.GetComponent<VesselInteractable>();
                    if (target != null) target.SetFocused(true);
                }
            }
            yield return new WaitForEndOfFrame();
            var capturePath = GetCommandLineValue("-capturePath");
            if (string.IsNullOrWhiteSpace(capturePath))
            {
                capturePath = Path.Combine(
                    Application.persistentDataPath,
                    "chemistry-lab-visual-test.png");
            }

            if (!CaptureOffscreen(capturePath))
            {
                Debug.LogError("DESKTOP_LAB_CAPTURE_FAIL path=" + capturePath);
                Application.Quit(3);
                yield break;
            }

            Debug.Log("DESKTOP_LAB_CAPTURE_PASS path=" + capturePath);
            Application.Quit(0);
        }

        private bool CaptureOffscreen(string path)
        {
            if (player == null || player.ViewCamera == null || hud == null) return false;
            int width;
            int height;
            if (!int.TryParse(GetCommandLineValue("-captureWidth"), out width) || width < 800)
                width = Screen.width;
            if (!int.TryParse(GetCommandLineValue("-captureHeight"), out height) || height < 600)
                height = Screen.height;
            var camera = player.ViewCamera;
            var canvases = hud.GetComponentsInChildren<Canvas>(true);
            var modes = new RenderMode[canvases.Length];
            var cameras = new Camera[canvases.Length];
            var originalTarget = camera.targetTexture;
            var originalActive = RenderTexture.active;
            var hands = camera.transform.Find("POV Chemist Arms");
            var handsWereVisible = hands != null && hands.gameObject.activeSelf;
            RenderTexture target = null;
            Texture2D pixels = null;
            try
            {
                if (handsWereVisible) hands.gameObject.SetActive(false);
                target = new RenderTexture(width, height, 24);
                camera.targetTexture = target;
                for (var i = 0; i < canvases.Length; i++)
                {
                    modes[i] = canvases[i].renderMode;
                    cameras[i] = canvases[i].worldCamera;
                    if (modes[i] != RenderMode.ScreenSpaceOverlay) continue;
                    canvases[i].renderMode = RenderMode.ScreenSpaceCamera;
                    canvases[i].worldCamera = camera;
                    canvases[i].planeDistance = Mathf.Max(camera.nearClipPlane + 0.02f, 0.1f);
                }
                Canvas.ForceUpdateCanvases();
                camera.Render();
                RenderTexture.active = target;
                pixels = new Texture2D(width, height, TextureFormat.RGB24, false);
                pixels.ReadPixels(new Rect(0, 0, width, height), 0, 0);
                pixels.Apply();
                File.WriteAllBytes(path, pixels.EncodeToPNG());
                return File.Exists(path);
            }
            catch (Exception exception)
            {
                Debug.LogException(exception);
                return false;
            }
            finally
            {
                camera.targetTexture = originalTarget;
                RenderTexture.active = originalActive;
                for (var i = 0; i < canvases.Length; i++)
                {
                    canvases[i].renderMode = modes[i];
                    canvases[i].worldCamera = cameras[i];
                }
                if (handsWereVisible) hands.gameObject.SetActive(true);
                if (pixels != null) Destroy(pixels);
                if (target != null) { target.Release(); Destroy(target); }
            }
        }

        private IEnumerator RunSmokeTest()
        {
            yield return null;
            var bootReady = loadingScreen != null && !IsLoading && player.IsPaused
                && hud.MainMenuVisible && !hud.PauseMenuVisible;
            var originalLanguage = LabLocalization.Current;
            LabLocalization.Current = LabLanguage.Vietnamese;
            RefreshLocalizedPresentation();
            var vietnameseLanguageVerified = hud.LanguageUiReady
                && hud.DisplayLanguage == LabLanguage.Vietnamese
                && string.Equals(ZoneLabel(LabStation.Workbench), "Bàn phản ứng", StringComparison.Ordinal);
            LabLocalization.Current = LabLanguage.English;
            RefreshLocalizedPresentation();
            var englishLanguageVerified = hud.LanguageUiReady
                && hud.DisplayLanguage == LabLanguage.English
                && string.Equals(ZoneLabel(LabStation.Workbench), "Reaction bench", StringComparison.Ordinal);
            LabLocalization.Current = LabLanguage.Vietnamese;
            RefreshLocalizedPresentation();

            OpenOnboarding();
            var helpOpened = hud.OnboardingVisible && player.IsPaused && !hud.PauseMenuVisible;
            yield return new WaitForEndOfFrame();
            var helpClick = hud.VerifyLobbyGuidePointerRouting();
            var helpReturned = helpClick && !hud.OnboardingVisible && player.IsPaused && hud.MainMenuVisible;
            OpenOperationsFromLobby(LabOperationsPage.Store);
            var storeOpened = hud.OperationsVisible && player.IsPaused && !hud.PauseMenuVisible;
            HandleEscape();
            var mainMenuReady = bootReady && helpOpened && helpReturned && storeOpened
                && player.IsPaused && hud.MainMenuVisible && !hud.OperationsVisible
                && !hud.SettingsVisible && !hud.PauseMenuVisible;
            Debug.Log($"LAB_BOOT_FLOW {Screen.width}x{Screen.height} ready={bootReady} help={helpOpened} click={helpClick} returned={helpReturned} store={storeOpened} lobby={mainMenuReady}");
            hud.ShowSettingsFromMainMenu();
            var mainSettingsReady = hud.SettingsVisible;
            HandleEscape();
            var returnedToMain = hud.MainMenuVisible && !hud.SettingsVisible;
            hud.ShowPauseMenu();
            hud.ShowSettingsFromPauseMenu();
            var pauseSettingsReady = hud.SettingsVisible;
            HandleEscape();
            var returnedToPause = hud.PauseMenuVisible && !hud.SettingsVisible;
            HandleEscape();
            var escapeResumeReady = !player.IsPaused
                && !hud.MainMenuVisible
                && !hud.PauseMenuVisible
                && !hud.SettingsVisible;
            player.SetPausedFromUi(true);
            hud.ShowPauseMenu();
            yield return new WaitForEndOfFrame();
            var pointerClickReady = hud.VerifyResumePointerRouting();
            player.SetPausedFromUi(true);
            hud.ShowPauseMenu();
            var menuFlowReady = mainMenuReady
                && mainSettingsReady
                && returnedToMain
                && pauseSettingsReady
                && returnedToPause
                && escapeResumeReady
                && pointerClickReady
                && hud.PointerInputReady;

            var physicalSafetyCollidersReady = respiratorStation != null
                && respiratorStation.GetComponent<Collider>() != null
                && gasTrapStation != null
                && gasTrapStation.GetComponent<Collider>() != null;
            var creditsBeforePpeInteraction = labSafety == null ? 0 : labSafety.Credits;
            if (respiratorStation != null)
            {
                respiratorStation.Interact();
            }

            var physicalPpeInteractionVerified = labSafety != null
                && labSafety.RespiratorOwned
                && labSafety.RespiratorEquipped
                && labSafety.Credits == creditsBeforePpeInteraction - LabSafetySystem.RespiratorPrice
                && respiratorStation.Prompt.IndexOf("Tháo", StringComparison.Ordinal) >= 0;
            var gasTrapWasConnected = labSafety != null && labSafety.GasTrapConnected;
            if (gasTrapStation != null)
            {
                gasTrapStation.Interact();
            }

            var gasTrapChangedState = labSafety != null
                && labSafety.GasTrapConnected != gasTrapWasConnected;
            if (gasTrapStation != null)
            {
                gasTrapStation.Interact();
            }

            var physicalGasTrapInteractionVerified = labSafety != null
                && gasTrapChangedState
                && labSafety.GasTrapConnected == gasTrapWasConnected;

            var workbenchAdditionsBeforeHandTest = GetVesselAdditionCount(LabStation.Workbench);
            SelectChemical("copper-sulfate");
            AddSelectedToVessel(LabStation.Workbench);
            var handOnlyReactionBlocked = SelectedChemical != null
                && GetVesselAdditionCount(LabStation.Workbench) == workbenchAdditionsBeforeHandTest
                && !CanCollectProduct(LabStation.Workbench);

            ToggleSampleOnPreparationSurface(LabStation.Workbench);
            var samplePlacedOnTable = SelectedChemical == null
                && HasStagedSample(LabStation.Workbench);
            var playerPositionBeforePlacementTest = player.transform.position;
            player.transform.position = new Vector3(0f, 0.02f, 4.7f);
            AddSelectedToVessel(LabStation.Workbench);
            var remoteVesselOperationBlocked =
                GetVesselAdditionCount(LabStation.Workbench) == workbenchAdditionsBeforeHandTest
                && HasStagedSample(LabStation.Workbench);

            player.transform.position = new Vector3(0f, 0.02f, 2.1f);
            AddSelectedToVessel(LabStation.Workbench);
            var samplePlacementFlowVerified = samplePlacedOnTable
                && GetVesselAdditionCount(LabStation.Workbench) == workbenchAdditionsBeforeHandTest + 1
                && !HasStagedSample(LabStation.Workbench);
            vesselAdditions[LabStation.Workbench].Clear();
            UpdateVesselVisual(LabStation.Workbench, vesselAdditions[LabStation.Workbench], null);
            player.transform.position = playerPositionBeforePlacementTest;

            var additions = new List<VesselAddition>
            {
                new VesselAddition("copper-sulfate", 10d),
                new VesselAddition("sodium-hydroxide", 10d)
            };
            var outcome = ReactionSimulator.Evaluate(additions, LabStation.Workbench, BaselineTemperatureC);
            hud.ShowReactionPresentation(outcome, LabStation.Workbench);
            var reactionEquationPresentationVerified = hud.ReactionPresentationVisible
                && !string.IsNullOrWhiteSpace(outcome.Equation)
                && outcome.Equation.IndexOf("→", StringComparison.Ordinal) >= 0
                && !string.IsNullOrWhiteSpace(outcome.ConditionSummary);
            hud.HideReactionPresentation();
            StartReactionPresentation(LabStation.Workbench, outcome);
            yield return null;
            var reactionCameraStarted = ReactionCameraActive
                && hud.ReactionPresentationVisible;
            SkipReactionCamera();
            for (var frame = 0; frame < 8 && ReactionCameraActive; frame++)
            {
                yield return null;
            }
            var reactionCameraVerified = reactionCameraStarted
                && !ReactionCameraActive
                && !hud.ReactionPresentationVisible
                && Mathf.Abs(player.ViewCamera.fieldOfView - 66f) < .1f;
            yield return RunLifecycleSmokeChecks(outcome);
            LabLocalization.Current = originalLanguage;
            RefreshLocalizedPresentation();

            if (outcome.Status != ReactionStatus.Reaction
                || outcome.Reaction == null
                || !string.Equals(outcome.Reaction.Id, MissionReactionId, StringComparison.Ordinal)
                || outcome.TheoreticalProductGrams <= 0d
                || outcome.EstimatedProductGrams <= 0d
                || audioSystem == null
                || !audioSystem.Ready
                || audioSystem.ClipCount != DesktopLabAudio.ExpectedClips
                || hud == null
                || !hud.RuntimeUiReady
                || labSafety == null
                || labSafety.Health < 99.9f
                || player == null
                || player.ViewCamera == null
                || player.ViewCamera.GetComponent<AudioListener>() == null
                || starterChemicalCount != 4
                || proceduralReferencePropCount != 4
                || !menuFlowReady
                || !physicalSafetyCollidersReady
                || !physicalPpeInteractionVerified
                || !physicalGasTrapInteractionVerified
                || !handOnlyReactionBlocked
                || !remoteVesselOperationBlocked
                || !samplePlacementFlowVerified
                || !reactionEquationPresentationVerified
                || !reactionCameraVerified
                || !vietnameseLanguageVerified
                || !englishLanguageVerified
                || !staleBatchLoadBlockedVerified
                || !conditionCommitVerified
                || !onceOnlyCollectionVerified
                || diagnostics == null)
            {
                WriteSmokeReport(
                    "failed",
                    "One or more runtime assertions failed.",
                    outcome,
                    menuFlowReady,
                    physicalSafetyCollidersReady,
                    physicalPpeInteractionVerified,
                    physicalGasTrapInteractionVerified,
                    handOnlyReactionBlocked,
                    remoteVesselOperationBlocked,
                    samplePlacementFlowVerified,
                    reactionEquationPresentationVerified,
                    reactionCameraVerified,
                    vietnameseLanguageVerified,
                    englishLanguageVerified);
                Debug.LogError("DESKTOP_LAB_SMOKE_FAIL");
                Application.Quit(2);
                yield break;
            }

            WriteSmokeReport(
                "succeeded",
                null,
                outcome,
                menuFlowReady,
                physicalSafetyCollidersReady,
                physicalPpeInteractionVerified,
                physicalGasTrapInteractionVerified,
                handOnlyReactionBlocked,
                remoteVesselOperationBlocked,
                samplePlacementFlowVerified,
                reactionEquationPresentationVerified,
                reactionCameraVerified,
                vietnameseLanguageVerified,
                englishLanguageVerified);
            Debug.Log(
                "DESKTOP_LAB_SMOKE_PASS chemicals="
                + DesktopChemistryDatabase.AllChemicals.Count
                + " reactions="
                + DesktopChemistryDatabase.AllReactions.Count
                + " elements="
                + HighSchoolPeriodicTable.All.Count
                + " generatedCompounds="
                + CompoundGenerationMatrix.AcceptedCompoundCount
                + " uniqueFormulas="
                + CompoundGenerationMatrix.UniqueFormulaCount
                + " product="
                + outcome.EstimatedProductGrams.ToString("0.000")
                + "g audioClips="
                + audioSystem.ClipCount
                + " pauseButtons="
                + hud.PauseButtonCount
                + " menuButtons="
                + hud.MenuButtonCount
                + " starterChemicals="
                + starterChemicalCount
                + " originalReferenceProps="
                + proceduralReferencePropCount
                + " physicalSafetyStations=2"
                + " stagedSampleFlow=true"
                + " reactionCamera=true"
                + " bilingualUi=true"
                + " cameraFov="
                + player.ViewCamera.fieldOfView.ToString("0.0"));
            yield return new WaitForSecondsRealtime(0.4f);
            Application.Quit(0);
        }

        private IEnumerator RunLifecycleSmokeChecks(ReactionOutcome productFixture)
        {
            var originalInventory = synthesizedInventory;
            var originalSafety = labSafety;
            var originalPosition = player.transform.position;
            var originalAmount = selectedAmountGrams;
            var originalMissionComplete = missionComplete;
            var temporaryPath = Path.Combine(Application.temporaryCachePath,
                "chemistry-lifecycle-smoke-" + Guid.NewGuid().ToString("N") + ".json");
            synthesizedInventory = new SynthesizedInventory(temporaryPath);
            labSafety = new LabSafetySystem();
            try
            {
                WashVessels();
                var batch = synthesizedInventory.AddProduct(productFixture);
                selectedAmountGrams = 25f;
                CycleSynthesizedBatch();
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                CycleSynthesizedBatch();
                ToggleSampleOnPreparationSurface(LabStation.FumeHood);
                player.transform.position = new Vector3(0f, .02f, 2.1f);
                AddSelectedToVessel(LabStation.Workbench);
                player.transform.position = new Vector3(0f, .02f, -3.2f);
                var hoodCount = GetVesselAdditionCount(LabStation.FumeHood);
                AddSelectedToVessel(LabStation.FumeHood);
                staleBatchLoadBlockedVerified = batch != null
                    && synthesizedInventory.Find(batch.BatchId) == null
                    && GetVesselAdditionCount(LabStation.Workbench) == 1
                    && GetVesselAdditionCount(LabStation.FumeHood) == hoodCount
                    && HasStagedSample(LabStation.FumeHood);
                ToggleSampleOnPreparationSurface(LabStation.FumeHood);
                ClearSelectedChemical();
                WashVessels();

                player.transform.position = new Vector3(0f, .02f, 2.1f);
                vesselEnvironments[LabStation.Workbench].Reset(0f, .100d);
                vesselAdditions[LabStation.Workbench].Add(new VesselAddition("hydrogen-peroxide", 6.803d));
                vesselAdditions[LabStation.Workbench].Add(new VesselAddition("manganese-dioxide", .2d));
                var countBeforeHeating = committedReactionCount;
                RefreshOutcome(LabStation.Workbench);
                var initiallyBlocked = currentOutcome.Status == ReactionStatus.Blocked;
                AdjustVesselTemperature(25f);
                var heatedOutcome = currentOutcome;
                var afterHeatingTemperature = CurrentEnvironment.TemperatureC;
                var afterHeatingVolume = CurrentEnvironment.VolumeLitres;
                AdjustVesselTemperature(25f);
                DiluteCurrentVessel();
                RefreshOutcome(LabStation.Workbench);
                conditionCommitVerified = initiallyBlocked
                    && committedReactionCount == countBeforeHeating + 1
                    && heatedOutcome.ReactionCommitted
                    && ReferenceEquals(currentOutcome, heatedOutcome)
                    && CurrentEnvironment.TemperatureC == afterHeatingTemperature
                    && CurrentEnvironment.VolumeLitres == afterHeatingVolume;
                SkipReactionCamera();
                for (var frame = 0; frame < 8 && ReactionCameraActive; frame++) yield return null;
                WashVessels();

                vesselAdditions[LabStation.Workbench].Add(new VesselAddition("copper-sulfate", 10d));
                vesselAdditions[LabStation.Workbench].Add(new VesselAddition("sodium-hydroxide", 10d));
                RefreshOutcome(LabStation.Workbench);
                SkipReactionCamera();
                for (var frame = 0; frame < 8 && ReactionCameraActive; frame++) yield return null;
                var batchesBeforeCollection = synthesizedInventory.Count;
                CollectProduct(LabStation.Workbench);
                var collected = currentOutcome;
                var countAfterCollection = synthesizedInventory.Count;
                CollectProduct(LabStation.Workbench);
                onceOnlyCollectionVerified = countAfterCollection == batchesBeforeCollection + 1
                    && synthesizedInventory.Count == countAfterCollection
                    && collected.ProductCollected && !CanCollectProduct(LabStation.Workbench)
                    && GetVesselAdditionCount(LabStation.Workbench) == 2
                    && Math.Abs(collected.UnallocatedInputGrams + collected.CollectedProductGrams - 20d) < .000001d;
                SelectChemical("water");
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                AddSelectedToVessel(LabStation.Workbench);
                onceOnlyCollectionVerified &= HasStagedSample(LabStation.Workbench)
                    && GetVesselAdditionCount(LabStation.Workbench) == 2;
                ToggleSampleOnPreparationSurface(LabStation.Workbench);
                ClearSelectedChemical();
                WashVessels();
                onceOnlyCollectionVerified &= GetVesselAdditionCount(LabStation.Workbench) == 0
                    && !GetVesselLifecycle(LabStation.Workbench).RequiresCleanup
                    && Math.Abs(lastCleanupUnallocatedGrams - collected.UnallocatedInputGrams) < .000001d;
            }
            finally
            {
                synthesizedInventory = originalInventory;
                labSafety = originalSafety;
                player.transform.position = originalPosition;
                selectedAmountGrams = originalAmount;
                missionComplete = originalMissionComplete;
                ClearSelectedChemical();
                if (File.Exists(temporaryPath)) File.Delete(temporaryPath);
                RefreshOutcome(LabStation.Workbench);
                RefreshGuidance();
            }
        }

        private void WriteSmokeReport(
            string result,
            string failure,
            ReactionOutcome outcome,
            bool menuFlowVerified,
            bool physicalSafetyCollidersReady,
            bool physicalPpeInteractionVerified,
            bool physicalGasTrapInteractionVerified,
            bool handOnlyReactionBlocked,
            bool remoteVesselOperationBlocked,
            bool samplePlacementFlowVerified,
            bool reactionEquationPresentationVerified,
            bool reactionCameraVerified,
            bool vietnameseLanguageVerified,
            bool englishLanguageVerified)
        {
            var reportPath = GetCommandLineValue("-reportPath");
            if (string.IsNullOrWhiteSpace(reportPath))
            {
                return;
            }

            var parentDirectory = Path.GetDirectoryName(reportPath);
            if (!string.IsNullOrWhiteSpace(parentDirectory))
            {
                Directory.CreateDirectory(parentDirectory);
            }

            var report = new StructuredSmokeReport
            {
                schemaVersion = "1.0",
                generatedAtUtc = DateTime.UtcNow.ToString("O"),
                unityVersion = Application.unityVersion,
                result = result,
                failure = failure,
                chemicals = DesktopChemistryDatabase.AllChemicals.Count,
                reactions = DesktopChemistryDatabase.AllReactions.Count,
                elements = HighSchoolPeriodicTable.All.Count,
                generatedCompounds = CompoundGenerationMatrix.AcceptedCompoundCount,
                uniqueGeneratedFormulas = CompoundGenerationMatrix.UniqueFormulaCount,
                reviewedGeneratedCompounds = CompoundGenerationMatrix.ReviewedCompoundCount,
                estimatedProductGrams = outcome == null ? 0d : outcome.EstimatedProductGrams,
                runtimeAudioClips = audioSystem == null ? 0 : audioSystem.ClipCount,
                pauseButtons = hud == null ? 0 : hud.PauseButtonCount,
                menuButtons = hud == null ? 0 : hud.MenuButtonCount,
                menuFlowVerified = menuFlowVerified,
                pointerInputReady = hud != null && hud.PointerInputReady,
                pointerClickVerified = hud != null && menuFlowVerified,
                physicalSafetyStations = (respiratorStation == null ? 0 : 1)
                    + (gasTrapStation == null ? 0 : 1),
                physicalSafetyCollidersReady = physicalSafetyCollidersReady,
                physicalPpeInteractionVerified = physicalPpeInteractionVerified,
                physicalGasTrapInteractionVerified = physicalGasTrapInteractionVerified,
                handOnlyReactionBlocked = handOnlyReactionBlocked,
                remoteVesselOperationBlocked = remoteVesselOperationBlocked,
                samplePlacementFlowVerified = samplePlacementFlowVerified,
                reactionEquationPresentationVerified = reactionEquationPresentationVerified,
                reactionCameraVerified = reactionCameraVerified,
                supportedLanguages = 2,
                vietnameseLanguageVerified = vietnameseLanguageVerified,
                englishLanguageVerified = englishLanguageVerified,
                staleBatchLoadBlockedVerified = staleBatchLoadBlockedVerified,
                conditionCommitVerified = conditionCommitVerified,
                onceOnlyCollectionVerified = onceOnlyCollectionVerified,
                starterChemicals = starterChemicalCount,
                originalReferenceProps = proceduralReferencePropCount,
                cameraFovDegrees = player == null || player.ViewCamera == null
                    ? 0f
                    : player.ViewCamera.fieldOfView,
                graphicsDevice = SystemInfo.graphicsDeviceName
            };
            File.WriteAllText(
                reportPath,
                JsonUtility.ToJson(report, true) + Environment.NewLine);
            Debug.Log("DESKTOP_LAB_JSON_SMOKE_REPORT path=" + reportPath);
        }

        private sealed class StagedSample
        {
            public string ChemicalId;
            public string BatchId;
            public float Grams;
        }

        [Serializable]
        private sealed class StructuredSmokeReport
        {
            public string schemaVersion;
            public string generatedAtUtc;
            public string unityVersion;
            public string result;
            public string failure;
            public int chemicals;
            public int reactions;
            public int elements;
            public int generatedCompounds;
            public int uniqueGeneratedFormulas;
            public int reviewedGeneratedCompounds;
            public double estimatedProductGrams;
            public int runtimeAudioClips;
            public int pauseButtons;
            public int menuButtons;
            public bool menuFlowVerified;
            public bool pointerInputReady;
            public bool pointerClickVerified;
            public int physicalSafetyStations;
            public bool physicalSafetyCollidersReady;
            public bool physicalPpeInteractionVerified;
            public bool physicalGasTrapInteractionVerified;
            public bool handOnlyReactionBlocked;
            public bool remoteVesselOperationBlocked;
            public bool samplePlacementFlowVerified;
            public bool reactionEquationPresentationVerified;
            public bool reactionCameraVerified;
            public int supportedLanguages;
            public bool vietnameseLanguageVerified;
            public bool englishLanguageVerified;
            public bool staleBatchLoadBlockedVerified;
            public bool conditionCommitVerified;
            public bool onceOnlyCollectionVerified;
            public int starterChemicals;
            public int originalReferenceProps;
            public float cameraFovDegrees;
            public string graphicsDevice;
        }
    }
}
