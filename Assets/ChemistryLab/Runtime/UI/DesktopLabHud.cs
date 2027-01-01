using System.Collections;
using System.Collections.Generic;
using System.Text;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    public sealed partial class DesktopLabHud : MonoBehaviour
    {
        private DesktopLabGame game;
        private Font bodyFont;
        private Font displayFont;
        private Font monoFont;
        private Canvas rootCanvas;
        private Text zoneText;
        private Text temperatureText;
        private Text safetyText, statusDot;
        private string heldMass;
        private Text missionText;
        private Text missionStatusText;
        private Text quickSelectionText;
        private Text promptText;
        private Image crosshairHorizontal, crosshairVertical;
        private string interactionPrompt;
        private readonly Sheet sampleSheet = new Sheet();
        private readonly Sheet vesselSheet = new Sheet();
        private Sheet activeSheet;
        private Text identity, identityName, identityStructure, identityTags;
        private readonly Text[] metricNames = new Text[3], metricValues = new Text[3];
        private readonly List<Text> facts = new List<Text>();
        private ScrollRect factScroll;
        private Button overviewTab, specsTab;
        private bool showSpecs;
        private PeriodicElementDefinition inspectedElement;

        private sealed class Sheet
        {
            internal string Formula = "—", Name, Structure, Tags;
            internal readonly (string label, string value)[] Metrics = new (string, string)[3];
            internal readonly List<(string label, string value, bool warning)> Overview = new List<(string, string, bool)>();
            internal readonly List<(string label, string value, bool warning)> Specs = new List<(string, string, bool)>();

            internal void Reset(string formula, string name, string tags = "", string structure = "")
            {
                Formula = formula;
                Name = name;
                Tags = tags;
                Structure = structure;
                System.Array.Clear(Metrics, 0, Metrics.Length);
                Overview.Clear();
                Specs.Clear();
            }

            internal void Fact(string vi, string en, string value, bool details = false, bool warning = false)
            {
                if (!string.IsNullOrWhiteSpace(value) && value != "—")
                    (details ? Specs : Overview).Add((LabLocalization.Text(vi, en), value, warning));
            }
        }

        private Text transientText;
        private Text audioButtonText;
        private Text reducedMotionButtonText;
        private Text fullscreenButtonText;
        private Text debugText;
        private Text playerSafetyText;
        private Text creditsText;
        private RectTransform healthFill;
        private Image healthFillImage;
        private Text respiratorButtonText;
        private Text gasTrapButtonText;
        private LabEquationBoard reactionBoard;
        private CanvasGroup boardVisibility;
        private GameObject firstPersonControls;
        private Text reactionSkipText;
        private Text languageButtonText;
        private GameObject inspectorPanel;
        private CanvasGroup inspectorGroup;
        private RectTransform inspectorRect;
        private CanvasGroup gameplayHud;
        private GameObject pauseOverlay;
        private GameObject mainMenuOverlay;
        private GameObject settingsOverlay;
        private GameObject reactionOverlay;
        private GameObject debugPanel;
        private LabOperationsConsole operations;
        private LabOnboardingOverlay onboarding;
        private Text stationWarningText;
        private Text stationWarningHintText;
        private GameObject stationWarningGroup;
        private RectTransform stationWarningFill;
        private Image stationWarningFillImage;
        private int displayedWarningStation = -1;
        private int displayedWarningTenths = -1;
        private Image hazardVignette;
        private Text lobbySummaryText;
        private Text graphicsPresetButtonText;
        private Text fpsTargetButtonText;
        private Button renderScaleButton;
        private Text renderScaleButtonText;
        private Text adaptive60ButtonText;
        private readonly Slider[] audioSliders = new Slider[4];
        private readonly Text[] audioSliderValues = new Text[4];
        private readonly Text[] audioSliderLabels = new Text[4];
        private Slider mouseSensitivitySlider;
        private Text mouseSensitivityValue;
        private Text mouseSensitivityLabel;
        private readonly LabWarningStage[] warningStages = new LabWarningStage[2];
        private readonly CatastropheTrigger[] warningCauses = new CatastropheTrigger[2];
        private readonly float[] warningProgresses = new float[2];
        private readonly float[] warningSecondsLeft = new float[2];
        private float currentHealthRatio = 1f;
        private bool playerWarning, sampleWarning;
        private readonly Button[] lobbyCameraButtons = new Button[3];
        private static Sprite roundedSprite;
        private static Sprite roundedBorderSprite;
        private Button resumeButton;
        private Button mainMenuStartButton;
        private Button settingsBackButton;
        private Coroutine inspectorAnimation;
        private Coroutine transientAnimation;
        private bool inspectorVisible;
        private bool settingsReturnToMainMenu;
        private GameObject touchControlsRoot;
        private bool touchControlsEnabled;
        public bool TouchControlsEnabled { get { return touchControlsEnabled; } }
        private LabTouchZone moveTouchZone;
        private LabTouchZone lookTouchZone;
        private Button touchInteractButton;
        private Button touchInspectButton;
        private Button touchPutAwayButton;
        private Button touchAmountMinusButton;
        private Button touchAmountPlusButton;
        private Button touchHeatButton;
        private Button touchCoolButton;
        private Button touchDiluteButton;
        private Button touchCollectButton;
        private Button touchInventoryButton;
        private Button touchPauseButton;
        private Button inspectorCloseButton;
        private Button inspectorHeatButton;
        private Button inspectorCoolButton;
        private Button inspectorDiluteButton;
        private Button inspectorCollectButton;
        private Button inspectorPutAwayButton;
        private Button inspectorInventoryButton;

        public LabTouchZone MoveTouchZone
        {
            get { return moveTouchZone; }
        }

        public LabTouchZone LookTouchZone
        {
            get { return lookTouchZone; }
        }

        public GameObject TouchControlsRoot
        {
            get { return touchControlsRoot; }
        }

        public bool InspectorVisible
        {
            get { return inspectorVisible; }
        }

        public LabLanguage DisplayLanguage { get; private set; }

        public bool LanguageUiReady
        {
            get
            {
                return languageButtonText != null
                    && DisplayLanguage == LabLocalization.Current;
            }
        }

        public int PauseButtonCount
        {
            get
            {
                return pauseOverlay == null
                    ? 0
                    : pauseOverlay.GetComponentsInChildren<Button>(true).Length;
            }
        }

        public int MenuButtonCount
        {
            get
            {
                var count = 0;
                if (mainMenuOverlay != null)
                {
                    count += mainMenuOverlay.GetComponentsInChildren<Button>(true).Length;
                }

                if (pauseOverlay != null)
                {
                    count += pauseOverlay.GetComponentsInChildren<Button>(true).Length;
                }

                if (settingsOverlay != null)
                {
                    count += settingsOverlay.GetComponentsInChildren<Button>(true).Length;
                }

                return count;
            }
        }

        public bool MainMenuVisible
        {
            get { return mainMenuOverlay != null && mainMenuOverlay.activeSelf; }
        }

        public bool SettingsVisible
        {
            get { return settingsOverlay != null && settingsOverlay.activeSelf; }
        }

        public bool PauseMenuVisible
        {
            get { return pauseOverlay != null && pauseOverlay.activeSelf; }
        }

        public bool PointerInputReady
        {
            get
            {
                var eventSystem = UnityEngine.Object.FindAnyObjectByType<EventSystem>();
                return rootCanvas != null
                    && rootCanvas.GetComponent<GraphicRaycaster>() != null
                    && eventSystem != null
                    && eventSystem.GetComponent<BaseInputModule>() != null;
            }
        }

        public bool RuntimeUiReady
        {
            get
            {
                return rootCanvas != null
                    && pauseOverlay != null
                    && mainMenuOverlay != null
                    && settingsOverlay != null
                    && debugPanel != null
                    && resumeButton != null
                    && mainMenuStartButton != null
                    && settingsBackButton != null
                    && playerSafetyText != null
                    && operations != null
                    && quickSelectionText != null
                    && reactionOverlay != null
                    && LanguageUiReady
                    && PauseButtonCount >= 3
                    && MenuButtonCount >= 11
                    && PointerInputReady;
            }
        }

        public bool VerifyResumePointerRouting()
        {
            if (!PointerInputReady || resumeButton == null || game == null || game.Player == null)
            {
                return false;
            }

            game.Player.SetPausedFromUi(true);
            ShowPauseMenu();
            Canvas.ForceUpdateCanvases();

            var eventSystem = UnityEngine.Object.FindAnyObjectByType<EventSystem>();
            var rect = resumeButton.transform as RectTransform;
            if (eventSystem == null || rect == null)
            {
                return false;
            }

            var pointer = new PointerEventData(eventSystem)
            {
                button = PointerEventData.InputButton.Left,
                position = RectTransformUtility.WorldToScreenPoint(
                    rootCanvas.worldCamera,
                    rect.position)
            };
            var hits = new List<RaycastResult>();
            var raycaster = rootCanvas.GetComponent<GraphicRaycaster>();
            raycaster.Raycast(pointer, hits);
            var pointerDiagnostics = new StringBuilder(256);
            pointerDiagnostics.Append("DESKTOP_LAB_POINTER_TEST screen=")
                .Append(Screen.width).Append('x').Append(Screen.height)
                .Append(" pointer=")
                .Append(pointer.position.x.ToString("0.0")).Append(',')
                .Append(pointer.position.y.ToString("0.0"))
                .Append(" rect=")
                .Append(rect.position.x.ToString("0.0")).Append(',')
                .Append(rect.position.y.ToString("0.0"))
                .Append(" hits=");
            for (var hitIndex = 0; hitIndex < hits.Count; hitIndex++)
            {
                if (hitIndex > 0)
                {
                    pointerDiagnostics.Append('|');
                }

                pointerDiagnostics.Append(hits[hitIndex].gameObject.name);
            }

            Debug.Log(pointerDiagnostics.ToString());
            var resumeWasHit = false;
            for (var index = 0; index < hits.Count; index++)
            {
                if (hits[index].gameObject == resumeButton.gameObject)
                {
                    resumeWasHit = true;
                    break;
                }
            }

            if (resumeWasHit)
            {
                ExecuteEvents.Execute(
                    resumeButton.gameObject,
                    pointer,
                    ExecuteEvents.pointerClickHandler);
            }

            return resumeWasHit
                && !game.Player.IsPaused
                && !MainMenuVisible
                && !PauseMenuVisible
                && !SettingsVisible;
        }

        public void Initialise(DesktopLabGame owner)
        {
            game = owner;
            bodyFont = LabTheme.CreateBodyFont(16);
            displayFont = LabTheme.CreateDisplayFont(22);
            monoFont = LabTheme.CreateMonoFont(14);
            BuildInterface();
            RefreshLanguage();
            SetAccessibilityState(LabAccessibility.ReducedMotion);
            SetInspectorVisible(false, true);
            SetDebugVisible(false);
            SetPaused(false);
        }

        public void SetZone(string zone)
        {
            if (zoneText != null)
            {
                zoneText.text = zone;
            }
        }

        public void SetTemperature(float temperatureC)
        {
            if (temperatureText != null)
            {
                temperatureText.text = LabLocalization.Text("Nhiệt độ bình  ", "Vessel temp  ") + temperatureC.ToString("0.0") + " °C";
            }
        }

        public void SetSafety(bool safe, string message)
        {
            if (safetyText == null) return;
            // A hazardous sample is still usable. Station lockouts have their own banner.
            var warning = !safe || playerWarning || sampleWarning;
            safetyText.text = !warning
                ? LabLocalization.Text("AN TOÀN", "SAFE")
                : LabLocalization.Text("CẢNH BÁO", "WARNING");
            statusDot.color = safetyText.color = warning ? LabTheme.UiHazard : LabTheme.UiSuccess;
        }

        public void SetSafetySystem(LabSafetySystem state)
        {
            if (state == null || playerSafetyText == null)
            {
                return;
            }

            var incident = state.LastIncident;
            var warning = state.Health < 50f
                || incident != null && !incident.Controlled
                && (incident.Severity >= HazardSeverity.Dangerous || incident.HealthLost > 0f || incident.CreditsLost > 0);
            playerSafetyText.text = LabLocalization.Text("Sức khỏe  ", "Health  ") + Mathf.RoundToInt(state.Health) + "/100";
            creditsText.text = LabLocalization.Text("Tín dụng  ", "Credits  ") + state.Credits.ToString("N0");
            currentHealthRatio = Mathf.Clamp01(state.Health / 100f);
            healthFill.anchorMax = new Vector2(currentHealthRatio, 1f);
            healthFillImage.color = warning ? LabTheme.UiHazard : state.Health < 100f ? LabTheme.UiAccent : LabTheme.UiSuccess;
            playerSafetyText.color = warning ? LabTheme.UiHazard : LabTheme.UiText;

            if (respiratorButtonText != null)
            {
                respiratorButtonText.text = !state.RespiratorOwned
                    ? LabLocalization.Text("Mặt nạ · ", "Mask · ") + LabSafetySystem.RespiratorPrice + LabLocalization.Text(" tín dụng", " credits")
                    : state.RespiratorEquipped
                        ? LabLocalization.Text("Tháo mặt nạ", "Remove respirator")
                        : LabLocalization.Text("Đeo mặt nạ", "Wear respirator");
            }

            if (gasTrapButtonText != null)
            {
                gasTrapButtonText.text = state.GasTrapConnected
                    ? LabLocalization.Text("Tháo bình rửa khí", "Disconnect gas trap")
                    : LabLocalization.Text("Nối bình rửa khí", "Connect gas trap");
            }

            playerWarning = warning;
            SetSafety(game.CurrentOutcome?.SafetyViolation != true, game.CurrentOutcome?.Safety);
        }

        public void SetMission(string title, string status, bool completed)
        {
            if (missionText == null)
            {
                return;
            }

            missionText.text = completed ? ChemicalFormulaFormatter.FormatEquation(title) : title;
            missionStatusText.text = status;
            missionText.color = completed ? LabTheme.UiSuccess : LabTheme.UiText;
        }

        internal void RefreshOperations() => operations?.Refresh(false);

        public bool OperationsVisible => operations != null && operations.Visible;
        public bool OperationsOpenedFromLobby => operations != null && operations.OpenedFromLobby;
        public void ClearLobbyReturn() => operations?.ClearLobbyReturn();
        public LabOperationsPage OperationsPage => operations.Page;
        public bool OperationsEditingText => LabOperationsConsole.EditingText;
        public bool OnboardingVisible => onboarding != null && onboarding.Visible;
        internal bool VerifyLobbyGuidePointerRouting() => onboarding != null && onboarding.VerifyLobbyPointerRouting();
        public void ShowOnboarding(int tab = 0, bool fromLobby = false)
        {
            touchControlsRoot?.SetActive(false);
            moveTouchZone?.ResetPointer();
            lookTouchZone?.ResetPointer();
            gameplayHud.alpha = 0f;
            gameplayHud.interactable = gameplayHud.blocksRaycasts = false;
            onboarding?.Show(tab, fromLobby);
        }
        public void HideOnboarding()
        {
            onboarding?.Hide();
            var show = !MainMenuVisible && !PauseMenuVisible && !SettingsVisible && !OperationsVisible;
            touchControlsRoot?.SetActive(show && touchControlsEnabled && !ReactionPresentationVisible);
            gameplayHud.alpha = show ? 1f : 0f;
            gameplayHud.interactable = gameplayHud.blocksRaycasts = show;
        }
        public bool HandleOnboardingKeyDown() => onboarding != null && onboarding.HandleKeyDown();
        public bool DefocusOperationsSearch() => operations != null && operations.DefocusSearch();

        public void ToggleMissionBoard() => game.OpenOperations(LabOperationsPage.Missions);
        public void ShowOperations(LabOperationsPage page)
        {
            touchControlsRoot?.SetActive(false);
            gameplayHud.alpha = 0f;
            gameplayHud.interactable = gameplayHud.blocksRaycasts = false;
            moveTouchZone?.ResetPointer();
            lookTouchZone?.ResetPointer();
            EventSystem.current?.SetSelectedGameObject(null);
            operations.Show(page);
        }
        public void ShowOperationsFromLobby(LabOperationsPage page)
        {
            touchControlsRoot?.SetActive(false);
            gameplayHud.alpha = 0f;
            gameplayHud.interactable = gameplayHud.blocksRaycasts = false;
            moveTouchZone?.ResetPointer();
            lookTouchZone?.ResetPointer();
            EventSystem.current?.SetSelectedGameObject(null);
            operations.OpenFromLobby(page);
        }
        public void ShowStoreBuilderMode() => operations?.SelectStoreBuilderMode();
        public void HideOperations()
        {
            EventSystem.current?.SetSelectedGameObject(null);
            operations.Hide();
            var show = !MainMenuVisible && !PauseMenuVisible && !SettingsVisible;
            touchControlsRoot?.SetActive(show && touchControlsEnabled && !ReactionPresentationVisible);
            gameplayHud.alpha = show ? 1f : 0f;
            gameplayHud.interactable = gameplayHud.blocksRaycasts = show;
        }
        public void SetOperationsNotice(string message, bool error) => operations.SetNotice(message, error);
        internal void TickOperations() => operations?.TickOrganicAccess();

        public void SetStationWarning(LabStation station, LabWarningStage stage, CatastropheTrigger trigger)
        {
            var index = station == LabStation.FumeHood ? 1 : 0;
            warningStages[index] = stage;
            warningCauses[index] = trigger;
            RefreshStationWarnings();
        }

        public void SetStationWarningProgress(
            LabWarningStage benchStage, float benchProgress, float benchSeconds,
            LabWarningStage hoodStage, float hoodProgress, float hoodSeconds)
        {
            warningProgresses[0] = benchStage == LabWarningStage.Warning || benchStage == LabWarningStage.Critical ? benchProgress : 0f;
            warningProgresses[1] = hoodStage == LabWarningStage.Warning || hoodStage == LabWarningStage.Critical ? hoodProgress : 0f;
            warningSecondsLeft[0] = Mathf.Max(0f, benchSeconds);
            warningSecondsLeft[1] = Mathf.Max(0f, hoodSeconds);
        }

        public void TickStationWarning(bool reduced, float visualClock)
        {
            var urgent = warningStages[0] == LabWarningStage.Critical || warningStages[1] == LabWarningStage.Critical;
            var activeWarning = warningStages[0] == LabWarningStage.Warning || warningStages[1] == LabWarningStage.Warning || urgent;
            if (hazardVignette != null)
            {
                var lowHp = currentHealthRatio < 0.45f ? Mathf.InverseLerp(0.45f, 0.05f, currentHealthRatio) * 0.24f : 0f;
                var warnAlpha = urgent ? (reduced ? 0.18f : 0.14f + 0.10f * Mathf.Sin(visualClock * 6.5f))
                    : activeWarning ? 0.08f : 0f;
                var targetAlpha = Mathf.Clamp01(Mathf.Max(lowHp, warnAlpha));
                var c = hazardVignette.color;
                c.a = targetAlpha;
                hazardVignette.color = c;
            }
            if (stationWarningGroup == null || !stationWarningGroup.activeSelf) return;
            if (stationWarningText != null)
            {
                stationWarningText.color = activeWarning && !urgent ? LabTheme.UiWarningAmber
                    : !urgent || reduced ? LabTheme.UiHazard
                    : Color.Lerp(LabTheme.UiHazard, new Color(1f, .48f, .26f),
                        .20f + .20f * Mathf.Sin(visualClock * 6.3f));
            }
            if (stationWarningFill != null && activeWarning)
            {
                // Upgrades can give simultaneous warnings different countdown lengths.
                var bench = warningStages[0] == LabWarningStage.Warning || warningStages[0] == LabWarningStage.Critical;
                var hood = warningStages[1] == LabWarningStage.Warning || warningStages[1] == LabWarningStage.Critical;
                var index = !bench || (hood && warningSecondsLeft[1] < warningSecondsLeft[0]) ? 1 : 0;
                stationWarningFill.anchorMax = new Vector2(Mathf.Clamp01(warningProgresses[index]), 1f);
                if (stationWarningFillImage != null)
                    stationWarningFillImage.color = urgent ? LabTheme.UiHazard : LabTheme.UiWarningAmber;
                var tenths = Mathf.CeilToInt(warningSecondsLeft[index] * 10f);
                if (stationWarningHintText != null &&
                    (displayedWarningTenths != tenths || displayedWarningStation != index))
                {
                    displayedWarningTenths = tenths;
                    displayedWarningStation = index;
                    var station = index == 0 ? LabStation.Workbench : LabStation.FumeHood;
                    var action = station == LabStation.FumeHood && warningCauses[index] == CatastropheTrigger.FlammableGasIgnition
                        ? LabLocalization.Text("Ngắm công tắc quạt và nhấn F", "Aim at the hood fan switch and press F")
                        : LabLocalization.Text("Ngắm bình và nhấn Shift+R để hạ nhiệt", "Aim at the vessel and press Shift+R to cool it");
                    stationWarningHintText.text = LabOperationsConsole.Station(station) + " · "
                        + (tenths * .1f).ToString("0.0") + " s · " + action;
                }
            }
        }

        private void RefreshStationWarnings()
        {
            if (stationWarningText == null || stationWarningGroup == null) return;
            displayedWarningStation = -1;
            var display = new StringBuilder();
            var anyCountdown = false;
            for (var i = 0; i < warningStages.Length; i++)
            {
                var stage = warningStages[i];
                if (stage == LabWarningStage.Clear) continue;
                if (display.Length > 0) display.Append("  |  ");
                display.Append(LabOperationsConsole.Station(i == 0 ? LabStation.Workbench : LabStation.FumeHood)).Append(" · ");
                if (stage == LabWarningStage.Damaged) display.Append(LabLocalization.Text("Cần dọn và thay bình", "Clean up and replace vessel"));
                else
                {
                    anyCountdown = true;
                    display.Append(stage == LabWarningStage.Critical
                        ? LabLocalization.Text("NGUY CẤP", "CRITICAL")
                        : LabLocalization.Text("CẢNH BÁO NHIỆT / KHÍ", "HEAT / AIR WARNING"));
                    display.Append(" · ").Append(LabCatastropheSystem.TriggerName(warningCauses[i]));
                }
            }
            stationWarningText.text = display.ToString();
            stationWarningGroup.SetActive(display.Length > 0);
            if (stationWarningFill != null && stationWarningFill.parent != null)
                stationWarningFill.parent.gameObject.SetActive(anyCountdown);
            if (stationWarningHintText != null)
            {
                stationWarningHintText.gameObject.SetActive(display.Length > 0);
                if (!anyCountdown)
                {
                    stationWarningHintText.text = LabLocalization.Text(
                        "Đến bồn rửa (E) hoặc mở Tab → An toàn để thay bình",
                        "Visit the sink (E) or open Tab → Safety to replace the vessel");
                }
            }
        }

        public void SetQuickSelection(int slot, string formula)
        {
            if (quickSelectionText != null)
                quickSelectionText.text = ChemicalFormulaFormatter.FormatFormula(formula) + heldMass;
        }

        public void SetInteractionPrompt(string prompt)
        {
            if (promptText == null || interactionPrompt == prompt)
            {
                return;
            }
            interactionPrompt = prompt;
            var focused = !string.IsNullOrWhiteSpace(prompt);
            promptText.text = prompt;
            if (focused)
            {
                var surface = (RectTransform)promptText.transform.parent;
                surface.SetSizeWithCurrentAnchors(RectTransform.Axis.Horizontal,
                    Mathf.Clamp(promptText.preferredWidth + 32f, 126f, 490f));
            }
            promptText.transform.parent.gameObject.SetActive(focused && !ReactionPresentationVisible);
            crosshairHorizontal.color = crosshairVertical.color = focused ? LabTheme.UiEquation : LabTheme.UiText;
        }

        public bool ReactionPresentationVisible
        {
            get { return reactionOverlay != null && reactionOverlay.activeSelf; }
        }

        public void ShowReactionPresentation(ReactionOutcome outcome, LabStation station)
        {
            if (reactionOverlay == null || outcome == null)
            {
                return;
            }

            if (touchControlsRoot != null)
            {
                touchControlsRoot.SetActive(false);
            }
            if (moveTouchZone != null) moveTouchZone.ResetPointer();
            if (lookTouchZone != null) lookTouchZone.ResetPointer();

            var family = LabLocalization.Text(outcome.ReactionFamilyLabelVi, outcome.ReactionFamilyLabelEn);
            if (string.IsNullOrWhiteSpace(family)) family = outcome.IsRedox
                ? LabLocalization.Text("Oxi hóa–khử", "Redox") : DesktopLabGame.ZoneLabel(station);
            var context = family + "   ·   " + outcome.TemperatureC.ToString("0.#") + " °C   ·   "
                + (outcome.VolumeLitres * 1000d).ToString("0") + " mL";
            if (!string.IsNullOrEmpty(outcome.OrganicAroma))
                context += LabLocalization.Text("   ·   Hương trái cây", "   ·   Fruity");
            var observation = LocalizeObservation(outcome).Replace('\n', ' ').Trim();
            var end = observation.IndexOf(". ", System.StringComparison.Ordinal);
            reactionBoard.Write(context, outcome.Equation, end < 0 ? observation : observation.Substring(0, end + 1), outcome);
            reactionSkipText.text = LabLocalization.Text("Bỏ qua  ·  Space / E", "Skip  ·  Space / E");
            objectiveRail.SetSizeWithCurrentAnchors(RectTransform.Axis.Vertical, 42);
            guideCard.gameObject.SetActive(false);
            guideSafetyPanel.gameObject.SetActive(false);
            promptText.transform.parent.gameObject.SetActive(false);
            reactionOverlay.SetActive(true);
            firstPersonControls.SetActive(false);
            SetEquationVisibility(1f);
            SetInspectorVisible(inspectorVisible, true);
        }

        internal void SetEquationVisibility(float alpha)
        {
            boardVisibility.alpha = LabAccessibility.ReducedMotion ? 1f : Mathf.Clamp01(alpha);
        }

        public void HideReactionPresentation()
        {
            if (ReactionPresentationVisible)
            {
                reactionOverlay.SetActive(false);
                objectiveRail.SetSizeWithCurrentAnchors(RectTransform.Axis.Vertical, 114 + guideCard.rect.height);
                guideCard.gameObject.SetActive(true);
                guideSafetyPanel.gameObject.SetActive(true);
                promptText.transform.parent.gameObject.SetActive(!string.IsNullOrWhiteSpace(interactionPrompt));
                firstPersonControls.SetActive(true);
                SetInspectorVisible(inspectorVisible, true);
            }

            if (touchControlsRoot != null && !MainMenuVisible && !PauseMenuVisible && !SettingsVisible && !OperationsVisible)
            {
                touchControlsRoot.SetActive(touchControlsEnabled);
            }
        }

        private static (string name, string appearance, string solubility, string hazards, string handling, string use)
            ChemicalCopy(ChemicalDefinition chemical)
        {
            if (LabLocalization.IsEnglish)
                switch (chemical.Id)
                {
                    case "water": return ("Distilled water", "Clear, colourless liquid", "Miscible with many polar solvents", "Low risk under typical simulation conditions", "Keep equipment clean to avoid ion contamination.", "Solvent and control");
                    case "sodium-chloride": return ("Sodium chloride", "White cubic crystals", "35.9 g/100 mL H₂O · 25 °C", "Dust may cause mild irritation", "Avoid dust and close the container.", "Chloride solutions");
                    case "hydrochloric-acid": return ("Hydrochloric acid", "Clear solution, may fume", "Miscible with water", "Corrosive, irritating vapour", "Use the simulated hood and PPE.", "Acid–base titration");
                    case "sodium-hydroxide": return ("Sodium hydroxide", "White hygroscopic pellets", "Dissolves in water with heat release", "Strongly corrosive to skin and eyes", "Keep closed and watch for heat release.", "Base titration and hydroxide precipitation");
                    case "copper-sulfate": return ("Copper(II) sulfate pentahydrate", "Blue crystals", "≈ 32 g/100 mL H₂O · 20 °C", "Harmful if swallowed, hazardous to aquatic life", "Use gloves and separate heavy-metal waste.", "Cu(OH)₂ precipitation");
                    case "sulfuric-acid": return ("Sulfuric acid", "Colourless viscous liquid", "Mixing with water releases intense heat", "Highly corrosive, reacts vigorously with water and organics", "Use the simulated shield and monitor heat.", "Sulfate precipitation and acid catalysis");
                    case "potassium-permanganate": return ("Potassium permanganate", "Dark purple crystals", "≈ 6.4 g/100 mL H₂O · 20 °C", "Oxidizer, burn and environmental hazard", "Keep separate from reducing agents and organics.", "Redox titration");
                    case "barium-chloride": return ("Barium chloride dihydrate", "White crystals", "Readily soluble in water", "Toxic if swallowed", "Avoid skin contact and use the designated tray.", "Sulfate detection");
                    case "silver-nitrate": return ("Silver nitrate", "Light-sensitive colourless crystals", "Highly soluble in water", "Corrosive oxidizer, damages eyes and stains skin", "Protect from light and collect silver separately.", "Halide detection");
                    case "potassium-iodide": return ("Potassium iodide", "White crystals, sometimes yellowish", "≈ 144 g/100 mL H₂O · 25 °C", "Low risk in the model, avoid prolonged exposure", "Keep dry and away from strong oxidizers.", "PbI₂ precipitation");
                    case "lead-nitrate": return ("Lead(II) nitrate", "White crystals", "≈ 52 g/100 mL H₂O · 20 °C", "Toxic oxidizer, reproductive and environmental hazard", "Use the lead tray, avoid dust and separate waste.", "Lead iodide precipitation");
                    case "iron-chloride": return ("Iron(III) chloride hexahydrate", "Hygroscopic yellow-brown crystals", "Highly soluble in water", "Corrosive, irritating and staining", "Use gloves and close the container.", "Fe(OH)₃ precipitation");
                    case "ammonia": return ("Aqueous ammonia", "Colourless solution, pungent odour", "Miscible with water", "Corrosive, toxic and irritating vapour", "Use the simulated fume hood.", "Complex formation and acid–base reactions");
                    case "hydrogen-peroxide": return ("Hydrogen peroxide", "Clear liquid", "Miscible with water", "Oxidizer, burn hazard, releases O₂ on decomposition", "Avoid light and catalytic contamination.", "Oxygen evolution");
                    case "acetic-acid": return ("Acetic acid", "Colourless liquid, vinegar odour", "Miscible with water", "Concentrated solution is corrosive and flammable", "Check ventilation and heat sources.", "Weak acid titration");
                    case "calcium-carbonate": return ("Calcium carbonate", "White powder", "Almost insoluble in water", "Dust may irritate", "Avoid dust and keep closed.", "CO₂ evolution with acid");
                    case "zinc": return ("Zinc", "Blue-grey metal", "Insoluble in water, soluble in acid", "Flammable dust, releases H₂ with acids", "Avoid fine powder.", "Metal–acid reactions");
                    case "copper": return ("Copper", "Orange-red metal", "Insoluble in water", "Low risk in bulk, collect dust and copper salts separately", "Keep surfaces clean and avoid dust.", "Displacement with AgNO₃");
                    case "magnesium": return ("Magnesium", "Bright silver metal", "Very low solubility in cold water", "Ribbon and powder are flammable, releases H₂ with acids", "Keep water and CO₂ away from simulated magnesium fires.", "Metal reactivity");
                    case "manganese-dioxide": return ("Manganese(IV) oxide", "Dark brown powder", "Insoluble in water", "Harmful dust, neurological risk with prolonged exposure", "Avoid airborne dust.", "Catalytic decomposition of H₂O₂");
                }
            return (chemical.Name, chemical.Appearance, chemical.Solubility, chemical.Hazards, chemical.Handling, chemical.Use);
        }

        public void SetSelectedChemical(
            ChemicalDefinition chemical,
            float amountGrams,
            SynthesizedBatch batch = null,
            int inventoryCount = 0)
        {
            inspectedElement = null;
            var sheet = sampleSheet;
            var amount = batch == null ? amountGrams : System.Math.Min(amountGrams, batch.AvailableGrams);
            var formula = ChemicalFormulaFormatter.FormatFormula(chemical?.Formula);
            sampleWarning = chemical != null && ChemicalHazardClassifier.Classify(chemical).Severity >= HazardSeverity.Dangerous;
            SetSafety(game.CurrentOutcome?.SafetyViolation != true, game.CurrentOutcome?.Safety);
            heldMass = "  ·  " + amount.ToString("0.###") + " g";
            quickSelectionText.text = formula + heldMass;
            quickSelectionText.transform.parent.gameObject.SetActive(chemical != null);
            var inventory = inventoryCount + LabLocalization.Text(" lô  ·  I để chọn", " batches  ·  I to select");
            if (chemical == null)
            {
                sheet.Reset("—", LabLocalization.Text("Chưa cầm mẫu", "No sample in hand"));
                sheet.Fact("Kho hóa chất", "Storage", LabLocalization.Text("Nhắm vào chai và nhấn E.", "Aim at a bottle and press E."));
                sheet.Fact("Kho điều chế", "Inventory", inventory);
                sheet.Fact("Quy trình", "Workflow", LabLocalization.Text("Đặt mẫu lên khay trước khi nạp.", "Stage a sample on the tray before loading."));
                sheet.Fact("Kho điều chế", "Inventory", inventory, true);
                RefreshSheet(sheet);
                return;
            }

            var organic = OrganicLabChemistry.GetSample(chemical.Id);
            var matrix = batch != null && batch.MatrixBacked && chemical.Id.StartsWith("synth-", System.StringComparison.Ordinal);
            var family = chemical.FamilyLabel;
            if (LabLocalization.IsEnglish) family = family switch
            {
                "Axit" => "Acid", "Bazơ" => "Base", "Muối" => "Salt", "Kim loại" => "Metal",
                "Dung môi" => "Solvent", _ => "Oxide / peroxide"
            };
            var copy = ChemicalCopy(chemical);
            var name = organic?.Name ?? (batch == null ? copy.name : LabLocalization.Text("Lô ", "Batch ") + batch.BatchId.Substring(0, Mathf.Min(8, batch.BatchId.Length)));
            sheet.Reset(formula, name, organic == null ? family : LabOperationsConsole.FunctionalTags(organic),
                ChemicalFormulaFormatter.FormatFormula(organic?.structuralFormula));
            sheet.Metrics[0] = (LabLocalization.Text("Định lượng  [ / ]", "Amount  [ / ]"), amount.ToString("0.###") + " g");
            sheet.Metrics[1] = (LabLocalization.Text("Khối lượng mol", "Molar mass"),
                chemical.MolarMass > 0 ? chemical.MolarMass.ToString("0.###") + " g/mol" : "—");
            sheet.Metrics[2] = batch == null
                ? (LabLocalization.Text("Trạng thái", "Phase"), LabLocalization.Text(chemical.PhaseLabel, chemical.Phase.ToString()))
                : (LabLocalization.Text("Độ tinh khiết", "Purity"), (batch.PurityFraction * 100).ToString("0.0") + "%");
            if (batch != null)
            {
                sheet.Fact("Còn lại", "Remaining", batch.AvailableGrams.ToString("0.###") + " g");
                sheet.Fact("Phản ứng nguồn", "Source reaction", ChemicalFormulaFormatter.FormatEquation(batch.SourceEquation), true);
                sheet.Fact("Lô", "Batch", batch.BatchId + LabLocalization.Text(" · Bậc ", " · Depth ") + batch.SynthesisDepth, true);
            }
            if (matrix) MatrixBatchDetails(sheet, batch);
            else if (organic != null)
            {
                sheet.Fact("Nguồn", "Source", organic.Source);
                sheet.Fact("Mùi", "Aroma", organic.Aroma);
                sheet.Fact("Độ tan trong nước", "Water solubility", OrganicSolubility(organic.waterSolubility));
                sheet.Fact("Họ chất", "Family", organic.Family, true);
                sheet.Fact("Nhóm chức", "Functional groups", sheet.Tags, true);
                sheet.Fact("An toàn", "Safety", organic.Hazard, warning: !string.IsNullOrEmpty(organic.hazard));
                sheet.Fact("An toàn", "Safety", organic.Hazard, true);
            }
            else
            {
                sheet.Fact("Ngoại quan", "Appearance", copy.appearance);
                sheet.Fact("Độ tan", "Solubility", copy.solubility);
                sheet.Fact("Tính phản ứng", "Reactivity", LabLocalization.Text(chemical.ReactivitySummary, family switch
                {
                    "Acid" => "Neutralizes bases. Carbonates can release CO₂.",
                    "Base" => "Neutralizes acids. Some metal salts form hydroxide precipitates.",
                    "Salt" => "Ion exchange may form a precipitate, gas or weak electrolyte.",
                    "Metal" => "Displacement depends on the metal activity series.",
                    _ => copy.use
                }));
                sheet.Fact("An toàn", "Safety", copy.hazards, warning: sampleWarning);
                sheet.Fact("Thao tác", "Handling", copy.handling, true);
                sheet.Fact("Khối lượng riêng", "Density", PhysicalValue(chemical.Density), true);
                sheet.Fact("Nóng chảy", "Melting point", PhysicalValue(chemical.MeltingPoint), true);
                sheet.Fact("Sôi / phân hủy", "Boiling / decomposition", PhysicalValue(chemical.BoilingPoint), true);
                sheet.Fact("Ứng dụng", "Use", copy.use, true);
            }
            sheet.Fact("Kho điều chế", "Inventory", inventory, true);
            RefreshSheet(sheet);
        }

        private static string OrganicSolubility(string value) => LabLocalization.IsEnglish ? value : value switch
        {
            "Soluble" => "Tan", "Insoluble" => "Không tan", "Miscible" => "Trộn lẫn",
            "Poor" => "Khó tan", "Limited" => "Tan hạn chế", "SlightlySoluble" => "Ít tan", "Immiscible" => "Không trộn lẫn", _ => value
        };

        private static void MatrixBatchDetails(Sheet sheet, SynthesizedBatch batch)
        {
            var english = LabLocalization.IsEnglish;
            string Label(string vi, string en) => english ? en : vi;
            var family = batch.Family switch
            {
                GeneratedCompoundFamily.BinarySalt => Label("Muối nhị nguyên", "Binary salt"),
                GeneratedCompoundFamily.OxySalt => Label("Muối chứa oxi", "Oxysalt"),
                GeneratedCompoundFamily.Acid => Label("Axit", "Acid"),
                GeneratedCompoundFamily.Hydroxide => Label("Hiđroxit", "Hydroxide"),
                GeneratedCompoundFamily.MetalOxide => Label("Oxit kim loại", "Metal oxide"),
                GeneratedCompoundFamily.NonmetalOxide => Label("Oxit phi kim", "Nonmetal oxide"),
                GeneratedCompoundFamily.AmmoniumSalt => Label("Muối amoni", "Ammonium salt"),
                GeneratedCompoundFamily.Molecular => Label("Hợp chất phân tử", "Molecular compound"),
                _ => "—"
            };
            var solubility = batch.Solubility switch
            {
                CompoundSolubility.Soluble => Label("Tan", "Soluble"),
                CompoundSolubility.SlightlySoluble => Label("Ít tan", "Slightly soluble"),
                CompoundSolubility.Insoluble => Label("Không tan", "Insoluble"),
                CompoundSolubility.ReactsWithWater => Label("Phản ứng với nước", "Reacts with water"),
                _ => Label("Chưa xác định", "Unknown")
            };
            var hazards = new List<string>();
            void Flag(ChemicalHazardFlags flag, string vi, string en)
            {
                if ((batch.Hazards & flag) != 0) hazards.Add(Label(vi, en));
            }
            Flag(ChemicalHazardFlags.Corrosive, "Ăn mòn", "Corrosive");
            Flag(ChemicalHazardFlags.Toxic, "Độc", "Toxic");
            Flag(ChemicalHazardFlags.Oxidizer, "Chất oxi hóa", "Oxidizer");
            Flag(ChemicalHazardFlags.EnvironmentalHazard, "Nguy hại môi trường", "Environmental hazard");
            Flag(ChemicalHazardFlags.WaterReactive, "Phản ứng với nước", "Water reactive");
            Flag(ChemicalHazardFlags.GasReleasePotential, "Có thể sinh khí", "Possible gas release");
            Flag(ChemicalHazardFlags.HeavyMetal, "Kim loại nặng", "Heavy metal");
            Flag(ChemicalHazardFlags.Carcinogenic, "Gây ung thư", "Carcinogenic");
            sheet.Tags = family + " · " + solubility;
            sheet.Fact("Ngoại quan", "Appearance", batch.Appearance);
            sheet.Fact("An toàn", "Safety", hazards.Count == 0 ? Label("Chưa có cờ nguy hại", "No hazard flags recorded")
                : string.Join(" · ", hazards), warning: hazards.Count > 0);
            sheet.Fact("Dữ liệu ma trận", "Matrix data", batch.Confidence == CompoundConfidence.Reviewed
                ? Label("Tính chất đã duyệt", "Reviewed properties") : Label("Suy diễn từ quy tắc", "Rule-derived properties"), true);
        }

        internal bool RefreshElement()
        {
            if (inspectedElement == null || activeSheet != sampleSheet || !inspectorVisible) return false;
            SetSelectedElement(inspectedElement);
            return true;
        }

        private static (string name, string appearance, string properties, string source) ElementCopy(PeriodicElementDefinition e)
        {
            if (LabLocalization.IsEnglish)
                switch (e.Symbol)
                {
                    case "H": return ("Hydrogen", "Colourless", "Burns to form H₂O and reduces some metal oxides.", "Water, organic matter and traces in air");
                    case "He": return ("Helium", "Colourless", "Inert under ordinary conditions.", "Natural gas and radioactive decay");
                    case "Li": return ("Lithium", "Soft silver metal", "Reacts with water and halogens, less readily than Na or K.", "Spodumene, lepidolite and brines");
                    case "Be": return ("Beryllium", "Steel grey", "Amphoteric oxide and hydroxide. Powder and compounds are toxic.", "Beryl");
                    case "B": return ("Boron", "Dark brown metalloid", "Stable at ambient temperature. Forms B₂O₃ and borates.", "Borax and kernite");
                    case "C": return ("Carbon", "Black graphite or clear diamond", "Forms CO or CO₂ on burning. A reducing agent at high temperatures.", "Coal, carbonates and organic matter");
                    case "N": return ("Nitrogen", "Colourless", "N₂ is relatively inert. Catalytic reaction with H₂ requires heat and pressure.", "About 78% of air by volume");
                    case "O": return ("Oxygen", "Colourless", "An oxidizer that supports combustion and respiration.", "About 21% of air, also oxides and water");
                    case "F": return ("Fluorine", "Pale yellow", "Powerful oxidizer that reacts with most elements.", "Compounds such as fluorite");
                    case "Ne": return ("Neon", "Colourless", "Inert. Glows red-orange in a discharge.", "Traces in air");
                    case "Na": return ("Sodium", "Soft silver metal", "Reacts vigorously with water to form NaOH and H₂.", "Rock salt and seawater");
                    case "Mg": return ("Magnesium", "Bright silver metal", "Burns white to form MgO. Releases H₂ with dilute acids.", "Dolomite, magnesite and seawater");
                    case "Al": return ("Aluminium", "Silvery white", "Protective oxide film. Al₂O₃ and Al(OH)₃ are amphoteric.", "Bauxite");
                    case "Si": return ("Silicon", "Blue-grey metalloid", "Stable at ambient temperature. Reacts with halogens, alkalis and O₂ on heating.", "Silicates, sand and quartz");
                    case "P": return ("Phosphorus", "Waxy white or dark red", "White phosphorus is reactive and toxic. Forms P₄O₁₀ on burning.", "Phosphorite and apatite");
                    case "S": return ("Sulfur", "Yellow crystals", "Burns blue to form SO₂ and forms sulfides with metals.", "Native sulfur, sulfides and sulfates");
                    case "Cl": return ("Chlorine", "Yellow-green", "Toxic oxidizer. Reacts with H₂ and many metals.", "Chlorides, especially NaCl");
                    case "Ar": return ("Argon", "Colourless", "Inert under ordinary conditions.", "About 0.93% of air");
                    case "K": return ("Potassium", "Soft silver metal", "Reacts vigorously with water. Violet flame.", "Sylvite and carnallite");
                    case "Ca": return ("Calcium", "Silvery white", "Water produces Ca(OH)₂ and H₂. Orange-red flame.", "Limestone, gypsum and apatite");
                    case "Sc": return ("Scandium", "Silver metal", "Oxidizes slowly in air and reacts with dilute acids.", "Rare-earth minerals");
                    case "Ti": return ("Titanium", "Silver grey", "A TiO₂ film resists corrosion. More reactive when hot.", "Ilmenite and rutile");
                    case "V": return ("Vanadium", "Silver grey", "Different oxidation states give distinct solution colours.", "Vanadinite and titanium–iron ores");
                    case "Cr": return ("Chromium", "Shiny silver", "Cr(III) is relatively stable. Cr(VI) is oxidizing and toxic.", "Chromite FeCr₂O₄");
                    case "Mn": return ("Manganese", "Silver grey", "KMnO₄ is a strong oxidizer. MnO₂ catalyses H₂O₂ decomposition.", "Pyrolusite MnO₂");
                    case "Fe": return ("Iron", "Silver grey", "Reacts with dilute acids and corrodes in moist air.", "Hematite, magnetite and siderite");
                    case "Co": return ("Cobalt", "Blue grey", "Oxidizes on heating. Co(II) can appear pink or blue depending on ligands.", "Cobaltite and nickel–copper ores");
                    case "Ni": return ("Nickel", "Silvery white", "Corrosion resistant and catalytic. Ni(II) salts are often green.", "Pentlandite and laterite");
                    case "Cu": return ("Copper", "Orange red", "Reacts with oxidizers and displaces Ag from AgNO₃.", "Chalcopyrite, malachite and native copper");
                    case "Zn": return ("Zinc", "Blue grey", "ZnO and Zn(OH)₂ are amphoteric. Dilute acids release H₂.", "Sphalerite ZnS");
                    case "Ga": return ("Gallium", "Soft silver metal", "Melts near body temperature. Ga(III) predominates.", "Bauxite and zinc ores");
                    case "Ge": return ("Germanium", "Silver-grey metalloid", "Semiconductor. GeO₂ is weakly acidic.", "Zinc ores and coal");
                    case "As": return ("Arsenic", "Brittle steel grey", "Many compounds are highly toxic. Forms As₂O₃ and As₂O₅.", "Arsenopyrite FeAsS");
                    case "Se": return ("Selenium", "Grey or red", "Similar to sulfur. Essential in traces and toxic in excess.", "Metal sulfide ores");
                    case "Br": return ("Bromine", "Volatile red-brown liquid", "Oxidizing and less reactive than chlorine. Toxic vapour.", "Seawater and brines");
                    case "Kr": return ("Krypton", "Colourless", "Very inert. Some fluorides form under special conditions.", "Traces in air");
                    case "Rb": return ("Rubidium", "Soft silver metal", "Ignites in moist air and reacts vigorously with water.", "Lepidolite and pollucite");
                    case "Sr": return ("Strontium", "Silver metal", "Reacts with water. Salts give a crimson flame.", "Celestine SrSO₄ and strontianite");
                    case "Ag": return ("Silver", "Bright white metal", "Ag⁺ precipitates with Cl⁻, Br⁻ and I⁻.", "Acanthite and lead–zinc–copper ores");
                    case "Cd": return ("Cadmium", "Bluish white", "Toxic metal and compounds. CdS is yellow.", "By-product of zinc refining");
                    case "Sn": return ("Tin", "Silvery white", "SnO₂ is amphoteric. Sn(II) is reducing.", "Cassiterite SnO₂");
                    case "I": return ("Iodine", "Dark violet crystals", "Sublimes to violet vapour and forms a blue complex with starch.", "Iodides in seawater and brines");
                    case "Xe": return ("Xenon", "Colourless", "Noble gas that forms fluorides and oxides.", "Traces in air");
                    case "Cs": return ("Caesium", "Pale gold", "Highly reactive. Explosive contact with water.", "Pollucite");
                    case "Ba": return ("Barium", "Silvery white", "BaSO₄ is white and poorly soluble. Soluble salts are toxic.", "Barite BaSO₄ and witherite BaCO₃");
                    case "W": return ("Tungsten", "Steel grey", "Heat resistant. Acidic WO₃ forms tungstates.", "Wolframite and scheelite");
                    case "Pt": return ("Platinum", "Grey white", "Stable noble metal and catalyst. Dissolves in aqua regia.", "Nickel–copper sulfide ores and placer deposits");
                    case "Au": return ("Gold", "Yellow metal", "Very unreactive. Dissolves in aqua regia.", "Native gold and sulfide ores");
                    case "Hg": return ("Mercury", "Silver droplets", "Forms amalgams. Vapour and compounds are highly toxic.", "Cinnabar HgS");
                    case "Pb": return ("Lead", "Soft blue grey", "Insoluble salts passivate the surface. Compounds are toxic and bioaccumulative.", "Galena PbS");
                    case "Ra": return ("Radium", "Radioactive silver white", "Highly radioactive with chemistry similar to barium.", "Traces in uranium ores");
                    case "U": return ("Uranium", "Radioactive silver grey", "Oxidizes readily. Uranyl compounds are often yellow. Toxic and radioactive.", "Uraninite and phosphate ores");
                }
            return (e.Name, e.Appearance, e.ChemicalProperties, e.Occurrence);
        }

        private static string PhysicalValue(string value)
        {
            if (!LabLocalization.IsEnglish || string.IsNullOrEmpty(value)) return value;
            value = System.Text.RegularExpressions.Regex.Replace(value, @"(?<=\d)\.(?=\d{3}(?:\D|$))", "");
            return value.Replace("Không đông ở 1 atm", "Does not freeze at 1 atm").Replace("than chì", "graphite")
                .Replace("P trắng", "white P").Replace("Thăng hoa", "Sublimes").Replace("Khoảng", "≈")
                .Replace("khoảng", "≈").Replace("Mất nước từ", "Dehydrates from").Replace("mất nước", "dehydration")
                .Replace("Phân hủy trước khi sôi", "Decomposes before boiling").Replace("Phân hủy", "Decomposes")
                .Replace("phân hủy", "decomposition").Replace("dung dịch đậm đặc", "concentrated solution")
                .Replace("dung dịch", "solution").Replace("Phụ thuộc nồng độ", "Concentration dependent")
                .Replace(',', '.');
        }

        public void SetSelectedElement(PeriodicElementDefinition element)
        {
            if (element == null) return;
            inspectedElement = element;
            var sheet = sampleSheet;
            var copy = ElementCopy(element);
            sheet.Reset(element.AtomicNumber + "   " + element.Symbol, copy.name,
                LabLocalization.Text(element.CategoryLabel, System.Text.RegularExpressions.Regex.Replace(element.Category.ToString(), "([a-z])([A-Z])", "$1 $2")), element.ElectronConfiguration);
            sheet.Metrics[0] = (LabLocalization.Text("Nguyên tử khối", "Atomic mass"), element.AtomicMass.ToString("0.###") + " u");
            sheet.Metrics[1] = (LabLocalization.Text("Chu kỳ", "Period"), element.Period.ToString());
            sheet.Metrics[2] = (LabLocalization.Text("Nhóm", "Group"), element.Group > 0 ? element.Group.ToString() : "—");
            sheet.Fact("Trạng thái · 25 °C", "Phase · 25 °C", LabLocalization.Text(element.Phase, element.Phase == "Khí" ? "Gas" : element.Phase == "Lỏng" ? "Liquid" : "Solid"));
            sheet.Fact("Ngoại quan", "Appearance", copy.appearance);
            sheet.Fact("Số oxi hóa", "Oxidation states", element.OxidationStates);
            sheet.Fact("Tính chất", "Properties", copy.properties, true);
            sheet.Fact("Khối lượng riêng", "Density", PhysicalValue(element.Density), true);
            sheet.Fact("Nóng chảy", "Melting point", PhysicalValue(element.MeltingPoint), true);
            sheet.Fact("Sôi / thăng hoa", "Boiling / sublimation", PhysicalValue(element.BoilingPoint), true);
            sheet.Fact("Trong tự nhiên", "Occurrence", copy.source, true);
            ShowChemicalSection();
        }

        public void SetVessel(IReadOnlyList<VesselAddition> additions, ReactionOutcome outcome, LabStation station)
        {
            if (outcome == null) return;
            var sheet = vesselSheet;
            var title = outcome.OrganicLab && outcome.Status == ReactionStatus.Reaction
                ? LabLocalization.Text(outcome.ReactionFamilyLabelVi, outcome.ReactionFamilyLabelEn)
                : LabLocalization.Text(outcome.Title, LocalizeReactionStatus(outcome.Status));
            if (outcome.ProductCollected) title = LabLocalization.Text("Đã thu · cần dọn bình", "Collected · cleanup required");
            sheet.Reset(ChemicalFormulaFormatter.FormatEquation(outcome.Equation), title, DesktopLabGame.ZoneLabel(station),
                LabLocalization.Text(outcome.ReactionFamilyLabelVi, outcome.ReactionFamilyLabelEn));
            sheet.Metrics[0] = (LabLocalization.Text("Nhiệt độ", "Temperature"), outcome.TemperatureC.ToString("0.#") + " °C");
            sheet.Metrics[1] = (LabLocalization.Text("Thể tích", "Volume"), (outcome.VolumeLitres * 1000).ToString("0.#") + " mL");
            sheet.Metrics[2] = outcome.OrganicLab
                ? (LabLocalization.Text("Lý thuyết", "Theoretical"), outcome.TheoreticalProductGrams.ToString("0.###") + " g")
                : ("pH", outcome.EstimatedPH.ToString("0.00"));
            var contents = new List<string>();
            if (additions != null)
                foreach (var addition in additions)
                {
                    var definition = RuntimeChemicalRegistry.GetChemical(addition.ChemicalId);
                    contents.Add(ChemicalFormulaFormatter.FormatFormula(definition?.Formula ?? addition.ChemicalId)
                        + "   " + addition.Grams.ToString("0.###") + " g"
                        + (definition != null && definition.MolarMass > 0 ? "  ·  " + (addition.Grams / definition.MolarMass).ToString("0.####") + " mol" : ""));
                }
            sheet.Fact("Quan sát", "Observation", LocalizeObservation(outcome));
            sheet.Fact("Thành phần đã nạp", "Loaded inputs", string.Join("\n", contents));
            if (outcome.ReactionCommitted)
                sheet.Fact("Tiếp theo", "Next", outcome.ProductCollected || outcome.OrganicLab
                    ? LabLocalization.Text("Dọn bình tại bồn rửa.", "Clean the vessel at the sink.")
                    : outcome.Effect == ReactionEffect.Gas
                        ? LabLocalization.Text("C · cần tủ hút và bình rửa khí.", "C · requires hood and gas trap.")
                        : LabLocalization.Text("C · thu một lần rồi dọn bình.", "C · collect once, then wash."));
            if (outcome.Hazard != null)
                sheet.Fact("Khí / hơi", "Gas / vapour", ChemicalFormulaFormatter.FormatFormula(outcome.Hazard.Formula)
                    + " · " + outcome.Hazard.Warning,
                    warning: outcome.Hazard.IsHazardous);
            sheet.Fact("An toàn", "Safety", LabLocalization.Text(outcome.Safety, "Check PPE, ventilation and isolation warnings."), true, outcome.SafetyViolation);
            sheet.Fact("Điều kiện", "Conditions", LocalizeCondition(outcome), true);
            sheet.Fact("Xúc tác", "Catalyst", LocalizeCatalyst(outcome.CatalystSummary), true);
            if (outcome.Status == ReactionStatus.Reaction)
            {
                sheet.Fact("Nguồn", "Source", outcome.OrganicLab ? LabLocalization.Text("Mô hình hữu cơ", "Organic model")
                    : outcome.GeneratedByRule ? LabLocalization.Text("Luật suy diễn", "Inference rule")
                    : LabLocalization.Text("Phản ứng đã duyệt", "Reviewed reaction"), true);
                sheet.Fact("Động học", "Kinetics", outcome.RateClass + " · " + outcome.RateMultiplier.ToString("0.00")
                    + "× · " + outcome.EstimatedCompletionSeconds.ToString("0.0") + " s", true);
                sheet.Fact("Chất giới hạn", "Limiting reagent", ChemicalFormulaFormatter.FormatFormula(
                    RuntimeChemicalRegistry.GetChemical(outcome.LimitingChemicalId)?.Formula), true);
                sheet.Fact("Sản lượng lý thuyết", "Theoretical yield", outcome.TheoreticalProductGrams.ToString("0.###")
                    + " g " + ChemicalFormulaFormatter.FormatFormula(outcome.Reaction?.ProductFormula), true);
                if (!outcome.OrganicLab)
                    sheet.Fact("Ước tính thu được", "Estimated recovery", outcome.EstimatedProductGrams.ToString("0.###")
                        + " g  ·  " + (outcome.ProductPurity * 100).ToString("0.#") + "%", true);
                if (outcome.IsRedox) sheet.Fact("Trao đổi electron", "Electron transfer", outcome.ElectronTransferCount + " e⁻", true);
                if (outcome.GeneratedByRule)
                {
                    sheet.Fact("Cơ sở ước tính", "Estimation basis", outcome.RuleFamily + " · " + outcome.ProductConfidence
                        + "\n" + outcome.GeneratedPropertyBasis, true);
                    if (outcome.ProductHazards != ChemicalHazardFlags.None)
                        sheet.Fact("Nguy hại", "Product hazards", outcome.ProductHazards.ToString(), true, true);
                }
                if (outcome.ReactionCommitted)
                    sheet.Fact("Đầu vào / đã thu / chênh lệch", "Input / collected / difference",
                        outcome.RecordedInputGrams.ToString("0.###") + " g  /  " + outcome.CollectedProductGrams.ToString("0.###")
                        + " g  /  " + outcome.UnallocatedInputGrams.ToString("0.###") + " g", true);
            }
            RefreshSheet(sheet);
        }

        public void ShowChemicalSection() => SelectSheet(sampleSheet);
        public void ShowVesselSection() => SelectSheet(vesselSheet);

        private void SelectSheet(Sheet sheet)
        {
            if (activeSheet != sheet) showSpecs = false;
            activeSheet = sheet;
            RefreshSheet(sheet);
        }

        public void SetInspectorVisible(bool visible, bool immediate = false)
        {
            if (visible && !inspectorVisible)
            {
                showSpecs = false;
                RefreshSheet(activeSheet);
            }
            inspectorVisible = visible;
            visible = visible && !ReactionPresentationVisible;
            if (inspectorGroup == null || inspectorRect == null)
            {
                return;
            }

            if (inspectorAnimation != null)
            {
                StopCoroutine(inspectorAnimation);
                inspectorAnimation = null;
            }

            if (immediate || LabAccessibility.ReducedMotion)
            {
                inspectorGroup.alpha = visible ? 1f : 0f;
                inspectorGroup.interactable = visible;
                inspectorGroup.blocksRaycasts = visible;
                inspectorRect.anchoredPosition = InspectorPosition(visible);
                inspectorPanel.SetActive(visible);
                return;
            }

            inspectorAnimation = StartCoroutine(AnimateInspector(visible));
        }

        public void SetPaused(bool paused)
        {
            if (!paused)
            {
                HideMenus();
                return;
            }

            ShowPauseMenu();
        }

        public void ShowMainMenu()
        {
            RefreshLobbySummary();
            SetMenuState(true, false, false);
            settingsReturnToMainMenu = true;
            if (mainMenuStartButton != null)
            {
                mainMenuStartButton.Select();
            }
        }

        public void ShowPauseMenu()
        {
            SetMenuState(false, true, false);
            settingsReturnToMainMenu = false;
            if (resumeButton != null)
            {
                resumeButton.Select();
            }
        }

        public void ShowSettingsFromMainMenu()
        {
            settingsReturnToMainMenu = true;
            ShowSettings();
        }

        public void ShowSettingsFromPauseMenu()
        {
            settingsReturnToMainMenu = false;
            ShowSettings();
        }

        public void ReturnFromSettings()
        {
            if (settingsReturnToMainMenu)
            {
                ShowMainMenu();
            }
            else
            {
                ShowPauseMenu();
            }
        }

        public void HideMenus()
        {
            SetMenuState(false, false, false);
        }

        public void RefreshLanguage()
        {
            DisplayLanguage = LabLocalization.Current;
            SetNamedText("Pause Title", "TẠM DỪNG THỰC HÀNH", "PRACTICAL PAUSED");
            SetNamedText(
                "Pause Copy",
                "CHỈ ĐƯỜNG\n"
                + "G — bật/tắt gợi ý. H — hướng dẫn nhanh. Tab / Q — nhiệm vụ. B — cửa hàng & xây lab.\n\n"
                + "QUY TRÌNH VẬT LÝ\n"
                + "Lấy chai → đặt xuống khay → nhấn E / F tại bình để nạp.\n"
                + "Phản ứng không xảy ra khi hóa chất còn trên tay.\n\n"
                + "ĐIỀU KHIỂN\n"
                + "WASD — đi · Shift — chạy · Ctrl — cúi · E — tương tác · 1–9 — mẫu · I — đổi lô\n"
                + "F6 — mặt nạ · F7 — rửa khí · F8 — pha loãng · R / Shift+R — ±25 °C · C — thu lô\n"
                + "V — chi tiết · O — Lab tự do · M / F9 — âm thanh · F10 — giảm chuyển động",
                "MISSION GUIDE\n"
                + "G — tips. H — quick guide. Tab / Q — missions. B — shop & builder.\n\n"
                + "PHYSICAL WORKFLOW\n"
                + "Take bottle → place on tray → press E / F at the vessel to load.\n"
                + "No reaction occurs while a chemical is still in your hand.\n\n"
                + "CONTROLS\n"
                + "WASD — walk · Shift — run · Ctrl — crouch · E — interact · 1–9 — samples · I — batches\n"
                + "F6 — respirator · F7 — gas trap · F8 — dilute · R / Shift+R — ±25 °C · C — collect\n"
                + "V — inspector · O — Free Lab · M / F9 — audio · F10 — reduced motion");
            SetNamedText("Main Menu Eyebrow", "PHÒNG THÍ NGHIỆM 3D", "3D LABORATORY");
            SetNamedText("Main Menu Mission", "MÔ PHỎNG THỰC HÀNH", "INTERACTIVE SIMULATION");
            SetNamedText("Main Menu Copy",
                "Lấy mẫu → đặt lên khay → nạp vào bình → quan sát & thu hồi.\nTheo dõi tiến độ chiến dịch và nâng cấp 3D trong Cửa hàng.",
                "Pick sample → stage on tray → load vessel → observe & collect.\nTrack campaign progress and install 3D lab upgrades in the Shop.");
            SetNamedText("Settings Title", "CÀI ĐẶT", "SETTINGS");
            SetNamedText(
                "Settings Copy",
                "Các thay đổi được lưu tự động cho lần chạy tiếp theo.",
                "Changes are saved automatically for the next session.");
            SetNamedText("Wordmark", "Phòng hóa học 3D", "Chemistry Lab 3D");
            SetNamedText("WASD Shortcut Label", "Di chuyển", "Move");
            SetNamedText("1–9 Shortcut Label", "Chọn mẫu", "Sample");
            SetNamedText("Tab Shortcut Label", "Nhiệm vụ", "Missions");
            SetNamedText("O Shortcut Label", "Lab tự do", "Free Lab");
            SetNamedText("Esc Shortcut Label", "Tạm dừng", "Pause");
            operations?.Refresh(false);
            RefreshStationWarnings();
            SetButtonLabel("Help Button", "Hướng dẫn", "Guide");
            SetButtonLabel("Resume Button", "BẮT ĐẦU / TIẾP TỤC THỰC HÀNH", "START / RESUME PRACTICAL");
            SetButtonLabel("Settings Button", "CÀI ĐẶT", "SETTINGS");
            SetButtonLabel("Back To Main Menu Button", "VỀ MÀN HÌNH CHÍNH", "BACK TO MAIN MENU");
            SetButtonLabel("Start Game Button", "VÀO PHÒNG LAB", "ENTER LAB");
            SetButtonLabel("Lobby Shop Button", "CỬA HÀNG & XÂY DỰNG", "SHOP & BUILDER");
            SetButtonLabel("Lobby Organic Button", "LAB HỮU CƠ", "FREE LAB");
            SetButtonLabel("Lobby Guide Button", "HƯỚNG DẪN", "GUIDE");
            SetButtonLabel("Main Menu Settings Button", "CÀI ĐẶT", "SETTINGS");
            SetButtonLabel("Main Menu Quit Button", "THOÁT", "QUIT");
            SetButtonLabel("Lobby Cam 0", "Bàn giữa", "Bench");
            SetButtonLabel("Lobby Cam 1", "Tủ hút", "Hood");
            SetButtonLabel("Lobby Cam 2", "Toàn cảnh", "Overview");
            SetNamedText("Settings Col Display", "HIỂN THỊ & ĐỒ HỌA", "DISPLAY & GRAPHICS");
            SetNamedText("Settings Col Audio", "ÂM THANH & CHUỘT", "AUDIO & INPUT");
            SetButtonLabel("Settings Back Button", "QUAY LẠI", "BACK");
            onboarding?.RefreshLanguage();
            RefreshLobbySummary();
            RefreshSettingsValues();
            SetButtonLabel("Reaction Skip Button", "BỎ QUA", "SKIP");
            SetButtonLabel("Touch Interact Button", "E · TƯƠNG TÁC", "E · INTERACT");
            SetButtonLabel("Touch Inspect Button", "V · PHÂN TÍCH", "V · INSPECT");
            SetButtonLabel("Touch Put Away Button", "BS · CẤT MẪU", "BS · PUT AWAY");
            SetNamedText("Inspector Title", "Phiếu tham khảo", "Lab reference");
            SetButtonLabel("Sheet Overview", "Tổng quan", "Overview");
            SetButtonLabel("Sheet Specs", "Chi tiết & An toàn", "Specs & Safety");
            SetButtonLabel("Touch Pause Button", "ESC · DỪNG", "ESC · PAUSE");
            SetButtonLabel("Touch Amount Minus Button", "[ -1g", "[ -1g");
            SetButtonLabel("Touch Amount Plus Button", "] +1g", "] +1g");
            SetButtonLabel("Touch Heat Button", "NHIỆT +", "HEAT +");
            SetButtonLabel("Touch Cool Button", "NHIỆT -", "COOL -");
            SetButtonLabel("Touch Dilute Button", "F8 · LOÃNG", "F8 · DILUTE");
            SetButtonLabel("Touch Collect Button", "C · THU HỒI", "C · COLLECT");
            SetButtonLabel("Touch Inventory Button", "I · KHO", "I · INVENTORY");
            SetButtonLabel("Inspector Close Button", "ĐÓNG · V", "CLOSE · V");
            SetButtonLabel("Inspector Heat Button", "+25°C", "+25°C");
            SetButtonLabel("Inspector Cool Button", "-25°C", "-25°C");
            SetButtonLabel("Inspector Dilute Button", "LOÃNG", "DILUTE");
            SetButtonLabel("Inspector Collect Button", "THU HỒI", "COLLECT");
            SetButtonLabel("Inspector Put Away Button", "CẤT", "STORE");
            SetButtonLabel("Inspector Inventory Button", "KHO", "BATCH");
            if (languageButtonText != null)
            {
                languageButtonText.text = LabLocalization.IsEnglish
                    ? "LANGUAGE · ENGLISH"
                    : "NGÔN NGỮ · TIẾNG VIỆT";
            }
        }

        public void SetAccessibilityState(bool reducedMotion)
        {
            if (reducedMotion && inspectorAnimation != null) SetInspectorVisible(inspectorVisible, true);
            foreach (var button in rootCanvas.GetComponentsInChildren<Button>(true))
            {
                var colors = button.colors;
                colors.fadeDuration = reducedMotion ? 0f : LabTheme.DurationMicro;
                button.colors = colors;
            }
            if (reducedMotionButtonText != null)
            {
                reducedMotionButtonText.text = reducedMotion
                    ? LabLocalization.Text("GIẢM CHUYỂN ĐỘNG · BẬT", "REDUCED MOTION · ON")
                    : LabLocalization.Text("GIẢM CHUYỂN ĐỘNG · TẮT", "REDUCED MOTION · OFF");
            }
        }

        public void SetAudioState(bool enabled)
        {
            var state = enabled
                ? LabLocalization.Text("BẬT", "ON")
                : LabLocalization.Text("TẮT", "OFF");
            if (audioButtonText != null)
            {
                audioButtonText.text = LabLocalization.Text("ÂM THANH · ", "AUDIO · ") + state;
            }
        }

        public void SetFullscreenState(bool fullscreen)
        {
            if (fullscreenButtonText != null)
            {
                fullscreenButtonText.text = fullscreen
                    ? LabLocalization.Text("MÀN HÌNH · TOÀN MÀN HÌNH", "DISPLAY · FULLSCREEN")
                    : LabLocalization.Text("MÀN HÌNH · CỬA SỔ", "DISPLAY · WINDOWED");
            }
        }

        public void SetDebugVisible(bool visible)
        {
            if (debugPanel != null)
            {
                debugPanel.SetActive(visible);
            }
        }

        public void SetDebugText(string content)
        {
            if (debugText != null)
            {
                debugText.text = content;
            }
        }

        public void ShowTransient(string message, bool warning = false)
        {
            if (transientText == null)
            {
                return;
            }

            if (transientAnimation != null)
            {
                StopCoroutine(transientAnimation);
            }

            transientText.text = message;
            var strip = (RectTransform)transientText.transform.parent;
            strip.SetSizeWithCurrentAnchors(RectTransform.Axis.Horizontal,
                Mathf.Clamp(transientText.preferredWidth + 34, 180, 790));
            transientText.color = warning ? LabTheme.UiHazard : LabTheme.UiText;
            transientText.transform.parent.gameObject.SetActive(true);
            transientAnimation = StartCoroutine(HideTransientLater());
        }

        private void BuildInterface()
        {
            var eventSystem = UnityEngine.Object.FindAnyObjectByType<EventSystem>();
            if (eventSystem == null)
            {
                var eventSystemObject = new GameObject(
                    "Desktop UI Event System",
                    typeof(EventSystem),
                    typeof(StandaloneInputModule));
                eventSystemObject.transform.SetParent(transform, false);
                eventSystem = eventSystemObject.GetComponent<EventSystem>();
            }
            else if (eventSystem.GetComponent<BaseInputModule>() == null)
            {
                eventSystem.gameObject.AddComponent<StandaloneInputModule>();
            }

            var canvasObject = new GameObject(
                "Desktop HUD",
                typeof(Canvas),
                typeof(CanvasScaler),
                typeof(GraphicRaycaster));
            canvasObject.transform.SetParent(transform, false);
            canvasObject.layer = 5; // UI, excluded from the room probes and HDR scene pass
            rootCanvas = canvasObject.GetComponent<Canvas>();
            rootCanvas.renderMode = RenderMode.ScreenSpaceOverlay;
            rootCanvas.sortingOrder = 100;

            var scaler = canvasObject.GetComponent<CanvasScaler>();
            scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
            scaler.referenceResolution = new Vector2(LabTheme.ReferenceWidth, LabTheme.ReferenceHeight);
            scaler.screenMatchMode = CanvasScaler.ScreenMatchMode.MatchWidthOrHeight;
            scaler.matchWidthOrHeight = 0.5f;

            touchControlsEnabled = Application.isMobilePlatform || Input.touchSupported
                || System.Array.IndexOf(System.Environment.GetCommandLineArgs(), "-touchControls") >= 0;
            // Insets all HUD/menu elements once; child touch zones share this safe rectangle.
            var safeRoot = new GameObject("Safe HUD Content", typeof(RectTransform), typeof(LabSafeAreaHandler));
            safeRoot.layer = canvasObject.layer;
            safeRoot.transform.SetParent(canvasObject.transform, false);
            safeRoot.GetComponent<LabSafeAreaHandler>().ApplySafeArea();
            canvasObject = new GameObject("Gameplay", typeof(RectTransform), typeof(CanvasGroup));
            canvasObject.layer = safeRoot.layer;
            canvasObject.transform.SetParent(safeRoot.transform, false);
            Stretch((RectTransform)canvasObject.transform, Vector2.zero, Vector2.one, Vector2.zero, Vector2.zero);
            gameplayHud = canvasObject.GetComponent<CanvasGroup>();

            var left = new Vector2(0f, 1f);
            var right = Vector2.one;
            objectiveRail = (RectTransform)CreatePanel("Objective strip", canvasObject.transform, left, left, left,
                new Vector2(16f, -258f), new Vector2(438f, -16f), LabTheme.WithAlpha(LabTheme.UiBackground, .86f)).transform;
            var topBar = CreatePanel("Edge HUD", canvasObject.transform, left, left, left,
                new Vector2(16f, -58f), new Vector2(438f, -16f), Color.clear);
            Hairline(topBar.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, .45f));
            CreateText("Wordmark", topBar.transform, "", displayFont, 21, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleLeft, Vector2.zero, Vector2.one,
                new Vector2(16f, 0f), new Vector2(-146f, 0f));
            CreateButton("Help Button", topBar.transform, "",
                new Vector2(304f, 5f), new Vector2(412f, 37f), game.OpenHelpFromUi);

            var station = CreatePanel("Station readout", canvasObject.transform, right, right, right,
                new Vector2(-600f, -56f), new Vector2(-16f, -16f), LabTheme.UiBackground);
            Hairline(station.transform, LabTheme.UiCyan);
            zoneText = CreateText("Zone", station.transform, "", bodyFont, 18, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                new Vector2(10f, 0f), new Vector2(-365f, 0f));
            CreatePanel("Station Rule", station.transform, Vector2.zero, Vector2.zero, Vector2.zero,
                new Vector2(224f, 8f), new Vector2(225f, 32f), LabTheme.UiButtonHover);
            temperatureText = CreateText("Temperature", station.transform, "", bodyFont, 17, FontStyle.Normal,
                LabTheme.UiText, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                new Vector2(230f, 0f), new Vector2(-142f, 0f));
            var status = CreatePanel("Safety indicator", station.transform, Vector2.zero, Vector2.one, Vector2.zero,
                new Vector2(451f, 5f), new Vector2(-9f, -5f), Color.clear);
            statusDot = CreateText("Status dot", station.transform, "●", bodyFont, 13, FontStyle.Normal,
                LabTheme.UiSuccess, TextAnchor.MiddleCenter, Vector2.zero, Vector2.zero,
                new Vector2(439f, 0f), new Vector2(457f, 40f));
            safetyText = CreateText("Safety", status.transform, "", bodyFont, 16, FontStyle.Bold,
                LabTheme.UiSuccess, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one, Vector2.zero, Vector2.zero);

            CreateMissionGuide(canvasObject.transform);
            CreateSafetyPanel(canvasObject.transform);
            CreateMissionBoard(canvasObject.transform);

            var promptPanel = CreatePanel(
                "Interaction Prompt Surface",
                canvasObject.transform,
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(-160f, -145f),
                new Vector2(160f, -98f),
                LabTheme.UiCard);
            Hairline(promptPanel.transform, LabTheme.UiAccent);
            promptPanel.GetComponent<Image>().raycastTarget = false;

            promptText = CreateText(
                "Interaction Prompt",
                promptPanel.transform,
                string.Empty,
                displayFont,
                19,
                FontStyle.Bold,
                LabTheme.UiText,
                TextAnchor.MiddleCenter,
                Vector2.zero,
                Vector2.one,
                new Vector2(12f, 0f),
                new Vector2(-12f, 0f));
            promptText.resizeTextMinSize = 12;
            promptPanel.SetActive(false);

            var transientPanel = CreatePanel(
                "Transient Surface",
                canvasObject.transform,
                Vector2.zero,
                Vector2.zero,
                Vector2.zero,
                new Vector2(20f, 80f),
                new Vector2(820f, 154f),
                LabTheme.WithAlpha(LabTheme.UiCard, .86f));

            transientText = CreateText(
                "Transient",
                transientPanel.transform,
                string.Empty,
                bodyFont,
                16,
                FontStyle.Bold,
                LabTheme.UiText,
                TextAnchor.MiddleLeft,
                Vector2.zero,
                Vector2.one,
                new Vector2(16f, 6f),
                new Vector2(-14f, -6f));
            transientText.resizeTextForBestFit = true;
            transientText.resizeTextMinSize = 12;
            transientText.resizeTextMaxSize = 16;
            transientPanel.SetActive(false);

            CreateDebugPanel(canvasObject.transform);
            firstPersonControls = new GameObject("First person controls", typeof(RectTransform));
            var controls = (RectTransform)firstPersonControls.transform;
            controls.SetParent(canvasObject.transform, false);
            controls.anchorMin = Vector2.zero;
            controls.anchorMax = Vector2.one;
            controls.offsetMin = controls.offsetMax = Vector2.zero;
            CreateCrosshair(controls);
            CreateFooter(controls);
            CreateTouchControls(canvasObject.transform);
            CreateInspector(canvasObject.transform);
            CreateReactionPresentation(canvasObject.transform);
            CreateMainMenuOverlay(safeRoot.transform);
            CreatePauseOverlay(safeRoot.transform);
            CreateSettingsOverlay(safeRoot.transform);
            onboarding = new LabOnboardingOverlay(safeRoot.transform, bodyFont, displayFont, monoFont,
                game.ToggleOnboarding, game.OpenHelpFromUiPause);
        }

        private void CreateReactionPresentation(Transform parent)
        {
            reactionOverlay = new GameObject("Reaction Presentation", typeof(RectTransform));
            var rect = (RectTransform)reactionOverlay.transform;
            rect.SetParent(parent, false);
            rect.anchorMin = new Vector2(.08f, .72f);
            rect.anchorMax = new Vector2(.92f, .935f);
            rect.offsetMin = rect.offsetMax = Vector2.zero;
            // The skip control stays visible and usable while the board fades in.
            reactionBoard = new LabEquationBoard(rect, "Reaction board", bodyFont, monoFont, 57, closeUp: true);
            reactionBoard.Root.anchorMin = Vector2.zero;
            reactionBoard.Root.anchorMax = Vector2.one;
            reactionBoard.Root.offsetMin = reactionBoard.Root.offsetMax = Vector2.zero;
            boardVisibility = reactionBoard.Root.gameObject.AddComponent<CanvasGroup>();
            var skipButton = CreateButton("Reaction Skip Button", reactionOverlay.transform,
                "", Vector2.zero, Vector2.zero,
                () => { if (game != null) game.SkipReactionCamera(); });
            var skipRect = skipButton.GetComponent<RectTransform>();
            skipRect.anchorMin = new Vector2(.825f, .055f);
            skipRect.anchorMax = new Vector2(.98f, .285f);
            skipRect.offsetMin = skipRect.offsetMax = Vector2.zero;
            reactionSkipText = skipButton.GetComponentInChildren<Text>();
            reactionOverlay.SetActive(false);
        }

        private void CreateFooter(Transform parent)
        {
            var center = new Vector2(.5f, 0f);
            var footer = CreatePanel("Context Controls", parent, center, center, center,
                new Vector2(-372f, 18f), new Vector2(372f, 62f), LabTheme.WithAlpha(LabTheme.UiCard, .86f));
            var controls = new[] { "WASD", "1–9", "Tab", "O", "Esc" };
            var widths = new[] { 58f, 42f, 40f, 28f, 40f };
            var labels = new[] { "Di chuyển", "Chọn mẫu", "Nhiệm vụ", "Lab tự do", "Tạm dừng" };
            for (var i = 0; i < controls.Length; i++)
            {
                var anchor = new Vector2(i / (float)controls.Length, 0f);
                var key = CreateKeycap(footer.transform, controls[i], anchor, 10f, widths[i], 9f);
                CreateText(controls[i] + " Shortcut Label", footer.transform, labels[i], bodyFont, 15,
                    FontStyle.Normal, LabTheme.UiText, TextAnchor.MiddleLeft, anchor,
                    new Vector2((i + 1f) / controls.Length, 1f),
                    new Vector2(key.offsetMax.x + 7f, 0f), new Vector2(-4f, 0f));
            }
            footer.GetComponent<Image>().raycastTarget = false;

            var bottomRight = new Vector2(1f, 0f);
            var selected = CreatePanel("Held Sample HUD", parent, bottomRight, bottomRight, bottomRight,
                new Vector2(-282f, 18f), new Vector2(-18f, 62f), LabTheme.WithAlpha(LabTheme.UiCard, .86f));
            quickSelectionText = CreateText("Quick Selection", selected.transform, "", bodyFont, 17, FontStyle.Bold,
                LabTheme.UiEquation, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                new Vector2(10f, 0f), new Vector2(-10f, 0f));
            selected.GetComponent<Image>().raycastTarget = false;
            selected.SetActive(false);
        }

        private RectTransform CreateKeycap(Transform parent, string key, Vector2 anchor, float left, float width, float bottom)
        {
            var cap = CreatePanel(key + " Keycap", parent, anchor, anchor, Vector2.zero,
                new Vector2(left, bottom), new Vector2(left + width, bottom + 26f), Color.clear);
            cap.GetComponent<Image>().raycastTarget = false;
            CreateText(key + " Key", cap.transform, key, bodyFont, 15, FontStyle.Bold,
                LabTheme.UiEquation, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one, Vector2.zero, Vector2.zero);
            return (RectTransform)cap.transform;
        }

        private static void Hairline(Transform parent, Color ink)
        {
            CreatePanel("Rule", parent, Vector2.zero, Vector2.right, Vector2.zero, Vector2.zero, Vector2.up, ink);
        }

        private void CreateMissionBoard(Transform parent)
        {
            operations = new LabOperationsConsole(parent.parent, game, bodyFont);

            var vignetteObj = CreatePanel("Hazard Edge Vignette", parent, Vector2.zero, Vector2.one,
                new Vector2(0.5f, 0.5f), Vector2.zero, Vector2.zero, new Color(0.85f, 0.14f, 0.16f, 0f));
            hazardVignette = vignetteObj.GetComponent<Image>();
            hazardVignette.sprite = GetEdgeVignetteSprite();
            hazardVignette.type = Image.Type.Simple;
            hazardVignette.raycastTarget = false;

            stationWarningGroup = CreatePanel("Station warning group", parent, Vector2.up, Vector2.one,
                new Vector2(0.5f, 1f), new Vector2(448f, -64f), new Vector2(-610f, -8f),
                LabTheme.WithAlpha(LabTheme.UiBackground, 0.90f));
            Hairline(stationWarningGroup.transform, LabTheme.UiHazard);
            stationWarningText = CreateText("Station instability warning", stationWarningGroup.transform, "", bodyFont, 17, FontStyle.Bold,
                LabTheme.UiHazard, TextAnchor.MiddleCenter, new Vector2(0f, 0.5f), Vector2.one,
                new Vector2(10f, 2f), new Vector2(-10f, -4f));
            stationWarningText.resizeTextMinSize = 11;

            var track = CreatePanel("Warning countdown track", stationWarningGroup.transform,
                new Vector2(0f, 0.5f), new Vector2(1f, 0.5f), new Vector2(0.5f, 0.5f),
                new Vector2(14f, -3f), new Vector2(-14f, 2f), LabTheme.WithAlpha(Color.white, 0.15f));
            var fill = CreatePanel("Warning countdown fill", track.transform, Vector2.zero, Vector2.one,
                Vector2.zero, Vector2.zero, Vector2.zero, LabTheme.UiWarningAmber);
            stationWarningFill = (RectTransform)fill.transform;
            stationWarningFillImage = fill.GetComponent<Image>();

            stationWarningHintText = CreateText("Station warning hint", stationWarningGroup.transform, "", bodyFont, 13, FontStyle.Normal,
                LabTheme.UiText, TextAnchor.MiddleCenter, Vector2.zero, new Vector2(1f, 0.5f),
                new Vector2(10f, 4f), new Vector2(-10f, -4f));
            stationWarningHintText.resizeTextMinSize = 10;
            stationWarningGroup.SetActive(false);
        }

        private void CreateDebugPanel(Transform parent)
        {
            debugPanel = CreatePanel(
                "Runtime Debug Panel",
                parent,
                new Vector2(0f, 1f),
                new Vector2(0f, 1f),
                new Vector2(0f, 1f),
                new Vector2(20f, -780f),
                new Vector2(420f, -404f),
                LabTheme.WithAlpha(LabTheme.UiCard, 0.94f));
            AddOutline(debugPanel, LabTheme.WithAlpha(Color.white, 0.08f), new Vector2(1f, -1f));

            CreateText(
                "Debug Title",
                debugPanel.transform,
                "RUNTIME DIAGNOSTICS · F3",
                bodyFont,
                13,
                FontStyle.Bold,
                LabTheme.UiAccent,
                TextAnchor.UpperLeft,
                new Vector2(0f, 1f),
                Vector2.one,
                new Vector2(18f, -38f),
                new Vector2(-14f, -10f));

            debugText = CreateText(
                "Debug Values",
                debugPanel.transform,
                "Đang đọc trạng thái runtime…",
                monoFont,
                13,
                FontStyle.Normal,
                LabTheme.UiText,
                TextAnchor.UpperLeft,
                Vector2.zero,
                Vector2.one,
                new Vector2(18f, 12f),
                new Vector2(-14f, -48f));
        }

        private void CreateSafetyPanel(Transform parent)
        {
            var topLeft = new Vector2(0f, 1f);
            var panel = CreatePanel("Safety Consequence Panel", parent, topLeft, topLeft, topLeft,
                new Vector2(16f, -261f), new Vector2(438f, -189f), Color.clear);
            guideSafetyPanel = (RectTransform)panel.transform;

            playerSafetyText = CreateText("Safety State", panel.transform, "", bodyFont, 17, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleLeft, Vector2.zero, Vector2.one,
                new Vector2(15f, 44f), new Vector2(-174f, -2f));
            creditsText = CreateText("Credit Balance", panel.transform, "", bodyFont, 17, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleRight, Vector2.zero, Vector2.one,
                new Vector2(195f, 44f), new Vector2(-15f, -2f));

            var track = CreatePanel("Health Track", panel.transform, Vector2.zero, new Vector2(1f, 0f), Vector2.zero,
                new Vector2(15f, 41f), new Vector2(-15f, 44f), LabTheme.UiButtonHover);
            var fill = CreatePanel("Health Fill", track.transform, Vector2.zero, Vector2.one, Vector2.zero,
                Vector2.zero, Vector2.zero, LabTheme.UiSuccess);
            healthFill = (RectTransform)fill.transform;
            healthFillImage = fill.GetComponent<Image>();
            track.GetComponent<Image>().raycastTarget = healthFillImage.raycastTarget = false;

            respiratorButtonText = CreateSafetyAction(panel.transform, "Respirator Button", "F6", 15f,
                () => { if (game.Player != null) game.Player.DispatchRespirator(); });
            gasTrapButtonText = CreateSafetyAction(panel.transform, "Gas Trap Button", "F7", 214f,
                () => { if (game.Player != null) game.Player.DispatchGasTrap(); });
        }

        private Text CreateSafetyAction(Transform parent, string name, string key, float left,
            UnityEngine.Events.UnityAction onClick)
        {
            var button = CreateButton(name, parent, "", new Vector2(left, 5f), new Vector2(left + 192f, 35f), onClick);
            var label = button.GetComponentInChildren<Text>();
            label.resizeTextForBestFit = true;
            label.resizeTextMaxSize = 14;
            label.resizeTextMinSize = 10;
            label.rectTransform.offsetMin = new Vector2(38f, 0f);
            label.rectTransform.offsetMax = new Vector2(-5f, 0f);
            label.alignment = TextAnchor.MiddleLeft;
            CreateKeycap(button.transform, key, Vector2.zero, 5f, 31f, 2f);
            return label;
        }

        private void CreateTouchControls(Transform parent)
        {
            var touchCanvasObject = new GameObject("Touch Canvas", typeof(Canvas), typeof(CanvasScaler), typeof(GraphicRaycaster));
            touchCanvasObject.transform.SetParent(transform, false);
            var touchCanvas = touchCanvasObject.GetComponent<Canvas>();
            touchCanvas.renderMode = RenderMode.ScreenSpaceOverlay;
            touchCanvas.sortingOrder = 99; // Inspectors and modal menus retain pointer ownership.
            var touchScaler = touchCanvasObject.GetComponent<CanvasScaler>();
            touchScaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
            touchScaler.referenceResolution = new Vector2(1280f, 720f);
            touchScaler.matchWidthOrHeight = 1f;
            touchControlsRoot = CreatePanel(
                "Touch Controls",
                touchCanvasObject.transform,
                Vector2.zero,
                Vector2.one,
                new Vector2(0.5f, 0.5f),
                Vector2.zero,
                Vector2.zero,
                Color.clear);
            touchControlsRoot.AddComponent<LabSafeAreaHandler>();


            // Left Movement Pad
            var movePadArea = CreatePanel(
                "Touch Move Area",
                touchControlsRoot.transform,
                new Vector2(0f, 0f),
                new Vector2(0.35f, 0.42f),
                new Vector2(0.5f, 0.5f),
                Vector2.zero,
                Vector2.zero,
                Color.clear);
            var movePadImg = movePadArea.GetComponent<Image>();
            if (movePadImg != null)
            {
                movePadImg.color = new Color(0f, 0f, 0f, 0.001f);
                movePadImg.raycastTarget = true;
            }

            var moveBasePlate = CreatePanel(
                "Move Base Plate",
                movePadArea.transform,
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(-75f, -75f),
                new Vector2(75f, 75f),
                LabTheme.WithAlpha(LabTheme.Graphite, 0.42f));
            var moveBasePlateImg = moveBasePlate.GetComponent<Image>();
            if (moveBasePlateImg != null)
            {
                moveBasePlateImg.raycastTarget = false;
            }

            var moveKnob = CreatePanel(
                "Move Knob",
                moveBasePlate.transform,
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(-28f, -28f),
                new Vector2(28f, 28f),
                LabTheme.WithAlpha(LabTheme.PaperRaised, 0.75f));
            var moveKnobImg = moveKnob.GetComponent<Image>();
            if (moveKnobImg != null)
            {
                moveKnobImg.raycastTarget = false;
            }

            moveTouchZone = movePadArea.AddComponent<LabTouchZone>();
            moveTouchZone.Initialise(TouchZoneMode.Movement, moveKnob.GetComponent<RectTransform>());

            // Right Look Pad (swiping outside buttons rotates camera)
            var lookPadArea = CreatePanel(
                "Touch Look Area",
                touchControlsRoot.transform,
                new Vector2(0.40f, 0.12f),
                new Vector2(0.82f, 0.85f),
                new Vector2(0.5f, 0.5f),
                Vector2.zero,
                Vector2.zero,
                Color.clear);
            var lookPadImg = lookPadArea.GetComponent<Image>();
            if (lookPadImg != null)
            {
                lookPadImg.color = new Color(0f, 0f, 0f, 0.001f);
                lookPadImg.raycastTarget = true;
            }

            lookTouchZone = lookPadArea.AddComponent<LabTouchZone>();
            lookTouchZone.Initialise(TouchZoneMode.Look, null);

            // Right Touch Action Column (stacked vertically above bottom bar)
            var rightActions = CreatePanel(
                "Touch Primary Actions",
                touchControlsRoot.transform,
                new Vector2(1f, 0f),
                new Vector2(1f, 0f),
                new Vector2(1f, 0f),
                new Vector2(-190f, 65f),
                new Vector2(-10f, 320f),
                Color.clear);
            var rightImg = rightActions.GetComponent<Image>();
            if (rightImg != null)
            {
                rightImg.raycastTarget = false;
            }

            touchInteractButton = CreateButton(
                "Touch Interact Button",
                rightActions.transform,
                "E · TƯƠNG TÁC",
                new Vector2(0f, 0f),
                new Vector2(180f, 54f),
                () => { if (game != null && game.Player != null) game.Player.DispatchInteract(); });
            var interactImg = touchInteractButton.GetComponent<Image>();
            if (interactImg != null)
            {
                interactImg.color = LabTheme.Focus;
            }

            touchInspectButton = CreateButton(
                "Touch Inspect Button",
                rightActions.transform,
                "V · PHÂN TÍCH",
                new Vector2(0f, 62f),
                new Vector2(180f, 116f),
                () => { if (game != null && game.Player != null) game.Player.DispatchInspect(); });

            touchPutAwayButton = CreateButton(
                "Touch Put Away Button",
                rightActions.transform,
                "BS · CẤT MẪU",
                new Vector2(0f, 124f),
                new Vector2(180f, 178f),
                () => { if (game != null && game.Player != null) game.Player.DispatchPutAway(); });

            touchPauseButton = CreateButton(
                "Touch Pause Button",
                rightActions.transform,
                "ESC · DỪNG",
                new Vector2(0f, 186f),
                new Vector2(180f, 240f),
                () => { if (game != null) game.HandleEscape(); });

            // Bottom Action Bar (Contextual physical controls)
            var bottomActions = CreatePanel(
                "Touch Secondary Actions",
                touchControlsRoot.transform,
                new Vector2(0.5f, 0f),
                new Vector2(0.5f, 0f),
                new Vector2(0.5f, 0f),
                new Vector2(-280f, 6f),
                new Vector2(280f, 58f),
                Color.clear);
            var bottomImg = bottomActions.GetComponent<Image>();
            if (bottomImg != null)
            {
                bottomImg.raycastTarget = false;
            }

            touchAmountMinusButton = CreateButton(
                "Touch Amount Minus Button",
                bottomActions.transform,
                "[ -1g",
                new Vector2(0f, 2f),
                new Vector2(68f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchAmount(-1f); });

            touchAmountPlusButton = CreateButton(
                "Touch Amount Plus Button",
                bottomActions.transform,
                "] +1g",
                new Vector2(72f, 2f),
                new Vector2(140f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchAmount(1f); });

            touchHeatButton = CreateButton(
                "Touch Heat Button",
                bottomActions.transform,
                "NHIỆT +",
                new Vector2(144f, 2f),
                new Vector2(218f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchTemperature(25f); });

            touchCoolButton = CreateButton(
                "Touch Cool Button",
                bottomActions.transform,
                "NHIỆT -",
                new Vector2(222f, 2f),
                new Vector2(296f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchTemperature(-25f); });

            touchDiluteButton = CreateButton(
                "Touch Dilute Button",
                bottomActions.transform,
                "F8 · LOÃNG",
                new Vector2(300f, 2f),
                new Vector2(382f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchDilute(); });

            touchCollectButton = CreateButton(
                "Touch Collect Button",
                bottomActions.transform,
                "C · THU HỒI",
                new Vector2(386f, 2f),
                new Vector2(468f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchCollect(); });

            touchInventoryButton = CreateButton(
                "Touch Inventory Button",
                bottomActions.transform,
                "I · KHO",
                new Vector2(472f, 2f),
                new Vector2(554f, 50f),
                () => { if (game != null && game.Player != null) game.Player.DispatchInventory(); });

            var primaryRect = rightActions.GetComponent<RectTransform>();
            primaryRect.offsetMin = new Vector2(-204f, 120f);
            primaryRect.offsetMax = new Vector2(-12f, 536f);
            var primary = new[] { touchInteractButton, touchInspectButton, touchPutAwayButton, touchPauseButton };
            for (var i = 0; i < primary.Length; i++)
                SetTouchTarget(primary[i], new Vector2(0f, i * 104f), new Vector2(192f, i * 104f + 96f));
            var secondaryRect = bottomActions.GetComponent<RectTransform>();
            secondaryRect.offsetMin = new Vector2(-416f, 12f);
            secondaryRect.offsetMax = new Vector2(416f, 108f);
            var secondary = new[] { touchAmountMinusButton, touchAmountPlusButton, touchHeatButton,
                touchCoolButton, touchDiluteButton, touchCollectButton, touchInventoryButton };
            for (var i = 0; i < secondary.Length; i++)
                SetTouchTarget(secondary[i], new Vector2(i * 120f, 0f), new Vector2(i * 120f + 112f, 96f));
            touchControlsRoot.SetActive(touchControlsEnabled);
        }

        private static void SetTouchTarget(Button button, Vector2 min, Vector2 max)
        {
            var rect = button.GetComponent<RectTransform>();
            rect.offsetMin = min; rect.offsetMax = max;
            var label = button.GetComponentInChildren<Text>();
            label.fontSize = 24;
            label.resizeTextForBestFit = true;
            label.resizeTextMinSize = 20;
            label.resizeTextMaxSize = 24;
            label.rectTransform.offsetMin = new Vector2(4f, 0f);
            label.rectTransform.offsetMax = new Vector2(-4f, 0f);
        }

        private static Vector2 InspectorPosition(bool visible) => new Vector2(visible ? -16f : 20f, 0f);

        private void CreateInspector(Transform parent)
        {
            inspectorPanel = CreatePanel(
                "Inspector",
                parent,
                new Vector2(1f, 0f),
                Vector2.one,
                new Vector2(1f, 0.5f),
                new Vector2(-430f, 82f),
                new Vector2(-16f, -82f),
                LabTheme.WithAlpha(LabTheme.UiCard, 0.96f));
            inspectorRect = inspectorPanel.GetComponent<RectTransform>();
            inspectorGroup = inspectorPanel.AddComponent<CanvasGroup>();


            var rule = CreatePanel(
                "Inspector Header",
                inspectorPanel.transform,
                new Vector2(0f, 1f),
                Vector2.one,
                new Vector2(0f, 1f),
                new Vector2(0f, -72f),
                Vector2.zero,
                LabTheme.UiCardHeader);
            CreatePanel(
                "Inspector Header Rule",
                rule.transform,
                Vector2.zero,
                new Vector2(1f, 0f),
                Vector2.zero,
                Vector2.zero,
                new Vector2(0f, 1f),
                LabTheme.WithAlpha(Color.white, 0.08f));

            CreateText(
                "Inspector Title",
                rule.transform,
                "BẢNG PHÂN TÍCH",
                bodyFont,
                17,
                FontStyle.Bold,
                LabTheme.UiText,
                TextAnchor.MiddleLeft,
                Vector2.zero,
                Vector2.one,
                new Vector2(18f, 0f),
                new Vector2(-120f, 0f));

            inspectorCloseButton = CreateButton(
                "Inspector Close Button",
                rule.transform,
                "ĐÓNG · V",
                new Vector2(296f, 14f),
                new Vector2(398f, 58f),
                () => { if (game != null && game.Player != null) game.Player.DispatchInspect(); });

            var top = Vector2.up;
            Text Heading(string name, int size, int y, int height, Color ink, Font font) =>
                CreateText(name, inspectorRect, "", font, size, FontStyle.Bold, ink, TextAnchor.MiddleLeft,
                    top, Vector2.one, new Vector2(18, -y - height), new Vector2(-18, -y));
            identity = Heading("Chemical Formula", 34, 74, 49, LabTheme.UiText, monoFont);
            identity.resizeTextMinSize = 12;
            identityStructure = Heading("Structure", 16, 123, 23, LabTheme.UiTextDim, monoFont);
            identityName = Heading("Chemical Name", 19, 146, 31, LabTheme.UiText, displayFont);
            identityTags = Heading("Classification", 15, 177, 26, LabTheme.UiCyan, bodyFont);
            for (var i = 0; i < 3; i++)
            {
                var x = 18 + i * 127;
                var cell = CreatePanel("Metric", inspectorRect, top, top, top,
                    new Vector2(x, -274), new Vector2(x + 121, -212), Color.clear);
                Hairline(cell.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, .45f));
                metricNames[i] = CreateText("Measure", cell.transform, "", bodyFont, 14, FontStyle.Normal,
                    LabTheme.UiTextDim, TextAnchor.MiddleLeft, Vector2.zero, Vector2.one,
                    new Vector2(0, 35), Vector2.zero);
                metricValues[i] = CreateText("Value", cell.transform, "", monoFont, 17, FontStyle.Bold,
                    LabTheme.UiText, TextAnchor.MiddleLeft, Vector2.zero, Vector2.one,
                    new Vector2(0, 3), new Vector2(0, -26));
                metricValues[i].resizeTextMinSize = 11;
            }

            Button Tab(string name, int x, int width, bool specs)
            {
                var button = CreateButton(name, inspectorRect, "", Vector2.zero, Vector2.zero, () =>
                {
                    showSpecs = specs;
                    RefreshSheet(activeSheet);
                });
                Stretch((RectTransform)button.transform, top, top, new Vector2(x, -325), new Vector2(x + width, -286));
                return button;
            }
            overviewTab = Tab("Sheet Overview", 18, 152, false);
            specsTab = Tab("Sheet Specs", 174, 222, true);

            var viewport = CreatePanel("Reference facts", inspectorRect, Vector2.zero, Vector2.one,
                top, new Vector2(18, 71), new Vector2(-18, -337), Color.clear);
            viewport.GetComponent<Image>().raycastTarget = true;
            viewport.AddComponent<RectMask2D>();
            factScroll = viewport.AddComponent<ScrollRect>();
            factScroll.viewport = (RectTransform)viewport.transform;
            factScroll.horizontal = false;
            factScroll.movementType = ScrollRect.MovementType.Clamped;
            factScroll.scrollSensitivity = 36;
            var rows = CreatePanel("Facts", viewport.transform, top, Vector2.one, top, Vector2.zero, Vector2.zero, Color.clear);
            factScroll.content = (RectTransform)rows.transform;
            var layout = rows.AddComponent<VerticalLayoutGroup>();
            layout.childControlWidth = layout.childControlHeight = true;
            layout.childForceExpandHeight = false;
            layout.spacing = 7;
            rows.AddComponent<ContentSizeFitter>().verticalFit = ContentSizeFitter.FitMode.PreferredSize;

            var inspectorActions = CreatePanel(
                "Inspector Actions Bar",
                inspectorPanel.transform,
                new Vector2(0f, 0f),
                new Vector2(1f, 0f),
                new Vector2(0f, 0f),
                new Vector2(0f, 0f),
                new Vector2(0f, 62f),
                LabTheme.UiCardHeader);
            CreatePanel(
                "Inspector Actions Rule",
                inspectorActions.transform,
                new Vector2(0f, 1f),
                Vector2.one,
                new Vector2(0f, 1f),
                Vector2.zero,
                new Vector2(0f, 1f),
                LabTheme.WithAlpha(Color.white, 0.08f));

            inspectorHeatButton = CreateButton(
                "Inspector Heat Button",
                inspectorActions.transform,
                "+25°C",
                new Vector2(8f, 7f),
                new Vector2(68f, 53f),
                () => { if (game != null && game.Player != null) game.Player.DispatchTemperature(25f); });

            inspectorCoolButton = CreateButton(
                "Inspector Cool Button",
                inspectorActions.transform,
                "-25°C",
                new Vector2(72f, 7f),
                new Vector2(132f, 53f),
                () => { if (game != null && game.Player != null) game.Player.DispatchTemperature(-25f); });

            inspectorDiluteButton = CreateButton(
                "Inspector Dilute Button",
                inspectorActions.transform,
                "LOÃNG",
                new Vector2(136f, 7f),
                new Vector2(202f, 53f),
                () => { if (game != null && game.Player != null) game.Player.DispatchDilute(); });

            inspectorCollectButton = CreateButton(
                "Inspector Collect Button",
                inspectorActions.transform,
                "THU HỒI",
                new Vector2(206f, 7f),
                new Vector2(276f, 53f),
                () => { if (game != null && game.Player != null) game.Player.DispatchCollect(); });

            inspectorPutAwayButton = CreateButton(
                "Inspector Put Away Button",
                inspectorActions.transform,
                "CẤT MẪU",
                new Vector2(280f, 7f),
                new Vector2(344f, 53f),
                () => { if (game != null && game.Player != null) game.Player.DispatchPutAway(); });

            inspectorInventoryButton = CreateButton(
                "Inspector Inventory Button",
                inspectorActions.transform,
                "KHO",
                new Vector2(348f, 7f),
                new Vector2(406f, 53f),
                () => { if (game != null && game.Player != null) game.Player.DispatchInventory(); });

            foreach (var label in inspectorActions.GetComponentsInChildren<Text>(true))
            {
                label.rectTransform.offsetMin = Vector2.right * 3f;
                label.rectTransform.offsetMax = Vector2.left * 3f;
                label.resizeTextMaxSize = 14;
                label.resizeTextMinSize = 11;
            }
            ShowChemicalSection();
        }

        private void CreatePauseOverlay(Transform parent)
        {
            pauseOverlay = CreatePanel(
                "Pause Overlay",
                parent,
                Vector2.zero,
                Vector2.one,
                new Vector2(0.5f, 0.5f),
                Vector2.zero,
                Vector2.zero,
                LabTheme.WithAlpha(LabTheme.UiBackground, .62f));
            pauseOverlay.GetComponent<Image>().raycastTarget = true;

            var card = CreatePanel(
                "Pause Card",
                pauseOverlay.transform,
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(-330f, -250f),
                new Vector2(330f, 250f),
                LabTheme.WithAlpha(LabTheme.UiCard, 0.96f));
            AddOutline(card, LabTheme.WithAlpha(Color.white, 0.12f), new Vector2(1f, -1f));

            CreateText(
                "Pause Title",
                card.transform,
                "TẠM DỪNG THỰC HÀNH",
                displayFont,
                27,
                FontStyle.Bold,
                LabTheme.UiText,
                TextAnchor.UpperLeft,
                Vector2.zero,
                Vector2.one,
                new Vector2(36f, 368f),
                new Vector2(-36f, -30f));

            CreateText(
                "Pause Copy",
                card.transform,
                "MỤC TIÊU HIỆN TẠI\n"
                + "Tạo kết tủa xanh Cu(OH)₂ từ CuSO₄·5H₂O và NaOH trên bàn giữa.\n\n"
                + "QUY TRÌNH VẬT LÝ\n"
                + "Lấy chai → đặt xuống khay cạnh bình → nhấn E tại bình để nạp.\n"
                + "Phản ứng không xảy ra khi hóa chất còn trên tay.\n\n"
                + "ĐIỀU KHIỂN\n"
                + "WASD — đi    Shift — chạy    Ctrl — đi chậm    E — tương tác\n"
                + "1–9 — chọn mẫu    V — dữ liệu    F — nạp / quạt    R — gia nhiệt\n"
                + "Page Up / Down — nhiệt độ    F8 — pha loãng    SPACE — bỏ qua góc cận",
                bodyFont,
                16,
                FontStyle.Normal,
                LabTheme.UiTextDim,
                TextAnchor.UpperLeft,
                Vector2.zero,
                Vector2.one,
                new Vector2(36f, 190f),
                new Vector2(-36f, -98f));

            resumeButton = CreateButton(
                "Resume Button",
                card.transform,
                "BẮT ĐẦU / TIẾP TỤC THỰC HÀNH",
                new Vector2(36f, 120f),
                new Vector2(624f, 174f),
                game.ResumeFromUi,
                true);

            CreateButton(
                "Settings Button",
                card.transform,
                "CÀI ĐẶT",
                new Vector2(36f, 50f),
                new Vector2(314f, 104f),
                ShowSettingsFromPauseMenu);

            CreateButton(
                "Back To Main Menu Button",
                card.transform,
                "VỀ MÀN HÌNH CHÍNH",
                new Vector2(336f, 50f),
                new Vector2(624f, 104f),
                game.ReturnToMainMenuFromUi);
        }

        private void CreateMainMenuOverlay(Transform parent)
        {
            mainMenuOverlay = CreatePanel("Main Menu Overlay", parent, Vector2.zero, Vector2.one,
                Vector2.zero, Vector2.zero, Vector2.zero, LabTheme.UiBackground);
            var shade = mainMenuOverlay.GetComponent<Image>();
            shade.raycastTarget = true;
            shade.type = Image.Type.Simple;
            shade.sprite = GetTitleGradient();

            var anchor = new Vector2(.06f, .5f);
            var card = CreatePanel("Main Menu Card", mainMenuOverlay.transform, anchor, anchor,
                new Vector2(0f, .5f), new Vector2(0f, -330f), new Vector2(540f, 330f), Color.clear).transform;
            CreatePanel("Title Rule", card, Vector2.zero, Vector2.zero, Vector2.zero,
                new Vector2(0f, 622f), new Vector2(46f, 626f), LabTheme.UiCyan);
            CreateText("Main Menu Eyebrow", card, "", bodyFont, 17, FontStyle.Bold, LabTheme.UiCyan,
                TextAnchor.MiddleLeft, Vector2.zero, Vector2.one, new Vector2(60f, 606f), Vector2.zero);
            CreateText("Main Menu Title", card, "CHEMISTRY", displayFont, 82, FontStyle.Bold, LabTheme.UiText,
                TextAnchor.MiddleLeft, Vector2.zero, Vector2.one, new Vector2(-4f, 496f), new Vector2(0f, -40f));
            CreateText("Main Menu Lab", card, "LAB", displayFont, 82, FontStyle.Bold, LabTheme.UiCyan,
                TextAnchor.MiddleLeft, Vector2.zero, Vector2.one, new Vector2(-4f, 414f), new Vector2(0f, -122f));

            lobbySummaryText = CreateText("Lobby Summary", card, "", monoFont, 14, FontStyle.Bold, LabTheme.UiEquation,
                TextAnchor.MiddleLeft, Vector2.zero, Vector2.one, new Vector2(0f, 366f), new Vector2(0f, -252f));
            lobbySummaryText.resizeTextMinSize = 11;
            CreateText("Main Menu Copy", card, "", bodyFont, 17, FontStyle.Normal, LabTheme.UiTextDim,
                TextAnchor.UpperLeft, Vector2.zero, Vector2.one, new Vector2(0f, 294f), new Vector2(0f, -296f));

            mainMenuStartButton = CreateButton("Start Game Button", card, "",
                new Vector2(0f, 224f), new Vector2(512f, 286f), game.ResumeFromUi, true);
            CreateButton("Lobby Shop Button", card, "",
                new Vector2(0f, 152f), new Vector2(512f, 208f), () => game.OpenOperationsFromLobby(LabOperationsPage.Store));
            CreateButton("Lobby Organic Button", card, "",
                new Vector2(0f, 88f), new Vector2(248f, 138f), () => game.OpenOperationsFromLobby(LabOperationsPage.OrganicLab));
            CreateButton("Lobby Guide Button", card, "",
                new Vector2(264f, 88f), new Vector2(512f, 138f), () => game.OpenOnboarding(0));
            CreateButton("Main Menu Settings Button", card, "",
                new Vector2(0f, 24f), new Vector2(248f, 74f), ShowSettingsFromMainMenu);
            CreateButton("Main Menu Quit Button", card, "",
                new Vector2(264f, 24f), new Vector2(512f, 74f), game.QuitToDesktop);

            var camAnchor = new Vector2(1f, 0f);
            var camStrip = CreatePanel("Lobby Camera Selector", mainMenuOverlay.transform, camAnchor, camAnchor, camAnchor,
                new Vector2(-394f, 28f), new Vector2(-28f, 72f), LabTheme.WithAlpha(LabTheme.UiBackground, 0.72f));
            for (var i = 0; i < 3; i++)
            {
                var preset = i;
                var x = 8f + i * 118f;
                lobbyCameraButtons[i] = CreateButton("Lobby Cam " + i, camStrip.transform, "",
                    new Vector2(x, 6f), new Vector2(x + 110f, 38f), () =>
                    {
                        game.SetLobbyCameraPreset(preset);
                        HighlightLobbyCam(preset);
                    });
                var label = lobbyCameraButtons[i].GetComponentInChildren<Text>();
                label.fontSize = 14;
                label.resizeTextMaxSize = 14;
            }
            HighlightLobbyCam(0);
        }

        private void HighlightLobbyCam(int active)
        {
            for (var i = 0; i < lobbyCameraButtons.Length; i++)
            {
                if (lobbyCameraButtons[i] == null) continue;
                var colors = lobbyCameraButtons[i].colors;
                colors.normalColor = i == active ? LabTheme.UiCyanDim : LabTheme.UiButton;
                lobbyCameraButtons[i].colors = colors;
            }
        }

        private static Sprite titleGradient;
        private static Sprite GetTitleGradient()
        {
            if (titleGradient != null) return titleGradient;
            const int width = 256;
            var texture = new Texture2D(width, 1, TextureFormat.RGBA32, false)
                { name = "Title shading", wrapMode = TextureWrapMode.Clamp };
            for (var x = 0; x < width; x++)
            {
                float t = Mathf.InverseLerp(.25f, .68f, x / (width - 1f));
                texture.SetPixel(x, 0, LabTheme.WithAlpha(Color.white, Mathf.SmoothStep(.97f, 0f, t)));
            }
            texture.Apply(false, true);
            titleGradient = Sprite.Create(texture, new Rect(0, 0, width, 1), Vector2.zero,
                100f, 0u, SpriteMeshType.FullRect);
            return titleGradient;
        }

        private void CreateSettingsOverlay(Transform parent)
        {
            settingsOverlay = CreatePanel(
                "Settings Overlay",
                parent,
                Vector2.zero,
                Vector2.one,
                new Vector2(0.5f, 0.5f),
                Vector2.zero,
                Vector2.zero,
                LabTheme.WithAlpha(LabTheme.UiBackground, .70f));
            settingsOverlay.GetComponent<Image>().raycastTarget = true;

            var card = CreatePanel(
                "Settings Card",
                settingsOverlay.transform,
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f),
                new Vector2(-460f, -320f),
                new Vector2(460f, 320f),
                LabTheme.WithAlpha(LabTheme.UiCard, 0.97f));
            AddOutline(card, LabTheme.WithAlpha(Color.white, 0.12f), new Vector2(1f, -1f));

            CreateText("Settings Title", card.transform, "CÀI ĐẶT", displayFont, 30, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.UpperLeft, Vector2.zero, Vector2.one,
                new Vector2(36f, 562f), new Vector2(-36f, -26f));
            CreateText("Settings Copy", card.transform,
                "Các thay đổi được lưu tự động cho lần chạy tiếp theo.", bodyFont, 15, FontStyle.Normal,
                LabTheme.UiTextDim, TextAnchor.UpperLeft, Vector2.zero, Vector2.one,
                new Vector2(36f, 526f), new Vector2(-36f, -72f));

            CreateText("Settings Col Display", card.transform, "HIỂN THỊ & ĐỒ HỌA", bodyFont, 13, FontStyle.Bold,
                LabTheme.UiCyan, TextAnchor.MiddleLeft, Vector2.zero, Vector2.zero,
                new Vector2(36f, 492f), new Vector2(440f, 520f));
            CreateText("Settings Col Audio", card.transform, "ÂM THANH & CHUỘT", bodyFont, 13, FontStyle.Bold,
                LabTheme.UiCyan, TextAnchor.MiddleLeft, Vector2.zero, Vector2.zero,
                new Vector2(480f, 492f), new Vector2(884f, 520f));

            // Left column: Display & Graphics (7 compact buttons)
            var languageButton = CreateButton("Language Button", card.transform, "NGÔN NGỮ · TIẾNG VIỆT",
                new Vector2(36f, 434f), new Vector2(440f, 482f), game.ToggleLanguage);
            languageButtonText = languageButton.GetComponentInChildren<Text>();

            var graphicsButton = CreateButton("Graphics Preset Button", card.transform, "",
                new Vector2(36f, 378f), new Vector2(440f, 426f), game.CycleGraphicsPreset);
            graphicsPresetButtonText = graphicsButton.GetComponentInChildren<Text>();

            var fpsButton = CreateButton("FPS Target Button", card.transform, "",
                new Vector2(36f, 322f), new Vector2(440f, 370f), game.CycleFrameRateTarget);
            fpsTargetButtonText = fpsButton.GetComponentInChildren<Text>();

            renderScaleButton = CreateButton("Render Scale Button", card.transform, "",
                new Vector2(36f, 266f), new Vector2(440f, 314f), game.CycleRenderScale);
            renderScaleButtonText = renderScaleButton.GetComponentInChildren<Text>();

            var adaptiveButton = CreateButton("Adaptive 60 Button", card.transform, "",
                new Vector2(36f, 210f), new Vector2(440f, 258f), game.ToggleAdaptive60);
            adaptive60ButtonText = adaptiveButton.GetComponentInChildren<Text>();

            var reducedMotionButton = CreateButton("Reduced Motion Button", card.transform, "GIẢM CHUYỂN ĐỘNG · TẮT",
                new Vector2(36f, 154f), new Vector2(440f, 202f), game.ToggleReducedMotion);
            reducedMotionButtonText = reducedMotionButton.GetComponentInChildren<Text>();

            var fullscreenButton = CreateButton("Fullscreen Button", card.transform, "MÀN HÌNH · TOÀN MÀN HÌNH",
                new Vector2(36f, 98f), new Vector2(440f, 146f), game.ToggleFullscreen);
            fullscreenButtonText = fullscreenButton.GetComponentInChildren<Text>();

            // Right column: Audio Toggle + 4 Bus Sliders + Mouse Sensitivity Slider
            var audioButton = CreateButton("Settings Audio Button", card.transform, "ÂM THANH · BẬT",
                new Vector2(480f, 434f), new Vector2(884f, 482f), game.ToggleAudio);
            audioButtonText = audioButton.GetComponentInChildren<Text>();

            var buses = new[] { AudioBus.Master, AudioBus.Music, AudioBus.Sfx, AudioBus.Ambience };
            for (var i = 0; i < buses.Length; i++)
            {
                var bus = buses[i];
                var idx = i;
                var y = 368f - i * 58f;
                audioSliders[i] = CreateLabeledSlider(card.transform, "AudioSlider_" + bus,
                    new Vector2(480f, y), 404f, 0f, 1f, 1f,
                    out audioSliderLabels[i], out audioSliderValues[i],
                    v =>
                    {
                        game.SetAudioBusVolume(bus, v);
                        if (audioSliderValues[idx] != null) audioSliderValues[idx].text = Mathf.RoundToInt(v * 100f) + "%";
                    });
            }

            mouseSensitivitySlider = CreateLabeledSlider(card.transform, "MouseSensitivitySlider",
                new Vector2(480f, 108f), 404f,
                FirstPersonChemistController.MinMouseSensitivity,
                FirstPersonChemistController.MaxMouseSensitivity,
                FirstPersonChemistController.MouseSensitivity,
                out mouseSensitivityLabel, out mouseSensitivityValue,
                v =>
                {
                    game.SetMouseSensitivity(v);
                    if (mouseSensitivityValue != null) mouseSensitivityValue.text = v.ToString("0.0");
                });

            settingsBackButton = CreateButton("Settings Back Button", card.transform, "QUAY LẠI",
                new Vector2(36f, 28f), new Vector2(884f, 80f), ReturnFromSettings, true);
        }

        private Slider CreateLabeledSlider(
            Transform parent, string name, Vector2 origin, float width,
            float minVal, float maxVal, float initial,
            out Text label, out Text readout,
            UnityEngine.Events.UnityAction<float> onChanged)
        {
            var container = CreatePanel(name + "_Row", parent, Vector2.zero, Vector2.zero, Vector2.zero,
                origin, origin + new Vector2(width, 46f), Color.clear);
            label = CreateText(name + "_Label", container.transform, "", bodyFont, 14, FontStyle.Normal,
                LabTheme.UiText, TextAnchor.MiddleLeft, new Vector2(0f, 0.5f), new Vector2(0.75f, 1f),
                Vector2.zero, Vector2.zero);
            readout = CreateText(name + "_Value", container.transform, "", monoFont, 14, FontStyle.Bold,
                LabTheme.UiCyan, TextAnchor.MiddleRight, new Vector2(0.75f, 0.5f), Vector2.one,
                Vector2.zero, Vector2.zero);

            var sliderGo = new GameObject(name, typeof(RectTransform), typeof(Slider));
            sliderGo.layer = parent.gameObject.layer;
            sliderGo.transform.SetParent(container.transform, false);
            var sRect = sliderGo.GetComponent<RectTransform>();
            sRect.anchorMin = Vector2.zero;
            sRect.anchorMax = new Vector2(1f, 0.48f);
            sRect.offsetMin = Vector2.zero;
            sRect.offsetMax = Vector2.zero;

            var bg = CreatePanel("Background", sliderGo.transform, new Vector2(0f, 0.30f), new Vector2(1f, 0.70f),
                new Vector2(0.5f, 0.5f), Vector2.zero, Vector2.zero, LabTheme.UiButton);
            bg.GetComponent<Image>().raycastTarget = true;

            var fillArea = new GameObject("Fill Area", typeof(RectTransform));
            fillArea.layer = parent.gameObject.layer;
            fillArea.transform.SetParent(sliderGo.transform, false);
            Stretch((RectTransform)fillArea.transform, new Vector2(0f, 0.30f), new Vector2(1f, 0.70f), Vector2.zero, Vector2.zero);
            var fill = CreatePanel("Fill", fillArea.transform, Vector2.zero, Vector2.one, new Vector2(0f, 0.5f),
                Vector2.zero, Vector2.zero, LabTheme.UiCyan);

            var handleArea = new GameObject("Handle Slide Area", typeof(RectTransform));
            handleArea.layer = parent.gameObject.layer;
            handleArea.transform.SetParent(sliderGo.transform, false);
            Stretch((RectTransform)handleArea.transform, Vector2.zero, Vector2.one, new Vector2(8f, 0f), new Vector2(-8f, 0f));
            var handle = CreatePanel("Handle", handleArea.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                new Vector2(0.5f, 0.5f), new Vector2(-8f, -10f), new Vector2(8f, 10f), LabTheme.UiText);
            handle.GetComponent<Image>().raycastTarget = true;

            var slider = sliderGo.GetComponent<Slider>();
            slider.minValue = minVal;
            slider.maxValue = maxVal;
            slider.value = Mathf.Clamp(initial, minVal, maxVal);
            slider.fillRect = (RectTransform)fill.transform;
            slider.handleRect = (RectTransform)handle.transform;
            slider.targetGraphic = handle.GetComponent<Image>();
            slider.direction = Slider.Direction.LeftToRight;
            slider.onValueChanged.AddListener(onChanged);
            return slider;
        }

        public void RefreshLobbySummary()
        {
            if (lobbySummaryText == null || game == null || game.Progression == null || game.Economy == null || game.SafetySystem == null)
                return;
            var chapter = Mathf.Clamp(game.Progression.Current?.Chapter ?? 5, 1, 5);
            lobbySummaryText.text = LabLocalization.Text(
                game.Progression.RankTitle + "  ·  Chương " + chapter + "/5  ·  "
                + game.SafetySystem.Credits.ToString("N0") + " cr  ·  "
                + game.Economy.BuiltModuleCount + "/" + LabEconomySystem.Modules.Count + " module  ·  "
                + LabGraphicsSettings.EffectivePresetShortLabel(),
                game.Progression.RankTitle + "  ·  Ch. " + chapter + "/5  ·  "
                + game.SafetySystem.Credits.ToString("N0") + " cr  ·  "
                + game.Economy.BuiltModuleCount + "/" + LabEconomySystem.Modules.Count + " built  ·  "
                + LabGraphicsSettings.EffectivePresetShortLabel());
        }

        public void RefreshSettingsValues()
        {
            if (graphicsPresetButtonText != null)
                graphicsPresetButtonText.text = LabLocalization.Text("ĐỒ HỌA · ", "GRAPHICS · ")
                    + LabGraphicsSettings.PresetLabel(LabGraphicsSettings.SelectedPreset);
            if (fpsTargetButtonText != null)
                fpsTargetButtonText.text = LabLocalization.Text("MỤC TIÊU FPS · ", "FPS TARGET · ")
                    + LabGraphicsSettings.FrameRateLabel();
            if (renderScaleButtonText != null)
            {
                var enabled = LabGraphicsSettings.SsaoEnabled || LabGraphicsSettings.BloomMipLevels > 0;
                renderScaleButton.interactable = enabled;
                renderScaleButtonText.color = enabled ? LabTheme.UiText : LabTheme.UiTextDim;
                renderScaleButtonText.text = LabLocalization.Text("Tỷ lệ hiệu ứng · ", "Effects scale · ")
                    + (enabled ? LabGraphicsSettings.RenderScaleLabel() : LabLocalization.Text("Không áp dụng", "Not applicable"));
            }
            if (adaptive60ButtonText != null)
                adaptive60ButtonText.text = LabLocalization.Text("ADAPTIVE 60 · ", "ADAPTIVE 60 · ")
                    + (LabGraphicsSettings.Adaptive60Enabled
                        ? LabLocalization.Text("BẬT", "ON")
                        : LabLocalization.Text("TẮT", "OFF"));

            var busNames = new[]
            {
                LabLocalization.Text("Tổng (Master)", "Master"),
                LabLocalization.Text("Nhạc nền", "Music"),
                LabLocalization.Text("Hiệu ứng (SFX)", "SFX"),
                LabLocalization.Text("Môi trường", "Ambience")
            };
            var buses = new[] { AudioBus.Master, AudioBus.Music, AudioBus.Sfx, AudioBus.Ambience };
            for (var i = 0; i < audioSliders.Length; i++)
            {
                if (audioSliderLabels[i] != null) audioSliderLabels[i].text = busNames[i];
                if (audioSliders[i] != null && game != null && game.AudioSystem != null)
                {
                    var v = game.AudioSystem.GetBusVolume(buses[i]);
                    audioSliders[i].SetValueWithoutNotify(v);
                    if (audioSliderValues[i] != null) audioSliderValues[i].text = Mathf.RoundToInt(v * 100f) + "%";
                }
            }
            if (mouseSensitivityLabel != null)
                mouseSensitivityLabel.text = LabLocalization.Text("Độ nhạy chuột", "Mouse sensitivity");
            if (mouseSensitivitySlider != null)
            {
                var sens = FirstPersonChemistController.MouseSensitivity;
                mouseSensitivitySlider.SetValueWithoutNotify(sens);
                if (mouseSensitivityValue != null) mouseSensitivityValue.text = sens.ToString("0.0");
            }
        }

        private void ShowSettings()
        {
            RefreshSettingsValues();
            SetMenuState(false, false, true);
            if (settingsBackButton != null)
            {
                settingsBackButton.Select();
            }
        }

        private void SetMenuState(bool mainMenu, bool pause, bool settings)
        {
            var inMenu = mainMenu || pause || settings || OperationsVisible;
            gameplayHud.alpha = inMenu ? 0f : 1f;
            gameplayHud.interactable = gameplayHud.blocksRaycasts = !inMenu;
            if (game.Player != null)
                game.Player.SetTitleView(mainMenu || (settings && settingsReturnToMainMenu));
            if (touchControlsRoot != null)
            {
                touchControlsRoot.SetActive(touchControlsEnabled && !inMenu && !ReactionPresentationVisible);
            }

            if (inMenu)
            {
                if (moveTouchZone != null) moveTouchZone.ResetPointer();
                if (lookTouchZone != null) lookTouchZone.ResetPointer();
            }

            if (mainMenuOverlay != null)
            {
                mainMenuOverlay.SetActive(mainMenu);
            }

            if (pauseOverlay != null)
            {
                pauseOverlay.SetActive(pause);
            }

            if (settingsOverlay != null)
            {
                settingsOverlay.SetActive(settings);
            }
        }

        private void SetNamedText(string objectName, string vietnamese, string english)
        {
            if (rootCanvas == null)
            {
                return;
            }

            var texts = rootCanvas.GetComponentsInChildren<Text>(true);
            for (var index = 0; index < texts.Length; index++)
            {
                if (texts[index].gameObject.name == objectName)
                {
                    texts[index].text = LabLocalization.Text(vietnamese, english);
                    return;
                }
            }
        }

        private void SetButtonLabel(string objectName, string vietnamese, string english)
        {
            if (rootCanvas == null)
            {
                return;
            }

            var buttons = rootCanvas.GetComponentsInChildren<Button>(true);
            for (var index = 0; index < buttons.Length; index++)
            {
                if (buttons[index].gameObject.name != objectName)
                {
                    continue;
                }

                var label = buttons[index].GetComponentInChildren<Text>(true);
                if (label != null)
                {
                    label.text = LabLocalization.Text(vietnamese, english);
                }

                return;
            }
        }

        private static string LocalizeCondition(ReactionOutcome outcome)
        {
            if (outcome != null && outcome.OrganicLab)
                return outcome.TemperatureC.ToString("0.#") + " °C · "
                    + (outcome.VolumeLitres * 1000d).ToString("0") + " mL · "
                    + LabLocalization.Text("pH chưa mô hình hóa", "pH not modelled");
            if (outcome == null || !LabLocalization.IsEnglish)
            {
                return outcome == null ? "—" : outcome.ConditionSummary;
            }

            return outcome.TemperatureC.ToString("0.#") + " °C · "
                + (outcome.VolumeLitres * 1000d).ToString("0") + " mL · pH "
                + outcome.EstimatedPH.ToString("0.00") + " · "
                + outcome.TotalConcentrationMolar.ToString("0.000") + " M · "
                + outcome.RateClass;
        }

        private static string LocalizeCatalyst(string summary)
        {
            if (!LabLocalization.IsEnglish)
            {
                return summary;
            }

            if (string.IsNullOrWhiteSpace(summary))
            {
                return "No catalyst required";
            }

            if (summary.IndexOf("Không yêu cầu", System.StringComparison.OrdinalIgnoreCase) >= 0)
            {
                return "No catalyst required";
            }

            return summary.Replace("có mặt, không tiêu hao", "present, not consumed").Replace("chưa có", "missing");
        }

        private static string LocalizeObservation(ReactionOutcome outcome)
        {
            if (outcome != null && outcome.OrganicLab && outcome.Status == ReactionStatus.Reaction)
                return LabLocalization.Text(outcome.Reaction?.Observation,
                    outcome.Reaction?.OrganicRule?.ObservationEn ?? OrganicLabChemistry.EnglishObservation(outcome.Reaction?.Id))
                    ?? outcome.Message ?? "—";
            var extension = outcome?.Reaction == null ? null : ExtendedSynthesisEngine.EnglishObservation(outcome.Reaction.Id);
            if (LabLocalization.IsEnglish && extension != null) return extension;
            if (outcome == null || !LabLocalization.IsEnglish)
            {
                return outcome?.Message ?? "—";
            }

            if (outcome.Status != ReactionStatus.Reaction)
            {
                switch (outcome.Status)
                {
                    case ReactionStatus.Blocked:
                        return "Reaction blocked. Adjust the required conditions or safety controls.";
                    case ReactionStatus.Waiting:
                        return "Waiting for another reagent or a required condition.";
                    case ReactionStatus.NoMatch:
                        return "No supported reaction is predicted for the current mixture.";
                    default:
                        return "The vessel is ready.";
                }
            }

            switch (outcome.Effect)
            {
                case ReactionEffect.Precipitate:
                    return "A solid precipitate forms. Observe the product colour and settling.";
                case ReactionEffect.Gas:
                    return "Gas is released. Keep the vessel in the fume hood and use the gas trap.";
                case ReactionEffect.Heat:
                    return "The mixture changes temperature as the reaction proceeds.";
                case ReactionEffect.Colour:
                    return "A visible colour change occurs in the mixture.";
                default:
                    return "A chemical transformation is observed in the vessel.";
            }
        }

        private static string LocalizeReactionStatus(ReactionStatus status)
        {
            switch (status)
            {
                case ReactionStatus.Reaction: return "REACTION";
                case ReactionStatus.Blocked: return "REACTION BLOCKED";
                case ReactionStatus.Waiting: return "WAITING FOR REAGENT";
                case ReactionStatus.NoMatch: return "NO PREDICTED REACTION";
                default: return "CLEAN VESSEL";
            }
        }

        private void CreateCrosshair(Transform parent)
        {
            var center = new Vector2(.5f, .5f);
            var dark = new Color(.025f, .032f, .044f);
            CreateCrosshairStroke(parent, "Crosshair Horizontal Edge", center, new Vector2(10f, 2.9f), dark);
            CreateCrosshairStroke(parent, "Crosshair Vertical Edge", center, new Vector2(2.9f, 10f), dark);
            crosshairHorizontal = CreateCrosshairStroke(parent, "Crosshair Horizontal", center, new Vector2(8.5f, 1.35f), LabTheme.UiText);
            crosshairVertical = CreateCrosshairStroke(parent, "Crosshair Vertical", center, new Vector2(1.35f, 8.5f), LabTheme.UiText);
        }

        private static Image CreateCrosshairStroke(Transform parent, string name, Vector2 center, Vector2 radius, Color colour)
        {
            var stroke = CreatePanel(name, parent, center, center, center, -radius, radius, colour).GetComponent<Image>();
            stroke.sprite = null;
            stroke.raycastTarget = false;
            return stroke;
        }

        private IEnumerator AnimateInspector(bool visible)
        {
            if (visible)
            {
                inspectorPanel.SetActive(true);
            }

            inspectorGroup.interactable = false;
            inspectorGroup.blocksRaycasts = false;
            var fromAlpha = inspectorGroup.alpha;
            var toAlpha = visible ? 1f : 0f;
            var fromPosition = inspectorRect.anchoredPosition;
            var toPosition = InspectorPosition(visible);
            var elapsed = 0f;

            while (elapsed < LabTheme.DurationShort)
            {
                elapsed += Time.unscaledDeltaTime;
                var t = Mathf.Clamp01(elapsed / LabTheme.DurationShort);
                var eased = 1f - Mathf.Pow(1f - t, 4f);
                inspectorGroup.alpha = Mathf.Lerp(fromAlpha, toAlpha, eased);
                inspectorRect.anchoredPosition = Vector2.LerpUnclamped(fromPosition, toPosition, eased);
                yield return null;
            }

            inspectorGroup.alpha = toAlpha;
            inspectorRect.anchoredPosition = toPosition;
            inspectorGroup.interactable = visible;
            inspectorGroup.blocksRaycasts = visible;
            inspectorAnimation = null;
            if (!visible)
            {
                inspectorPanel.SetActive(false);
            }
        }

        private IEnumerator HideTransientLater()
        {
            yield return new WaitForSecondsRealtime(3.6f);
            transientText.transform.parent.gameObject.SetActive(false);
        }

        private void RefreshSheet(Sheet sheet)
        {
            if (sheet == null || sheet != activeSheet || identity == null) return;
            identity.resizeTextMinSize = sheet == vesselSheet ? 9 : 12;
            identity.text = string.IsNullOrWhiteSpace(sheet.Formula) ? "—" : sheet.Formula;
            identityName.text = sheet.Name;
            identityTags.text = sheet.Tags;
            identityStructure.text = sheet.Structure;
            for (var i = 0; i < metricNames.Length; i++)
            {
                metricNames[i].text = sheet.Metrics[i].label;
                metricValues[i].text = sheet.Metrics[i].value;
            }
            overviewTab.GetComponentInChildren<Text>(true).color = showSpecs ? LabTheme.UiTextDim : LabTheme.UiAccent;
            specsTab.GetComponentInChildren<Text>(true).color = showSpecs ? LabTheme.UiAccent : LabTheme.UiTextDim;
            var rows = showSpecs ? sheet.Specs : sheet.Overview;
            var index = 0;
            foreach (var row in rows)
            {
                Print(row.label, 14, row.warning ? LabTheme.UiHazard : LabTheme.UiTextDim);
                Print(row.value, 17, row.warning ? LabTheme.UiHazard : LabTheme.UiText);
            }
            for (; index < facts.Count; index++) facts[index].gameObject.SetActive(false);
            factScroll.StopMovement();
            factScroll.content.anchoredPosition = Vector2.zero;

            void Print(string value, int size, Color color)
            {
                if (index == facts.Count)
                {
                    var label = CreateText(index % 2 == 0 ? "Fact label" : "Fact value", factScroll.content, "",
                        bodyFont, size, FontStyle.Normal, color, TextAnchor.UpperLeft,
                        Vector2.zero, Vector2.one, Vector2.zero, Vector2.zero);
                    label.resizeTextForBestFit = false;
                    label.supportRichText = false;
                    label.verticalOverflow = VerticalWrapMode.Overflow;
                    facts.Add(label);
                }
                var field = facts[index++];
                field.gameObject.SetActive(true);
                field.color = color;
                field.text = value;
            }
        }

        private static GameObject CreatePanel(
            string name,
            Transform parent,
            Vector2 anchorMin,
            Vector2 anchorMax,
            Vector2 pivot,
            Vector2 offsetMin,
            Vector2 offsetMax,
            Color colour)
        {
            var panel = new GameObject(name, typeof(RectTransform), typeof(Image));
            panel.layer = parent.gameObject.layer;
            panel.transform.SetParent(parent, false);
            var rect = panel.GetComponent<RectTransform>();
            rect.anchorMin = anchorMin;
            rect.anchorMax = anchorMax;
            rect.pivot = pivot;
            rect.offsetMin = offsetMin;
            rect.offsetMax = offsetMax;
            var image = panel.GetComponent<Image>();
            image.color = colour;
            if (colour.a > .9f && name.IndexOf("Rule", System.StringComparison.Ordinal) < 0)
            {
                image.sprite = GetRoundedSprite();
                image.type = Image.Type.Sliced;
            }
            image.raycastTarget = false;
            return panel;
        }

        private static Sprite GetRoundedSprite()
        {
            if (roundedSprite != null) return roundedSprite;
            const int size = 64;
            const float radius = 9f;
            var texture = new Texture2D(size, size, TextureFormat.RGBA32, false);
            texture.name = "Lab Rounded Surface";
            texture.filterMode = FilterMode.Bilinear;
            texture.wrapMode = TextureWrapMode.Clamp;
            var pixels = new Color[size * size];
            for (var y = 0; y < size; y++)
            for (var x = 0; x < size; x++)
            {
                var nearestX = Mathf.Clamp(x + 0.5f, radius, size - radius);
                var nearestY = Mathf.Clamp(y + 0.5f, radius, size - radius);
                var distance = Vector2.Distance(new Vector2(x + 0.5f, y + 0.5f),
                    new Vector2(nearestX, nearestY));
                pixels[y * size + x] = new Color(1f, 1f, 1f,
                    Mathf.Clamp01(radius - distance + 0.5f));
            }
            texture.SetPixels(pixels);
            texture.Apply(false, true);
            roundedSprite = Sprite.Create(texture, new Rect(0f, 0f, size, size),
                new Vector2(0.5f, 0.5f), 100f, 0u, SpriteMeshType.FullRect,
                new Vector4(16f, 16f, 16f, 16f));
            roundedSprite.name = "Lab Rounded Surface";
            return roundedSprite;
        }

        private static Sprite edgeVignetteSprite;

        private static Sprite GetEdgeVignetteSprite()
        {
            if (edgeVignetteSprite != null) return edgeVignetteSprite;
            const int size = 128;
            var texture = new Texture2D(size, size, TextureFormat.RGBA32, false);
            texture.name = "Lab Hazard Vignette";
            texture.filterMode = FilterMode.Bilinear;
            texture.wrapMode = TextureWrapMode.Clamp;
            var pixels = new Color[size * size];
            for (var y = 0; y < size; y++)
            for (var x = 0; x < size; x++)
            {
                var u = (x + 0.5f) / size * 2f - 1f;
                var v = (y + 0.5f) / size * 2f - 1f;
                var d = Mathf.Sqrt(u * u + v * v);
                var edge = Mathf.Clamp01((d - 0.58f) / 0.68f);
                pixels[y * size + x] = new Color(1f, 1f, 1f, edge * edge);
            }
            texture.SetPixels(pixels);
            texture.Apply(false, true);
            edgeVignetteSprite = Sprite.Create(texture, new Rect(0f, 0f, size, size),
                new Vector2(0.5f, 0.5f), 100f);
            edgeVignetteSprite.name = "Lab Hazard Vignette";
            return edgeVignetteSprite;
        }

        private static Sprite GetRoundedBorderSprite()
        {
            if (roundedBorderSprite != null) return roundedBorderSprite;
            const int size = 64;
            var texture = new Texture2D(size, size, TextureFormat.RGBA32, false);
            texture.name = "Lab Rounded Border";
            texture.filterMode = FilterMode.Bilinear;
            texture.wrapMode = TextureWrapMode.Clamp;
            var pixels = new Color[size * size];
            for (var y = 0; y < size; y++)
            for (var x = 0; x < size; x++)
            {
                var outer = RoundedCoverage(x + 0.5f, y + 0.5f, size, 0f, 9f);
                var inner = RoundedCoverage(x + 0.5f, y + 0.5f, size, 1.5f, 7.5f);
                pixels[y * size + x] = new Color(1f, 1f, 1f, Mathf.Max(0f, outer - inner));
            }
            texture.SetPixels(pixels);
            texture.Apply(false, true);
            roundedBorderSprite = Sprite.Create(texture, new Rect(0f, 0f, size, size),
                new Vector2(0.5f, 0.5f), 100f, 0u, SpriteMeshType.FullRect,
                new Vector4(16f, 16f, 16f, 16f));
            roundedBorderSprite.name = "Lab Rounded Border";
            return roundedBorderSprite;
        }

        private static float RoundedCoverage(float x, float y, float size, float inset, float radius)
        {
            var nearestX = Mathf.Clamp(x, inset + radius, size - inset - radius);
            var nearestY = Mathf.Clamp(y, inset + radius, size - inset - radius);
            var distance = Vector2.Distance(new Vector2(x, y), new Vector2(nearestX, nearestY));
            return Mathf.Clamp01(radius - distance + 0.5f);
        }

        private static Text CreateText(
            string name,
            Transform parent,
            string content,
            Font font,
            int fontSize,
            FontStyle style,
            Color colour,
            TextAnchor alignment,
            Vector2 anchorMin,
            Vector2 anchorMax,
            Vector2 offsetMin,
            Vector2 offsetMax)
        {
            var textObject = new GameObject(name, typeof(RectTransform), typeof(Text));
            textObject.layer = parent.gameObject.layer;
            textObject.transform.SetParent(parent, false);
            var rect = textObject.GetComponent<RectTransform>();
            rect.anchorMin = anchorMin;
            rect.anchorMax = anchorMax;
            rect.offsetMin = offsetMin;
            rect.offsetMax = offsetMax;

            var text = textObject.GetComponent<Text>();
            text.text = content;
            text.font = font;
            text.fontSize = fontSize;
            text.fontStyle = style;
            text.color = colour;
            text.alignment = alignment;
            text.horizontalOverflow = HorizontalWrapMode.Wrap;
            text.verticalOverflow = VerticalWrapMode.Truncate;
            text.resizeTextForBestFit = true;
            text.resizeTextMinSize = Mathf.Max(10, fontSize - 3);
            text.resizeTextMaxSize = fontSize;
            text.supportRichText = true;
            text.raycastTarget = false;
            text.lineSpacing = 1.08f;
            return text;
        }

        private static void AddOutline(GameObject target, Color color, Vector2 distance)
        {
            var border = new GameObject("Fine border", typeof(RectTransform), typeof(Image));
            border.layer = target.layer;
            border.transform.SetParent(target.transform, false);
            var rect = border.GetComponent<RectTransform>();
            rect.anchorMin = Vector2.zero;
            rect.anchorMax = Vector2.one;
            var padding = new Vector2(Mathf.Abs(distance.x), Mathf.Abs(distance.y));
            rect.offsetMin = -padding;
            rect.offsetMax = padding;
            var image = border.GetComponent<Image>();
            image.sprite = GetRoundedBorderSprite();
            image.type = Image.Type.Sliced;
            image.color = color;
            image.raycastTarget = false;
        }

        private Button CreateButton(
            string name,
            Transform parent,
            string label,
            Vector2 offsetMin,
            Vector2 offsetMax,
            UnityEngine.Events.UnityAction onClick,
            bool isPrimary = false)
        {
            var buttonObject = new GameObject(
                name,
                typeof(RectTransform),
                typeof(Image),
                typeof(Outline),
                typeof(Button));
            buttonObject.layer = parent.gameObject.layer;
            buttonObject.transform.SetParent(parent, false);
            var rect = buttonObject.GetComponent<RectTransform>();
            rect.anchorMin = Vector2.zero;
            rect.anchorMax = Vector2.zero;
            rect.offsetMin = offsetMin;
            rect.offsetMax = offsetMax;

            var normalBg = isPrimary ? LabTheme.UiButtonPrimary : LabTheme.UiButton;
            var hoverBg = isPrimary ? LabTheme.UiButtonPrimaryHover : LabTheme.UiButtonHover;
            var pressedBg = isPrimary ? LabTheme.UiButtonPrimaryPressed : LabTheme.UiButtonPressed;

            var image = buttonObject.GetComponent<Image>();
            image.color = Color.white; // Button ColorTint multiplies the base image.
            image.sprite = GetRoundedSprite();
            image.type = Image.Type.Sliced;
            image.raycastTarget = true;

            var focusOutline = buttonObject.GetComponent<Outline>();
            focusOutline.effectColor = Color.clear;
            focusOutline.effectDistance = new Vector2(1f, -1f);
            focusOutline.useGraphicAlpha = false;
            focusOutline.enabled = true;

            var button = buttonObject.GetComponent<Button>();
            button.targetGraphic = image;
            button.transition = Selectable.Transition.ColorTint;
            button.colors = new ColorBlock
            {
                normalColor = normalBg,
                highlightedColor = hoverBg,
                pressedColor = pressedBg,
                selectedColor = hoverBg,
                disabledColor = LabTheme.WithAlpha(LabTheme.UiButton, 0.4f),
                colorMultiplier = 1f,
                fadeDuration = LabTheme.DurationMicro
            };
            button.onClick.AddListener(onClick);

            CreateText(
                "Label",
                buttonObject.transform,
                label,
                bodyFont,
                isPrimary ? 18 : 16,
                FontStyle.Bold,
                isPrimary ? LabTheme.UiBackground : LabTheme.UiText,
                TextAnchor.MiddleCenter,
                Vector2.zero,
                Vector2.one,
                new Vector2(14f, 0f),
                new Vector2(-14f, 0f));

            var feedback = buttonObject.AddComponent<DesktopLabButtonFeedback>();
            feedback.Initialise(game, focusOutline, isPrimary);
            return button;
        }

        private static void Stretch(
            RectTransform rect,
            Vector2 anchorMin,
            Vector2 anchorMax,
            Vector2 offsetMin,
            Vector2 offsetMax)
        {
            rect.anchorMin = anchorMin;
            rect.anchorMax = anchorMax;
            rect.offsetMin = offsetMin;
            rect.offsetMax = offsetMax;
        }
    }

    public sealed class DesktopLabButtonFeedback :
        MonoBehaviour,
        IPointerEnterHandler,
        IPointerExitHandler,
        IPointerDownHandler,
        ISelectHandler,
        IDeselectHandler
    {
        private DesktopLabGame game;
        private Outline focusOutline;
        private bool isPrimary;
        private bool isSelected;

        public void Initialise(DesktopLabGame owner, Outline outline, bool primary = false)
        {
            game = owner;
            focusOutline = outline;
            isPrimary = primary;
        }

        public void OnPointerEnter(PointerEventData eventData)
        {
            if (focusOutline != null)
            {
                focusOutline.effectColor = isPrimary
                    ? Color.white
                    : new Color(0.90f, 0.66f, 0.24f, 0.75f);
                focusOutline.effectDistance = new Vector2(1f, -1f);
            }

            PlayHover();
        }

        public void OnPointerExit(PointerEventData eventData)
        {
            if (focusOutline != null && !isSelected)
            {
                focusOutline.effectColor = Color.clear;
                focusOutline.effectDistance = new Vector2(1f, -1f);
            }
        }

        public void OnPointerDown(PointerEventData eventData)
        {
            if (game != null && game.AudioSystem != null)
            {
                game.AudioSystem.PlayUiClick();
            }
        }

        public void OnSelect(BaseEventData eventData)
        {
            isSelected = true;
            if (focusOutline != null)
            {
                focusOutline.effectColor = isPrimary
                    ? Color.white
                    : new Color(0.90f, 0.66f, 0.24f, 0.85f);
                focusOutline.effectDistance = new Vector2(1f, -1f);
            }

            PlayHover();
        }

        public void OnDeselect(BaseEventData eventData)
        {
            isSelected = false;
            if (focusOutline != null)
            {
                focusOutline.effectColor = Color.clear;
                focusOutline.effectDistance = new Vector2(1f, -1f);
            }
        }

        private void PlayHover()
        {
            if (game != null && !game.IsLoading && game.AudioSystem != null)
            {
                game.AudioSystem.PlayUiHover();
            }
        }
    }
}
