using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using System.IO;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.SceneManagement;

namespace ChemistryLab.Desktop.Editor
{
    // Explicit opt-in review of the actual runtime room. No production scene decoration.
    [InitializeOnLoad]
    public static partial class LabVisualReview
    {
        private const string PendingKey = "ChemistryLab.VisualReview.Pending";
        private const string OutputKey = "ChemistryLab.VisualReview.Output";
        static LabVisualReview() { EditorApplication.playModeStateChanged += OnPlayState; }

        public static void Capture()
        {
            var args = Environment.GetCommandLineArgs();
            var output = "output/visual-upgrade/after";
            for (var i = 0; i + 1 < args.Length; i++)
                if (args[i] == "-reviewOutput") output = args[i + 1];
            Directory.CreateDirectory(output);
            SessionState.SetString(OutputKey, output);
            SessionState.SetBool(PendingKey, true);
            SessionState.SetInt(PendingKey + ".Exit", 0);
            SessionState.SetBool(PendingKey + ".Reduced", LabAccessibility.ReducedMotion);
            SessionState.SetInt(PendingKey + ".Language", (int)LabLocalization.Current);
            SessionState.SetString(PendingKey + ".Inventory", Path.Combine(Application.persistentDataPath,"chemistry-inventory.json"));
            var inventory=SessionState.GetString(PendingKey + ".Inventory","");
            SessionState.SetBool(PendingKey + ".InventoryExisted",File.Exists(inventory));
            if(File.Exists(inventory)) File.Copy(inventory,Path.Combine(output,"inventory-backup.tmp"),true);
            EditorSceneManager.OpenScene("Assets/ChemistryLab/Scenes/DesktopChemistryLab.unity");
            Debug.Log("VISUAL_REVIEW_EDITOR version=" + Application.unityVersion
                + " project=" + Application.dataPath + " scene=" + SceneManager.GetActiveScene().path
                + " pipeline=" + (UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline == null
                    ? "Built-in" : UnityEngine.Rendering.GraphicsSettings.currentRenderPipeline.name)
                + " compiling=" + EditorApplication.isCompiling + " play=" + EditorApplication.isPlaying);
            EditorApplication.EnterPlaymode();
        }

        private static void OnPlayState(PlayModeStateChange state)
        {
            if (!SessionState.GetBool(PendingKey, false)) return;
            if (state == PlayModeStateChange.ExitingPlayMode) FinishRecording();
            if (state == PlayModeStateChange.EnteredPlayMode)
            {
                var game = UnityEngine.Object.FindAnyObjectByType<DesktopLabGame>();
                var args = Environment.GetCommandLineArgs();
                var review = Array.IndexOf(args, "-motionReview") >= 0 ? VerifyMotion(game)
                    : Array.IndexOf(args, "-hudReview") >= 0 ? VerifyHud(game)
                    : Array.IndexOf(args, "-organicLabReview") >= 0 ? VerifyOrganicLab(game) : Run(game);
                game.StartCoroutine(Guard(review));
            }
            if (state == PlayModeStateChange.EnteredEditMode)
            {
                Time.captureDeltaTime = 0f;
                Time.timeScale = 1f;
                LabAccessibility.ReducedMotion=SessionState.GetBool(PendingKey + ".Reduced",false);
                LabLocalization.Current=(LabLanguage)SessionState.GetInt(PendingKey + ".Language",0);
                var inventory=SessionState.GetString(PendingKey + ".Inventory","");
                var backup=Path.Combine(SessionState.GetString(OutputKey,""),"inventory-backup.tmp");
                if(SessionState.GetBool(PendingKey + ".InventoryExisted",false)) File.Copy(backup,inventory,true);
                else if(File.Exists(inventory)) File.Delete(inventory);
                SessionState.SetBool(PendingKey, false);
                EditorApplication.Exit(SessionState.GetInt(PendingKey + ".Exit", 0));
            }
        }

        private static IEnumerator Guard(IEnumerator routine,bool finish = true)
        {
            while (true)
            {
                object next = null;
                var more = false;
                try { more = routine.MoveNext(); if (more) next = routine.Current; }
                catch (Exception error)
                {
                    Debug.LogException(error);
                    SessionState.SetInt(PendingKey + ".Exit", 1);
                    EditorApplication.ExitPlaymode();
                    yield break;
                }
                if (!more) break;
                if(next is IEnumerator nested) yield return Guard(nested,false);
                else yield return next;
                if (SessionState.GetInt(PendingKey + ".Exit", 0) != 0) yield break;
            }
            if(finish) EditorApplication.ExitPlaymode();
        }

        private static IEnumerator Run(DesktopLabGame game)
        {
            yield return null;
            SessionState.SetInt(PendingKey + ".Exit", 0);
            game.ResumeFromUi();
            game.Player.enabled = false;
            game.ToggleInspector(false);
            LabAccessibility.ReducedMotion=false;
            var camera = game.Player.ViewCamera;
            var arms = camera.transform.Find("POV Chemist Arms");
            if (arms != null) arms.gameObject.SetActive(false);
            var output = SessionState.GetString(OutputKey, "output/visual-upgrade/after");
            yield return new WaitForSecondsRealtime(1f);
            Time.captureDeltaTime = 1f / 30f;
            View(camera, new Vector3(4.6f, 1.64f, 4.8f), new Vector3(-0.8f, 1.1f, -1.8f), 66f);
            Save(game, output, "01-room");
            View(camera, new Vector3(1.1f, 1.64f, 2.3f), new Vector3(0f, 1.02f, 0f), 60f);
            Save(game, output, "02-workbench");
            View(camera, new Vector3(2.5f, 1.64f, -2.25f), new Vector3(0f, 1.62f, -4.65f), 62f);
            Save(game, output, "03-hood");
            View(camera, new Vector3(-3.9f, 1.64f, 1.3f), new Vector3(-6.1f, 1.55f, -0.9f), 62f);
            Save(game, output, "04-shelves");
            View(camera, new Vector3(3.4f, 1.64f, 1.8f), new Vector3(5.25f, 1.04f, 3.35f), 62f);
            Save(game, output, "05-sink");
            var clipboard = GameObject.Find("Research clipboard").transform;
            var receiptTray = GameObject.Find("Receipt tray").transform;
            var glazing = GameObject.Find("RoomDetail_Window").GetComponent<Renderer>();
            Require(glazing.sharedMaterial.shader.name == "ChemistryLab/WindowGlazing"
                && glazing.sharedMaterial.mainTexture.name == "WindowDaylight", "authored window mullions frame the photographic daylight view");
            var deskView = new Vector3(3.83f, 1.57f, -2.27f);
            Require(DeskPaperHit(deskView, clipboard) != null && DeskPaperHit(deskView, receiptTray) != null,
                "both analysis desk papers are visible and reachable through their own raycast");
            var ink = GameObject.Find("Procedural Laboratory").GetComponentInChildren<TextMesh>();
            Require(ink.GetComponent<MeshRenderer>().sharedMaterial.shader.name == "ChemistryLab/WorldInk",
                "printed labels use scene depth for occlusion");
            View(camera, deskView, new Vector3(4.49f, 1.05f, -2.25f), 54f);
            Save(game, output, "05b-analysis-desk", includeHud: false);
            game.Player.transform.position = new Vector3(0f, 0.02f, 2.1f);
            View(camera, new Vector3(0f, 1.64f, 1.5f), new Vector3(-0.5f, 1.08f, -0.5f), 66f);
            if (arms != null) arms.gameObject.SetActive(true);
            game.SelectChemical("copper-sulfate");
            yield return null;
            Save(game, output, "06-held");
            game.ToggleSampleOnPreparationSurface(LabStation.Workbench);
            yield return null;
            Save(game, output, "07-staged");
            if (arms != null) arms.gameObject.SetActive(false);
            var work = GameObject.Find("Workbench Vessel").transform;
            var hood = GameObject.Find("Fume Hood Vessel").transform;
            var overdraw = new List<OverdrawCase>();
            overdraw.Add(MeasureOverdraw(game, "workbench"));
            game.AddSelectedToVessel(LabStation.Workbench);
            Load(game, LabStation.Workbench, "sodium-hydroxide");
            yield return new WaitForSeconds(.31f);
            var formula = VisibleText(game, "Chalk equation");
            Require(game.Hud.ReactionPresentationVisible && formula.text == game.CurrentOutcome.Equation,
                "close-up preserves the complete balanced equation");
            var inspector = game.Hud.transform.Find("Desktop HUD/Safe HUD Content/Gameplay/Inspector");
            Require(inspector != null && !inspector.gameObject.activeInHierarchy,
                "close-up has no overlapping inspector");
            Save(game, output, "07b-reaction-board", afterLayout: () => VerifyEquationFit(formula));
            yield return CloseView(game, work);
            var liquid = work.Find("Vessel Contents").GetComponent<Renderer>();
            yield return new WaitForSeconds(.84f);
            Require(liquid.sharedMaterial.GetFloat("_MixProgress") < .99f, "volumetric pour in progress");
            Save(game, output, "08-precipitate", includeHud: false);
            yield return new WaitForSeconds(game.CurrentOutcome.EstimatedCompletionSeconds * .19f);
            Require(liquid.sharedMaterial.GetFloat("_Turbidity") > .13f, "suspended gel clouds liquid");
            Save(game, output, "08b-gel-suspended", includeHud: false);
            overdraw.Add(MeasureOverdraw(game, "suspended gel"));
            yield return FinishReaction(game, 13f);
            Require(work.Find("Settled Precipitate").gameObject.activeSelf
                && liquid.sharedMaterial.GetFloat("_Turbidity") < .015f, "gel settles below clear supernatant");
            Save(game, output, "08c-gel-settled", includeHud: false);
            overdraw.Add(MeasureOverdraw(game, "settled gel"));

            game.WashVessels();
            Load(game, LabStation.Workbench, "calcium-carbonate", "hydrochloric-acid");
            yield return CloseView(game, work);
            yield return new WaitForSeconds(.92f);
            Save(game, output, "09-gas", includeHud: false);
            overdraw.Add(MeasureOverdraw(game, "colourless gas"));
            yield return VerifyPresentation(game, output, work, hood, overdraw);
            WriteOverdraw(output, overdraw);
            yield return VerifyOperations(game, output, work);
            Time.captureDeltaTime = 0f;
            Debug.Log("VISUAL_REVIEW_PASS output=" + output + " play=" + Application.isPlaying);
        }

        private static IEnumerator VerifyHud(DesktopLabGame game)
        {
            yield return null;
            game.SetMissionGuide(true, persist: false);
            if (LabLocalization.IsEnglish) game.ToggleLanguage();
            var output = SessionState.GetString(OutputKey, "output/visual-upgrade/after");
            Save(game, output, "menu-vi-1440x900", 1440, 900);
            yield return VerifyLobbyPages(game, output, "vi", 1440, 900);
            game.Hud.ShowSettingsFromMainMenu();
            Save(game, output, "settings-vi-1440x900", 1440, 900);
            game.ToggleLanguage();
            Save(game, output, "settings-en-2560x1080", 2560, 1080);
            game.Hud.ReturnFromSettings();
            Save(game, output, "menu-en-2560x1080", 2560, 1080);
            yield return VerifyLobbyPages(game, output, "en", 2560, 1080);
            game.ToggleLanguage();
            game.ResumeFromUi();
            yield return null;
            yield return null;

            var camera = game.Player.ViewCamera;
            var viewPosition = camera.transform.position;
            var viewRotation = camera.transform.rotation;
            Require(Physics.Raycast(viewPosition, camera.transform.forward, out var hit, 3.4f)
                && hit.collider.GetComponentInParent<ChemicalBottleInteractable>() != null,
                "the starting view points to a reachable sample bottle");
            Require(VisibleText(game, "Interaction Prompt").text.StartsWith("E ·", StringComparison.Ordinal),
                "the starting bottle shows its interaction prompt");
            var health = VisibleText(game, "Safety State");
            var credits = VisibleText(game, "Credit Balance");
            Require(health.text == "Sức khỏe  100/100" && credits.text.StartsWith("Tín dụng", StringComparison.Ordinal),
                "Vietnamese health and credits use complete Unicode labels");
            foreach (var glyph in "ăâđêôơưắẦẺỀỎỨỆỤ↑↓")
                Require(health.font.HasCharacter(glyph), "HUD font contains U+" + ((int)glyph).ToString("X4"));
            Require(ConsoleButton(game, "Help Button").GetComponentInChildren<UnityEngine.UI.Text>().text == "Hướng dẫn",
                "guide button has its own label and Esc is reserved for the pause shortcut");
            game.Player.enabled = false;
            camera.transform.SetPositionAndRotation(viewPosition, viewRotation);
            Save(game, output, "hud-01-start-vi-1920x1080");
            Save(game, output, "hud-02-start-vi-1440x900", 1440, 900);
            game.ToggleDiagnostics();
            yield return null;
            Save(game, output, "diagnostics-vi-1440x900", 1440, 900);
            game.ToggleDiagnostics();
            game.ToggleLanguage();
            game.Player.enabled = true;
            yield return null;
            yield return null;
            game.Player.enabled = false;
            Require(VisibleText(game, "Wordmark").text == "Chemistry Lab 3D"
                && VisibleText(game, "Temperature").text.StartsWith("Vessel temp", StringComparison.Ordinal)
                && VisibleText(game, "Interaction Prompt").text.StartsWith("E · Pick up", StringComparison.Ordinal),
                "HUD temperature, wordmark and interaction prompt refresh in English");
            Save(game, output, "hud-03-start-en-2560x1080", 2560, 1080);
            game.Hud.SetInteractionPrompt(string.Empty);
            yield return VerifyMissionGuide(game, output);
            View(camera, new Vector3(0f, 1.78f, -.4f), new Vector3(0f, 1.83f, 5.75f), 62f);
            var board = GameObject.Find("Interactive High School Periodic Table");
            Require(board.GetComponentsInChildren<ElementTileInteractable>().Length == HighSchoolPeriodicTable.All.Count
                && board.transform.Find("Periodic Table Backing") != null, "the backed periodic table retains all interactive tiles");
            Save(game, output, "hud-04-periodic-table", includeHud: false);
            View(camera, new Vector3(.1f, 1.66f, 1.75f), new Vector3(-6.55f, 2.54f, 2.2f), 68f);
            Save(game, output, "hud-05-shelf-and-ppe-signs", includeHud: false);
            Debug.Log("LAB_HUD_PLAY_MODE_PASS output=" + output);
            if (Array.IndexOf(Environment.GetCommandLineArgs(), "-organicLabReview") >= 0)
                yield return VerifyOrganicLab(game);
        }

        private static IEnumerator VerifyLobbyPages(DesktopLabGame game, string output, string language, int width, int height)
        {
            for (var tab = 0; tab < 2; tab++)
            {
                game.OpenOnboarding(tab);
                yield return null;
                Require(game.Hud.OnboardingVisible && !game.Hud.PauseMenuVisible && game.Player.IsPaused,
                    "lobby guide owns input without a pause menu");
                Save(game, output, $"onboarding-{language}-{tab}", width, height);
                if (tab == 0) Save(game, output, $"onboarding-{language}-1080p");
                game.HandleEscape();
                Require(game.Hud.MainMenuVisible && !game.Hud.OnboardingVisible && game.Player.IsPaused,
                    "guide returns to lobby");
            }
            game.OpenOperationsFromLobby(LabOperationsPage.Store);
            yield return null;
            Save(game, output, $"shop-{language}", width, height);
            ConsoleButton(game, "Store mode Builder").onClick.Invoke();
            yield return null;
            Save(game, output, $"builder-{language}", width, height);
            ConsoleButton(game, "Store mode Supplies").onClick.Invoke();
            game.HandleEscape();
            Require(game.Hud.MainMenuVisible && !game.Hud.OperationsVisible && game.Player.IsPaused,
                "builder cannot bypass Start Lab");
        }

        private static IEnumerator VerifyMissionGuide(DesktopLabGame game, string output)
        {
            const LabStation bench = LabStation.Workbench;
            var marker = VisibleText(game, "Waypoint label");
            var instruction = VisibleText(game, "Guide instruction");
            var key = VisibleText(game, "Action key");
            Require(marker.text.Contains("CuSO") && instruction.text.StartsWith("Pick up"),
                "guide starts on the first objective bottle");
            game.SelectQuickChemical(0);
            yield return null;
            Require(key.text == "Backspace" && !marker.isActiveAndEnabled, "wrong sample has an undo hint");
            game.ClearSelectedChemical();
            game.SelectQuickChemical(1);
            game.AddSelectedToVessel(bench);
            yield return null;
            Require(game.GetVesselAdditionCount(bench) == 0 && marker.text.Contains("Sample tray"),
                "a rejected direct load keeps the tray as the next step");
            game.ToggleLanguage();
            yield return null;
            Require(marker.text.Contains("Khay") && instruction.text.Contains("CuSO"), "held step follows language");
            Save(game, output, "guide-01-tray-vi", 1920, 1080);
            game.ToggleSampleOnPreparationSurface(bench);
            yield return null;
            Require(marker.text.Contains("Bình") && instruction.text.StartsWith("Nạp"), "staged step targets vessel");
            game.ToggleSampleOnPreparationSurface(bench);
            yield return null;
            Require(marker.text.Contains("Khay"), "retrieval reverses the guide step");
            game.ToggleSampleOnPreparationSurface(bench);
            game.AddSelectedToVessel(bench);
            yield return null;
            Require(marker.text.Contains("NaOH") && VisibleText(game, "Required sample").text.Contains("Đã nạp"),
                "loaded input advances the guide without committing a reaction");
            yield return new WaitForSecondsRealtime(LabTheme.DurationShort + .05f);
            Save(game, output, "guide-02-second-sample-vi", 1440, 900);
            game.SetMissionGuide(false, persist: false);
            yield return null;
            Require(!marker.isActiveAndEnabled && !instruction.isActiveAndEnabled, "hidden guide removes instructions and marker");
            game.SetMissionGuide(true, persist: false);
            game.ToggleLanguage();
            LabAccessibility.ReducedMotion = true;
            game.SelectQuickChemical(2);
            game.ToggleSampleOnPreparationSurface(bench);
            game.AddSelectedToVessel(bench);
            yield return null;
            Require(game.Hud.ReactionPresentationVisible && !marker.isActiveAndEnabled, "no waypoint over the reaction");
            game.SkipReactionCamera();
            yield return null;
            yield return null;
            Require(key.text == "C" && marker.isActiveAndEnabled && game.Progression.CampaignIndex == 1,
                "after observation the previous result remains available for collection");
            game.CollectProduct(bench);
            yield return null;
            Require(marker.text.Contains("Sink"), "collected product points to the sink");
            game.ToggleInspector(true);
            yield return null;
            var classification = VisibleText(game, "Classification");
            bool SheetContains(string field, string value)
            {
                foreach (var label in classification.transform.parent.GetComponentsInChildren<UnityEngine.UI.Text>())
                    if (label.name == field && label.text.Contains(value)) return true;
                return false;
            }
            Require(SheetContains("Fact label", "Remaining") && SheetContains("Measure", "Purity")
                && classification.text.Contains("Hydroxide · Insoluble") && SheetContains("Fact value", "Environmental hazard"),
                "batch overview includes balance, purity, matrix classification and hazards");
            Save(game, output, "guide-03-sink-en", 2560, 1080);
            ConsoleButton(game, "Sheet Specs").onClick.Invoke();
            yield return null;
            Require(SheetContains("Fact value", ChemicalFormulaFormatter.FormatEquation(game.ProductBatches[0].SourceEquation)),
                "batch specifications show the complete source equation");
            game.ToggleLanguage();
            yield return null;
            Require(classification.text.Contains("Hiđroxit · Không tan")
                && marker.text.Contains("Bồn rửa"), "batch data and waypoint follow a language switch together");
            game.ToggleLanguage();
            game.WashVessels();
            game.ClearSelectedChemical();
            game.ToggleInspector(false);
            yield return null;
            Require(VisibleText(game, "Mission Progress").text.Contains("2/") && key.text != "C",
                "cleanup resumes the next pinned objective");
            game.OpenOperations(LabOperationsPage.Missions);
            yield return null;
            Require(!marker.isActiveAndEnabled, "waypoints stay out of the operations console");
            ConsoleButton(game, "Accept").onClick.Invoke();
            game.CloseOperations();
            yield return null;
            Require(VisibleText(game, "Mission Progress").text.StartsWith("Pinned")
                && VisibleText(game, "Mission Text").text.Contains(game.Progression.PinnedObjective.Formula),
                "pinned contract replaces campaign guidance");
            game.OpenOperations(LabOperationsPage.Missions);
            yield return null;
            ConsoleButton(game, "Pin campaign").onClick.Invoke();
            game.CloseOperations();
            yield return null;
            Require(VisibleText(game, "Mission Progress").text.StartsWith("Campaign 2/"),
                "re-pinning the campaign restores the active step");
            Debug.Log("LAB_GUIDE_PLAY_MODE_PASS");
        }

        private static IEnumerator VerifyOrganicLab(DesktopLabGame game)
        {
            yield return null;
            game.ResumeFromUi();
            game.Player.enabled = false;
            game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
            var vessel = GameObject.Find("Workbench Vessel").GetComponent<VesselInteractable>();
            var tray = GameObject.Find("Workbench Sample Preparation Tray").GetComponent<SamplePreparationInteractable>();
            View(game.Player.ViewCamera, new Vector3(0f, 1.64f, 1.5f), vessel.transform.position, 66f);
            LabAccessibility.ReducedMotion = false;
            if (LabLocalization.IsEnglish) game.ToggleLanguage();

            var output = SessionState.GetString(OutputKey, "output/visual-upgrade/after");
            var field = typeof(DesktopLabGame).GetField("labProfile", BindingFlags.Instance | BindingFlags.NonPublic);
            var profile = ((LabProfileStore)field.GetValue(game)).Data;
            var freeTick = DateTime.UtcNow.AddHours(-1).Ticks;
            profile.OrganicLabLastFreeUtcTicks = freeTick;

            game.SelectChemical("organic-lab-citric");
            Require(game.SelectedChemical == null, "organic catalogue rejects samples before opening");
            game.OpenOperations(LabOperationsPage.OrganicLab);
            Require(game.Hud.OperationsVisible && Time.timeScale == 0f, "Free Lab opens its paused console");
            Require(!ConsoleButton(game, "Mở miễn phí").interactable
                && !ConsoleButton(game, "Mở · 1 Lab Token").interactable, "free cooldown and empty token wallet are shown");
            var credits = game.SafetySystem.Credits;
            ConsoleButton(game, "Đổi 1 Lab Token").onClick.Invoke();
            Require(profile.OrganicLabTokens == 1 && game.SafetySystem.Credits == credits - OrganicLabAccess.TokenPriceCredits,
                "token exchange through the console spends 100 credits and grants one token");
            yield return null;
            Save(game, output, "organic-01-paid-unlock-vi", 1440, 900);
            var paid = ConsoleButton(game, "Mở · 1 Lab Token");
            Require(paid.interactable, "paid visit is enabled with a token");
            paid.onClick.Invoke();
            Require(profile.OrganicLabTokens == 0 && profile.OrganicLabLastFreeUtcTicks == freeTick,
                "paid visit consumes one token and preserves the free cooldown");

            TakeOrganicReviewSample(game, "C6H8O7", "citric");
            vessel.Interact();
            Require(game.SelectedChemical != null && game.GetVesselAdditionCount(LabStation.Workbench) == 0,
                "held organic sample cannot load directly into the vessel");
            tray.Interact();
            Require(game.SelectedChemical == null && game.HasStagedSample(LabStation.Workbench), "organic sample stages on the tray");
            vessel.Interact();
            Require(!game.HasStagedSample(LabStation.Workbench) && game.GetVesselAdditionCount(LabStation.Workbench) == 1,
                "vessel loads the staged organic sample exactly once");

            game.ToggleLanguage();
            game.OpenOperations(LabOperationsPage.OrganicLab);
            var search = game.Hud.GetComponentInChildren<UnityEngine.UI.InputField>();
            search.text = "sodium bicarbonate";
            yield return null;
            Save(game, output, "organic-02-catalogue-en");
            TakeOrganicReviewSample(game, "sodium bicarbonate", "bicarbonate");
            tray.Interact();
            vessel.Interact();
            var outcome = game.CurrentOutcome;
            Require(outcome.ReactionCommitted && outcome.OrganicLab && outcome.Effect == ReactionEffect.Gas
                && outcome.ReleasedGasGrams > 0d && !game.CanCollectProduct(LabStation.Workbench),
                "citric acid and bicarbonate commit a CO₂ reaction without creating campaign stock");
            Require(game.SafetySystem.LastIncident.CreditsLost > 0 && VisibleText(game, outcome.Safety).text == "WARNING",
                "the safety indicator warns when CO₂ exposure costs credits");
            yield return new WaitForSecondsRealtime(.4f);
            Require(game.Hud.ReactionPresentationVisible && VisibleText(game, "Chalk equation").text == outcome.Equation,
                "organic reaction presents its balanced equation on the close view");
            Save(game, output, "organic-03-reaction-equation-en");
            game.SkipReactionCamera();
            for (var frame = 0; frame < 8 && game.ReactionCameraActive; frame++) yield return null;
            Require(!game.ReactionCameraActive, "reaction close view can be skipped");

            game.WashVessels();
            TakeOrganicReviewSample(game, "sucrose", "sucrose");
            tray.Interact();
            vessel.Interact();
            TakeOrganicReviewSample(game, "distilled water", "water");
            tray.Interact();
            vessel.Interact();
            Require(game.CurrentOutcome.Status == ReactionStatus.Blocked, "hydrolysis waits for the required enzyme");
            TakeOrganicReviewSample(game, "sucrase", "sucrase");
            tray.Interact();
            vessel.Interact();
            Require(game.CurrentOutcome.ReactionCommitted && game.CurrentOutcome.Reaction.Id == "organic-lab-sucrose-hydrolysis"
                && profile.OrganicLabTokens == 0, "sucrase completes hydrolysis inside the same paid visit");
            yield return CaptureOrganicOptics(game, vessel.transform, output, "organic-04-fischer-layer", "esterification", 70f,
                "organic-lab-acetic", "organic-lab-ethanol", "sulfuric-acid");
            yield return CaptureOrganicOptics(game, vessel.transform, output, "organic-05-tollens-mirror", "tollens", 60f,
                "organic-lab-glucose", "silver-nitrate", "ammonia");
            Debug.Log("ORGANIC_LAB_PLAY_MODE_PASS output=" + output);
        }

        private static IEnumerator CaptureOrganicOptics(DesktopLabGame game, Transform vessel, string output,
            string name, string family, float temperature, params string[] chemicals)
        {
            game.SkipReactionCamera();
            for (var frame = 0; frame < 8 && game.ReactionCameraActive; frame++) yield return null;
            game.WashVessels();
            Load(game, LabStation.Workbench, chemicals);
            yield return new WaitForSeconds(ReactionVisualProfile.MixingSeconds);
            Require(game.CurrentOutcome.Status == ReactionStatus.Blocked
                && game.GetVesselAdditionCount(LabStation.Workbench) == chemicals.Length, name + " awaits heat");
            game.AdjustVesselTemperature(LabStation.Workbench, temperature - game.CurrentEnvironment.TemperatureC);
            var outcome = game.CurrentOutcome;
            Require(outcome.ReactionCommitted && outcome.RuleFamily == family && outcome.OrganicLab
                && !outcome.CanCollectProduct, name + " committed");
            yield return CloseView(game, vessel);
            yield return FinishReaction(game, 2f);
            var liquid = vessel.Find("Vessel Contents").GetComponent<Renderer>().sharedMaterial;
            var layer = liquid.GetFloat("_OrganicLayerFraction");
            var block = new MaterialPropertyBlock();
            var silver = 0f;
            foreach (var renderer in vessel.GetComponentsInChildren<Renderer>())
            {
                if (renderer.sharedMaterial == null || !renderer.sharedMaterial.HasProperty("_SilverMirror")) continue;
                renderer.GetPropertyBlock(block);
                silver = Mathf.Max(silver, block.GetFloat("_SilverMirror"));
            }
            Require(family == "esterification"
                ? outcome.FormsOrganicLayer && layer > 0f && layer < 1f && silver == 0f
                : outcome.FormsSilverMirror && silver > .95f && layer == 0f, name + " optical phase");
            Save(game, output, name, includeHud: false);
        }

        private static void TakeOrganicReviewSample(DesktopLabGame game, string filter, string id)
        {
            if (!game.Hud.OperationsVisible) game.OpenOperations(LabOperationsPage.OrganicLab);
            game.Hud.GetComponentInChildren<UnityEngine.UI.InputField>().text = filter;
            ConsoleButton(game, LabLocalization.Text("Lấy mẫu", "Take sample")).onClick.Invoke();
            Require(!game.Hud.OperationsVisible && game.SelectedChemical?.Id == "organic-lab-" + id,
                "catalogue search and take sample select " + id);
        }

        private static IEnumerator VerifyOperations(DesktopLabGame game, string output, Transform work)
        {
            game.WashVessels();
            game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
            game.ClearSelectedChemical();
            var economy = game.Economy;
            // The previous safety cases can exhaust the isolated review profile's balance.
            game.SafetySystem.Credit(300);
            var stock = economy.StockFor("copper-sulfate");
            var credits = game.SafetySystem.Credits;
            var camera = game.Player.ViewCamera;
            View(camera, new Vector3(3.83f, 1.57f, -2.27f), new Vector3(4.49f, 1.05f, -2.25f), 54f);
            if (LabLocalization.Current != LabLanguage.Vietnamese) game.ToggleLanguage();
            GameObject.Find("Research clipboard").GetComponent<LabInteractable>().Interact();
            Require(game.Hud.OperationsVisible && game.Hud.OperationsPage == LabOperationsPage.Missions,
                "research clipboard opens interactive contract sheets");
            yield return null;
            Save(game, output, "16a-contracts-vi-1920x1080");
            game.CloseOperations();
            GameObject.Find("Receipt tray").GetComponent<LabInteractable>().Interact();
            Require(game.Hud.OperationsVisible && Time.timeScale == 0f, "store opens a paused, pointer-ready console");
            var search = game.Hud.GetComponentInChildren<UnityEngine.UI.InputField>();
            search.text = "CuSO4";
            var quote = economy.BuyPrice("copper-sulfate", 25);
            var buy = ConsoleButton(game, "Buy copper-sulfate 25");
            buy.onClick.Invoke();
            Require(economy.StockFor("copper-sulfate") == stock + 25d
                && game.SafetySystem.Credits == credits - quote, "store debits credits and adds reagent grams");
            var purchase = economy.Receipts[economy.Receipts.Count - 1];
            Require(purchase.Kind == LabTradeKind.Supply && purchase.Grams == 25d && purchase.CreditChange == -quote
                && VisibleText(game, "Receipt item").text == purchase.Formula
                && VisibleText(game, "Receipt credit change").text.Contains(quote.ToString()),
                "printed purchase ticket presents the completed cash and reagent transaction");
            game.Hud.SetOperationsNotice("CuSO₄·5H₂O · +25 g", false);
            yield return null;
            Save(game, output, "16-supply-vi-1920x1080");
            if (LabLocalization.Current != LabLanguage.English) game.ToggleLanguage();
            yield return null;
            Save(game, output, "16b-supply-en-1920x1200", 1920, 1200);
            search.text = "";
            game.CloseOperations();
            Save(game, output, "16c-printed-receipt-3d", includeHud: false);

            var easy = game.Progression.Offers[0];
            Require(game.Progression.Accept(easy.Id), "research contract can be accepted");
            Load(game, LabStation.Workbench, "copper-sulfate", "sodium-hydroxide");
            yield return CloseView(game, work);
            game.CollectProduct(LabStation.Workbench);
            var initial = game.ProductBatches[game.ProductBatches.Count - 1];
            Require(initial.Formula == "Cu(OH)₂" && game.Progression.Qualifies(game.Progression.ContractObjective(easy), initial),
                "curated product qualifies for an accepted contract");
            game.OpenOperations(LabOperationsPage.Missions);
            yield return null;
            Save(game, output, "17-contract-delivery");
            var beforeDelivery = game.SafetySystem.Credits;
            ConsoleButton(game, "Deliver " + initial.BatchId).onClick.Invoke();
            var award = game.SafetySystem.Credits - beforeDelivery;
            Require(award > 0
                && game.Progression.FindOffer(easy.Id) == null, "delivery pays and rotates the contract slot");
            game.Hud.SetOperationsNotice(LabLocalization.Text("Mẫu đã giao · +", "Delivered · +") + award, false);
            yield return null;
            Save(game, output, "17b-contract-fulfilled", 2560, 1080);
            game.CloseOperations();
            game.WashVessels();
            game.ClearSelectedChemical();

            for (var i = 0; i < game.ProductBatches.Count + 1; i++)
            {
                game.CycleSynthesizedBatch();
                if (game.SelectedChemical?.Id == initial.ChemicalId) break;
            }
            Require(game.SelectedChemical?.Id == initial.ChemicalId, "I selects an actual synthesized inventory batch");
            game.ToggleSampleOnPreparationSurface(LabStation.Workbench);
            game.AddSelectedToVessel(LabStation.Workbench);
            Require(game.CurrentOutcome.Status == ReactionStatus.Blocked, "thermal step waits for its simulation condition");
            for (var i = 0; i < 4; i++) game.AdjustVesselTemperature(LabStation.Workbench, 25f);
            yield return CloseView(game, work);
            Require(game.CurrentOutcome.Reaction?.Id == "extended-copper-hydroxide-oxide", "reused batch commits one extended synthesis");
            game.CollectProduct(LabStation.Workbench);
            var oxide = game.ProductBatches[game.ProductBatches.Count - 1];
            Require(oxide.Formula == "CuO" && oxide.SynthesisDepth == 2 && oxide.HasAncestor("Cu(OH)₂"),
                "two-step product records the charged precursor and its equation");
            game.OpenOperations(LabOperationsPage.Journal);
            yield return null;
            Save(game, output, "18-synthesis-journal");
            ConsoleButton(game, "Equation board").onClick.Invoke();
            var history = game.Progression.ObservedReactions;
            Require(VisibleText(game, "Chalk equation").text == history[history.Count - 1].Equation,
                "the journal board reads the complete recorded equation");
            var longest = history[history.Count - 1];
            foreach (var record in history)
                if ((record.Equation?.Length ?? 0) > (longest.Equation?.Length ?? 0)) longest = record;
            if (longest != history[history.Count - 1]) ConsoleButton(game, "Read equation " + longest.Id).onClick.Invoke();
            var chalk = VisibleText(game, "Chalk equation");
            Require(chalk.text == longest.Equation, "selecting a record writes its equation without abbreviation");
            yield return null;
            Save(game, output, "18b-journal-board", 2560, 1080, afterLayout: () => VerifyEquationFit(chalk));
            Save(game, output, "18c-journal-board-16x10", 1920, 1200, afterLayout: () => VerifyEquationFit(chalk));
            game.CloseOperations();

            game.OpenOperations(LabOperationsPage.Store);
            yield return null;
            ConsoleButton(game, "Sell batches").onClick.Invoke();
            yield return null;
            Save(game, output, "19-brokerage");
            var grams = oxide.AvailableGrams;
            var sell = ConsoleButton(game, "Sell " + oxide.BatchId);
            sell.transform.parent.GetComponentInChildren<UnityEngine.UI.InputField>().text =
                (grams * .75d).ToString("0.000", System.Globalization.CultureInfo.InvariantCulture);
            var beforeSale = game.SafetySystem.Credits;
            sell.onClick.Invoke();
            Require(game.SafetySystem.Credits > beforeSale && oxide.AvailableGrams < grams,
                "brokerage sells a portion and retains the remainder");
            var sale = economy.Receipts[economy.Receipts.Count - 1];
            Require(sale.Kind == LabTradeKind.Brokerage && sale.CreditChange == game.SafetySystem.Credits - beforeSale
                && sale.BatchId == oxide.BatchId && VisibleText(game, "Receipt item").text == oxide.Formula,
                "sale updates the ticket to the actual partial batch sale");
            yield return null;
            Save(game, output, "19b-sale-receipt", 1920, 1200);
            ConsoleButton(game, "Older receipt").onClick.Invoke();
            Require(VisibleText(game, "Receipt number and date").text.Contains("#" + purchase.Number),
                "earlier purchase ticket remains available after a sale");
            game.CloseOperations();
            game.WashVessels();
            game.ClearSelectedChemical();

            // Exercise the fictional safety score independently of substance formulas.
            Load(game, LabStation.Workbench, "water");
            yield return CloseView(game, work);
            game.ObserveReviewInstability(LabStation.Workbench);
            yield return new WaitForSeconds(.48f);
            Require(game.Catastrophes.Stage(LabStation.Workbench) == LabWarningStage.Warning, "station shows first warning before failure");
            Save(game, output, "20-warning");
            game.SetPaused(true);
            yield return new WaitForSecondsRealtime(.30f);
            Require(game.Catastrophes.Stage(LabStation.Workbench) == LabWarningStage.Warning, "pause freezes catastrophe countdown");
            game.SetPaused(false);
            yield return new WaitForSeconds(.79f);
            Require(game.Catastrophes.Stage(LabStation.Workbench) == LabWarningStage.Critical, "pressure warning escalates");
            yield return new WaitForSeconds(.90f);
            Require(game.Catastrophes.Broken(LabStation.Workbench) && !game.Catastrophes.Broken(LabStation.FumeHood)
                && game.GetVesselAdditionCount(LabStation.Workbench) == 0
                && !work.Find("Authored ReactionFlask").gameObject.activeSelf, "failure clears only the damaged vessel");
            var arms = camera.transform.Find("POV Chemist Arms");
            if (arms != null) arms.gameObject.SetActive(false);
            View(camera, work.position + new Vector3(.29f, .28f, .53f), work.position + Vector3.up * .045f, 42f);
            VerifyAccidentAllocations(game);
            Save(game, output, "21-vessel-failure", includeHud: false);
            yield return new WaitForSeconds(.52f);
            Save(game, output, "21b-vessel-dust", includeHud: false);
            game.OpenOperations(LabOperationsPage.Safety);
            yield return null;
            Save(game, output, "22-incident-journal");
            Require(!game.RepairStation(LabStation.Workbench), "damaged station remains locked during cooldown");
            game.CloseOperations();
            yield return new WaitForSeconds(LabCatastropheSystem.RepairSeconds);
            game.WashVessels();
            Require(!game.Catastrophes.Broken(LabStation.Workbench) && work.Find("Authored ReactionFlask").gameObject.activeSelf,
                "sink cleanup replaces the flask after cooldown");
            yield return CloseView(game, work);
            Save(game, output, "23-station-recovered", includeHud: false);
            LabAccessibility.ReducedMotion = true;
            game.ObserveReviewInstability(LabStation.Workbench);
            yield return new WaitForSeconds(LabCatastropheSystem.WarningSeconds + .15f);
            var effects = work.Find("Station accident effects");
            Require(game.Catastrophes.Broken(LabStation.Workbench)
                && !effects.Find("Pressure ripple").GetComponent<Renderer>().enabled,
                "reduced motion retains damage while suppressing the pressure ripple");
            View(camera, work.position + new Vector3(.29f, .28f, .53f), work.position + Vector3.up * .045f, 42f);
            Save(game, output, "24-reduced-motion-failure", includeHud: false);
        }

        private static UnityEngine.UI.Button ConsoleButton(DesktopLabGame game, string label)
        {
            foreach (var button in game.Hud.GetComponentsInChildren<UnityEngine.UI.Button>())
            {
                if (button.gameObject.name == label) return button;
                var text = button.GetComponentInChildren<UnityEngine.UI.Text>();
                if (text != null && text.text == label) return button;
            }
            throw new InvalidOperationException("Missing operations action " + label);
        }

        private static UnityEngine.UI.Text VisibleText(DesktopLabGame game, string name)
        {
            foreach (var text in game.Hud.GetComponentsInChildren<UnityEngine.UI.Text>())
                if (text.gameObject.name == name) return text;
            throw new InvalidOperationException("Missing printed text " + name);
        }

        private static LabInteractable DeskPaperHit(Vector3 at, Transform paper)
        {
            var direction = paper.position + Vector3.up * .022f - at;
            if (!Physics.Raycast(at, direction, out var hit, 1.5f) || hit.collider.transform != paper) return null;
            return hit.collider.GetComponent<LabInteractable>();
        }

        private static void VerifyEquationFit(UnityEngine.UI.Text equation)
        {
            // The custom equation line typesets coefficients, phases and conditions separately.
            var mesh = equation.canvasRenderer.GetMesh();
            var rect = equation.rectTransform.rect;
            Require(mesh != null && mesh.vertexCount > 0 && mesh.bounds.min.x >= rect.xMin - 1f
                && mesh.bounds.max.x <= rect.xMax + 1f && mesh.bounds.min.y >= rect.yMin - 1f
                && mesh.bounds.max.y <= rect.yMax + 1f, "typeset equation fits on the resized board");
        }

        private static void VerifyAccidentAllocations(DesktopLabGame game)
        {
            var field = typeof(DesktopLabGame).GetField("accidentVisuals", BindingFlags.Instance | BindingFlags.NonPublic);
            var visuals = (IDictionary)field.GetValue(game);
            var visual = visuals[LabStation.Workbench];
            var tick = (Action<float, LabWarningStage, bool, bool>)Delegate.CreateDelegate(
                typeof(Action<float, LabWarningStage, bool, bool>), visual, visual.GetType().GetMethod("Tick"));
            tick(.001f, LabWarningStage.Damaged, false, false);
            var before = GC.GetAllocatedBytesForCurrentThread();
            for (var i = 0; i < 48; i++) tick(.001f, LabWarningStage.Damaged, false, false);
            var allocated = GC.GetAllocatedBytesForCurrentThread() - before;
            Require(allocated == 0L, "sampled accident VFX ticks allocate " + allocated + " GC bytes");
        }

        private static IEnumerator VerifyPresentation(DesktopLabGame game, string output, Transform work,
            Transform hood, List<OverdrawCase> overdraw)
        {
            var camera = game.Player.ViewCamera;
            var liquid = work.Find("Vessel Contents").GetComponent<Renderer>();
            var bubbles = work.Find("NucleationBubbles").GetComponent<ParticleSystem>();
            Require(game.CurrentOutcome.VisualProfile.Gas.SurfaceNucleation
                && !work.Find("GasPlume").GetComponent<Renderer>().enabled, "colourless gas has surface bubbles and no plume");
            CheckBubbles(bubbles, liquid.sharedMaterial.GetVector("_LiquidBounds").y);
            var gasTime = bubbles.time;
            var colour = liquid.sharedMaterial.color;
            var phaseTime = liquid.sharedMaterial.GetFloat("_VisualTime");
            game.SetPaused(true);
            yield return new WaitForSecondsRealtime(.26f);
            Require(Time.timeScale == 0f && Mathf.Abs(bubbles.time - gasTime) < .001f
                && liquid.sharedMaterial.color == colour && liquid.sharedMaterial.GetFloat("_VisualTime") == phaseTime,
                "pause freezes particles, colour and shader clock (particle time " + gasTime + " -> " + bubbles.time + ")");
            Save(game, output, "09b-paused", includeHud: false);
            game.SetPaused(false);

            View(camera, new Vector3(0f, 1.64f, 1.35f), new Vector3(-.82f, 1.085f, -.72f), 66f);
            Physics.SyncTransforms();
            Require(Physics.Raycast(camera.transform.position, camera.transform.forward, out var trayHit, 3.35f)
                && trayHit.collider.GetComponentInParent<SamplePreparationInteractable>() != null,
                "authored art leaves preparation tray raycast clear");
            View(camera, new Vector3(0f, 1.64f, 1.35f), work.position + Vector3.up * .19f, 66f);
            Require(Physics.Raycast(camera.transform.position, camera.transform.forward, out var vesselHit, 3.35f)
                && vesselHit.collider.GetComponentInParent<VesselInteractable>() != null,
                "authored art leaves vessel raycast clear");

            game.Player.transform.position = new Vector3(0f, .02f, -2.9f);
            Load(game, LabStation.FumeHood, "copper-sulfate", "sodium-hydroxide");
            game.SkipReactionCamera();
            yield return new WaitForSeconds(1.1f);
            VerifyVisualAllocations(game);
            LabAccessibility.ReducedMotion = true;
            yield return null;
            Require(bubbles.main.simulationSpeed <= .36f, "reduced motion slows active gas bubbles");
            Require(!work.Find("Settled Precipitate").gameObject.activeSelf
                && hood.Find("Settled Precipitate").gameObject.activeSelf, "two vessel sediment states are independent");
            Require(liquid.sharedMaterial != hood.Find("Vessel Contents").GetComponent<Renderer>().sharedMaterial,
                "two vessel liquid materials are independent");
            game.WashVessels();
            Require(bubbles.particleCount == 0 && !work.Find("Settled Precipitate").gameObject.activeSelf
                && !hood.Find("Settled Precipitate").gameObject.activeSelf && !liquid.enabled,
                "cleanup clears both vessel effects");

            game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
            game.SelectChemical("copper-sulfate");
            game.AddSelectedToVessel(LabStation.Workbench);
            Require(game.GetVesselAdditionCount(LabStation.Workbench) == 0, "held sample cannot load vessel");
            game.ToggleSampleOnPreparationSurface(LabStation.Workbench);
            game.Player.transform.position = new Vector3(0f, .02f, 5f);
            game.AddSelectedToVessel(LabStation.Workbench);
            Require(game.GetVesselAdditionCount(LabStation.Workbench) == 0 && game.HasStagedSample(LabStation.Workbench),
                "remote load preserves staged sample");
            game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
            game.AddSelectedToVessel(LabStation.Workbench);
            Require(game.GetVesselAdditionCount(LabStation.Workbench) == 1 && !game.HasStagedSample(LabStation.Workbench),
                "in range staged sample loads");
            var beforePosition = camera.transform.localPosition;
            var beforeRotation = camera.transform.localRotation;
            var beforeFov = camera.fieldOfView;
            Load(game, LabStation.Workbench, "sodium-hydroxide");
            yield return null;
            Require(camera.transform.localPosition == beforePosition && camera.transform.localRotation == beforeRotation
                && Mathf.Approximately(camera.fieldOfView, beforeFov) && liquid.sharedMaterial.GetFloat("_Motion") == 0f
                && liquid.sharedMaterial.GetFloat("_MixProgress") == 1f, "reduced motion keeps the camera and liquid motion still");
            Require(game.Hud.ReactionPresentationVisible && VisibleText(game, "Chalk equation").text == game.CurrentOutcome.Equation,
                "reduced motion retains the equation board");
            game.SkipReactionCamera();
            yield return null;
            Require(!game.ReactionCameraActive && camera.transform.localPosition == beforePosition
                && camera.transform.localRotation == beforeRotation && Mathf.Approximately(camera.fieldOfView, beforeFov),
                "close view skip restores exact camera state");
            yield return CloseView(game, work);
            Save(game, output, "10-reduced-motion", includeHud: false);
            game.CollectProduct(LabStation.Workbench);
            Require(!game.CanCollectProduct(LabStation.Workbench)
                && work.Find("Settled Precipitate").gameObject.activeSelf, "collection keeps sediment and is once only");

            game.WashVessels();
            LabAccessibility.ReducedMotion = false;
            game.Player.transform.position = new Vector3(0f, .02f, -2.9f);
            var health = game.SafetySystem.Health;
            Load(game, LabStation.FumeHood, "sodium-sulfide", "hydrochloric-acid");
            game.SkipReactionCamera();
            yield return new WaitForSeconds(.45f);
            Require(game.CurrentOutcome.Hazard != null && game.SafetySystem.FumeHoodFanOn
                && game.CurrentOutcome.VisualProfile.Gas.HasBubbles
                && !hood.Find("GasPlume").GetComponent<Renderer>().enabled,
                "colourless hazardous gas retains hood controls and has no visible plume");
            game.WashVessels();
            game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
            Load(game, LabStation.Workbench, "sodium-sulfide", "hydrochloric-acid");
            game.SkipReactionCamera();
            yield return null;
            Require(game.SafetySystem.Health < health, "uncontrolled hazardous gas retains health consequences");

            game.WashVessels();
            Load(game, LabStation.Workbench, "iron", "copper-sulfate");
            Require(game.CurrentOutcome.Effect == ReactionEffect.Colour, "reviewed displacement reaction resolves");
            yield return CloseView(game, work);
            var initialColour = liquid.sharedMaterial.color;
            yield return new WaitForSeconds(.66f);
            Require(liquid.sharedMaterial.color != initialColour, "solution colour develops during committed reaction");
            yield return FinishReaction(game, .5f);
            var final = game.CurrentOutcome.VisualProfile.Solution.EndColor;
            var displayed = liquid.sharedMaterial.color;
            var fragment = work.Find("Solid Reactants").GetChild(0).GetComponent<Renderer>();
            var block = new MaterialPropertyBlock();
            fragment.GetPropertyBlock(block);
            Require(displayed == final && displayed.g > displayed.r && displayed.g > displayed.b && fragment.enabled
                && block.GetFloat("_CoatingCoverage") > .25f && block.GetColor("_CoatingColor").r > block.GetColor("_CoatingColor").b,
                "completed solution is pale green and separate from copper coating");
            Save(game, output, "11-colour-outcome", includeHud: false);

            game.WashVessels();
            game.AdjustVesselTemperature(LabStation.Workbench, 75f);
            Load(game, LabStation.Workbench, "sodium-hydroxide", "hydrochloric-acid");
            yield return CloseView(game, work);
            yield return new WaitForSeconds(1.05f);
            foreach (var renderer in work.Find("Authored ReactionFlask").GetComponentsInChildren<Renderer>())
                if (renderer.sharedMaterial.HasProperty("_Condensation")) { renderer.GetPropertyBlock(block); break; }
            Require(game.CurrentOutcome.TemperatureC > 90f && block.GetFloat("_Condensation") > .3f,
                "hot vessel condenses moisture above the meniscus");
            Save(game, output, "12-hot-mixture", includeHud: false);
            overdraw.Add(MeasureOverdraw(game, "hot flask"));

            game.WashVessels();
            Load(game, LabStation.Workbench, "lead-nitrate", "potassium-iodide");
            yield return CloseView(game, work);
            yield return new WaitForSeconds(Mathf.Min(2f, game.CurrentOutcome.EstimatedCompletionSeconds * .22f));
            Require(game.CurrentOutcome.VisualProfile.Precipitates[0].Morphology == PrecipitateMorphology.CrystallineSparkle
                && work.Find("PrecipitatePlume/CrystallineSparkle").GetComponent<ParticleSystem>().particleCount > 0,
                "lead iodide forms falling crystals");
            Save(game, output, "13-iodide-crystals", includeHud: false);
            overdraw.Add(MeasureOverdraw(game, "iodide crystals"));
            yield return FinishReaction(game, 2f);
            var crystallized = work.Find("Settled Precipitate").GetComponent<Renderer>();
            crystallized.GetPropertyBlock(block);
            Require(crystallized.gameObject.activeSelf && Mathf.RoundToInt(block.GetFloat("_Morphology"))
                == (int)PrecipitateMorphology.CrystallineSparkle, "settled lead iodide retains crystalline shading");
            Save(game, output, "13b-iodide-settled", includeHud: false);
            overdraw.Add(MeasureOverdraw(game, "settled iodide"));

            game.WashVessels();
            game.Player.transform.position = new Vector3(0f, .02f, -2.9f);
            game.AdjustSelectedAmount(25f - game.SelectedAmountGrams);
            Load(game, LabStation.FumeHood, "nitric-acid", "nitric-acid", "nitric-acid");
            game.AdjustSelectedAmount(10f - game.SelectedAmountGrams);
            Load(game, LabStation.FumeHood, "copper");
            yield return CloseView(game, hood, true);
            yield return new WaitForSeconds(3.7f);
            var no2 = game.CurrentOutcome;
            var plume = hood.Find("GasPlume").GetComponent<Renderer>();
            plume.GetPropertyBlock(block);
            var cloudCount = Mathf.RoundToInt(block.GetFloat("_CloudCount"));
            var cloudCenters = block.GetVectorArray("_CloudCenters");
            var farthestZ = 0f;
            for (var i = 0; i < cloudCount; i++)
                farthestZ = Mathf.Min(farthestZ, cloudCenters[i].z);
            Save(game, output, "14-no2-extraction", includeHud: false);
            Require(no2.Reaction?.Id == "redox-copper-nitric-concentrated" && no2.VisualProfile.Gas.Formula == "NO2"
                && no2.VisualProfile.Gas.GasVisiblePlume && plume.enabled && farthestZ < -.075f && game.SafetySystem.FumeHoodFanOn
                && no2.VisualProfile.Solution.EndColor.b > no2.VisualProfile.Solution.EndColor.r,
                "NO2 remains brown above blue solution and drifts to the hood extraction slot ("
                + no2.Reaction?.Id + ", puffs " + cloudCount + ", local depth " + farthestZ.ToString("0.000") + " m)");
            overdraw.Add(MeasureOverdraw(game, "NO2 and hood glass"));
            VerifyVisualAllocations(game);

            game.WashVessels();
            Load(game, LabStation.FumeHood, "sulfuric-acid", "potassium-permanganate", "hydrogen-peroxide");
            yield return CloseView(game, hood);
            yield return new WaitForSeconds(.68f);
            var fading = game.CurrentOutcome.VisualProfile;
            Require(game.CurrentOutcome.IsRedox && fading.Solution.StartColor.r > fading.Solution.StartColor.g
                && fading.Solution.StartColor.b > fading.Solution.StartColor.g && !fading.Gas.GasVisiblePlume,
                "permanganate starts purple and evolves with colourless oxygen");
            Save(game, output, "15-permanganate-start", includeHud: false);
            yield return FinishReaction(game, .75f);
            Require(hood.Find("Vessel Contents").GetComponent<Renderer>().sharedMaterial.color == fading.Solution.EndColor
                && fading.Solution.EndColor.g > .90f, "reduced permanganate solution ends nearly colourless");
            Save(game, output, "15b-permanganate-faded", includeHud: false);

            game.WashVessels();
            game.ToggleInspector(false);
            View(camera, new Vector3(1.1f, 1.64f, 2.3f), new Vector3(0f, 1.02f, 0f), 60f);
            foreach (var language in new[] { LabLanguage.Vietnamese, LabLanguage.English })
            {
                if (LabLocalization.Current != language) game.ToggleLanguage();
                foreach (var size in new[] { new Vector2Int(1920, 1080), new Vector2Int(1920, 1200), new Vector2Int(2560, 1080) })
                {
                    yield return null;
                    Save(game, output, "hud-" + language + "-" + size.x + "x" + size.y, size.x, size.y);
                }
            }
            if (Array.IndexOf(Environment.GetCommandLineArgs(), "-reviewNoVideo") < 0)
            {
                game.Player.transform.position = new Vector3(0f, .02f, 2.1f);
                Load(game, LabStation.Workbench, "copper-sulfate", "sodium-hydroxide");
                yield return CloseView(game, work);
                var video = Path.Combine(output, "video-frames");
                Directory.CreateDirectory(video);
                Time.captureDeltaTime = 1f / 12f;
                for (var i = 0; i < 90; i++)
                {
                    yield return null;
                    Save(game, video, "frame-" + i.ToString("D4"), 1280, 720);
                }
            }
            File.WriteAllText(Path.Combine(output, "play-mode-checks.txt"),
                "Passed staged workflow, independent vessels, pause and reduced motion, phase-specific colours, "
                + "solid nucleation, condensation, hood extraction and zero managed allocations in sampled vessel ticks.\n");
        }

        private static IEnumerator CloseView(DesktopLabGame game, Transform vessel, bool showExtraction = false)
        {
            game.SkipReactionCamera();
            for (var frame = 0; frame < 8 && game.ReactionCameraActive; frame++) yield return null;
            game.ToggleInspector(false);
            var position = showExtraction ? new Vector3(.32f, .23f, .37f) : new Vector3(.143f, .165f, .304f);
            var target = showExtraction ? new Vector3(0f, .108f, -.090f) : new Vector3(0f, .087f, 0f);
            View(game.Player.ViewCamera, vessel.position + position, vessel.position + target, 41f);
        }

        private static IEnumerator FinishReaction(DesktopLabGame game, float settleSeconds)
        {
            Time.timeScale = 18f;
            yield return new WaitForSeconds(Mathf.Max(.75f, game.CurrentOutcome.EstimatedCompletionSeconds) + settleSeconds);
            Time.timeScale = 1f;
        }

        private static void CheckBubbles(ParticleSystem bubbles, float surface)
        {
            var particles = new ParticleSystem.Particle[bubbles.main.maxParticles];
            var count = bubbles.GetParticles(particles);
            var attached = 0;
            var contained = true;
            for (var i = 0; i < count; i++)
            {
                var p = particles[i];
                var r = p.startSize * .5f;
                var radial = new Vector2(p.position.x, p.position.z).magnitude;
                contained &= p.position.y - r >= VesselContentsGeometry.Bottom - .001f && p.position.y + r <= surface + .001f
                    && radial + r <= VesselContentsGeometry.RadiusAt(p.position.y);
                if ((p.randomSeed & 1u) != 0) attached++;
            }
            Require(contained && count > 0 && attached == count, "bubbles nucleate on solid and stay inside the flask");
        }

        private static void VerifyVisualAllocations(DesktopLabGame game)
        {
            // Bind delegates outside measurement so only the production tick is sampled.
            var field = typeof(DesktopLabGame).GetField("vesselVisuals", BindingFlags.Instance | BindingFlags.NonPublic);
            var visuals = (IDictionary)field.GetValue(game);
            var ticks = new Action<float, bool, bool>[visuals.Count];
            var index = 0;
            foreach (var visual in visuals.Values)
            {
                var method = visual.GetType().GetMethod("Tick");
                ticks[index++] = (Action<float, bool, bool>)Delegate.CreateDelegate(typeof(Action<float, bool, bool>), visual, method);
            }
            foreach (var tick in ticks) tick(.001f, false, true);
            var before = GC.GetAllocatedBytesForCurrentThread();
            foreach (var tick in ticks)
                for (var sample = 0; sample < 48; sample++) tick(.001f, false, true);
            var allocated = GC.GetAllocatedBytesForCurrentThread() - before;
            Require(allocated == 0L, "sampled vessel visual ticks allocate " + allocated + " GC bytes");
        }

        [Serializable]
        private sealed class OverdrawCase
        {
            public string view;
            public int maxLayers;
            public float meanLayers, coveredFraction;
        }

        [Serializable]
        private sealed class OverdrawReport
        {
            public string method = "Unity replacement shader, 1920x1080 scene without HUD or post. Opaque and cutout depth first, transparent coverage with 0.025 mask, composited gas counted once above 0.025 opacity.";
            public int width = 1920, height = 1080, maxLayers;
            public string maxView;
            public OverdrawCase[] views;
        }

        private static OverdrawCase MeasureOverdraw(DesktopLabGame game, string view)
        {
            const int width = 1920, height = 1080;
            var camera = game.Player.ViewCamera;
            var originalTarget = camera.targetTexture;
            var originalActive = RenderTexture.active;
            var mask = camera.cullingMask;
            var clear = camera.clearFlags;
            var background = camera.backgroundColor;
            var post = camera.GetComponent<LabPostProcessing>();
            var postWasEnabled = post != null && post.enabled;
            var target = RenderTexture.GetTemporary(width, height, 24, RenderTextureFormat.ARGBFloat, RenderTextureReadWrite.Linear);
            var pixels = new Texture2D(width, height, TextureFormat.RGBAFloat, false, true);
            try
            {
                if (post != null) post.enabled = false;
                camera.targetTexture = target;
                camera.cullingMask = mask & ~(1 << 5);
                camera.clearFlags = CameraClearFlags.SolidColor;
                camera.backgroundColor = Color.clear;
                camera.RenderWithShader(AssetDatabase.LoadAssetAtPath<Shader>(
                    "Assets/ChemistryLab/Editor/ReviewOverdraw.shader"), "RenderType");
                RenderTexture.active = target;
                pixels.ReadPixels(new Rect(0, 0, width, height), 0, 0);
                pixels.Apply();
                var report = new OverdrawCase { view = view };
                var colours = pixels.GetPixels();
                var sum = 0f;
                var covered = 0;
                foreach (var pixel in colours)
                {
                    sum += pixel.r;
                    if (pixel.r > .5f) covered++;
                    report.maxLayers = Mathf.Max(report.maxLayers, Mathf.RoundToInt(pixel.r));
                }
                report.meanLayers = sum / colours.Length;
                report.coveredFraction = (float)covered / colours.Length;
                Require(covered > 0, "overdraw coverage recorded for " + view);
                return report;
            }
            finally
            {
                camera.targetTexture = originalTarget;
                RenderTexture.active = originalActive;
                camera.cullingMask = mask;
                camera.clearFlags = clear;
                camera.backgroundColor = background;
                if (post != null) post.enabled = postWasEnabled;
                UnityEngine.Object.Destroy(pixels);
                RenderTexture.ReleaseTemporary(target);
            }
        }

        private static void WriteOverdraw(string output, List<OverdrawCase> views)
        {
            var report = new OverdrawReport { views = views.ToArray() };
            foreach (var view in views)
                if (view.maxLayers > report.maxLayers) { report.maxLayers = view.maxLayers; report.maxView = view.view; }
            File.WriteAllText(Path.Combine(output, "overdraw.json"), JsonUtility.ToJson(report, true));
            Require(report.maxLayers <= 4, "maximum transparent overdraw is " + report.maxLayers + " layers");
        }

        private static void Load(DesktopLabGame game, LabStation station, params string[] chemicals)
        {
            foreach (var chemical in chemicals)
            {
                game.SelectChemical(chemical);
                game.ToggleSampleOnPreparationSurface(station);
                game.AddSelectedToVessel(station);
            }
        }

        private static void Require(bool result,string message)
        {
            if(!result) throw new InvalidOperationException("VISUAL_REVIEW_ASSERT_FAIL "+message);
            Debug.Log("VISUAL_REVIEW_ASSERT_PASS "+message);
        }

        private static void View(Camera camera, Vector3 position, Vector3 target, float fov)
        {
            camera.transform.position = position;
            camera.transform.LookAt(target);
            camera.fieldOfView = fov;
        }

        private static void Save(DesktopLabGame game, string output, string name, int width = 1920, int height = 1080,
            bool includeHud = true, Action afterLayout = null, Action<Texture2D> record = null)
        {
            var camera = game.Player.ViewCamera;
            var canvases = includeHud ? game.Hud.GetComponentsInChildren<Canvas>(true) : Array.Empty<Canvas>();
            var modes = new RenderMode[canvases.Length];
            var cameras = new Camera[canvases.Length];
            var distances = new float[canvases.Length];
            var hdrFormat = SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.DefaultHDR)
                ? RenderTextureFormat.DefaultHDR
                : RenderTextureFormat.ARGBHalf;
            var hdrTarget = RenderTexture.GetTemporary(width, height, 24, hdrFormat, RenderTextureReadWrite.Linear,
                Mathf.Max(1, QualitySettings.antiAliasing));
            var srgbTarget = RenderTexture.GetTemporary(width, height, 24, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
            var previousTarget = camera.targetTexture;
            var previousActive = RenderTexture.active;
            var previousMask = camera.cullingMask;
            var previousClear = camera.clearFlags;
            var post = camera.GetComponent<LabPostProcessing>();
            var postWasEnabled = post != null && post.enabled;
            var pixels = new Texture2D(width, height, record == null ? TextureFormat.RGB24 : TextureFormat.RGBA32, false);
            try
            {
                for (var i = 0; i < canvases.Length; i++)
                {
                    modes[i] = canvases[i].renderMode;
                    cameras[i] = canvases[i].worldCamera;
                    distances[i] = canvases[i].planeDistance;
                    if (modes[i] != RenderMode.ScreenSpaceOverlay) continue;
                    canvases[i].renderMode = RenderMode.ScreenSpaceCamera;
                    canvases[i].worldCamera = camera;
                    canvases[i].planeDistance = Mathf.Max(camera.nearClipPlane + 0.02f, 0.1f);
                }
                // Pass 1: Render 3D scene with HDR + LabPostProcessing (SSAO, Bloom, ACES) without UI
                camera.targetTexture = hdrTarget;
                camera.cullingMask = previousMask & ~(1 << 5);
                camera.clearFlags = previousClear;
                if (post != null) post.enabled = postWasEnabled;
                camera.Render();
                Graphics.Blit(hdrTarget, srgbTarget);

                // Pass 2: Composite crisp HUD overlay on top (matches real ScreenSpaceOverlay gameplay)
                if (includeHud)
                {
                    camera.targetTexture = srgbTarget;
                    camera.cullingMask = 1 << 5;
                    camera.clearFlags = CameraClearFlags.Depth;
                    if (post != null) post.enabled = false;
                    Canvas.ForceUpdateCanvases();
                    game.Hud.PositionGuideMarker(camera);
                    // Refresh cached glyphs at the capture scale, which can differ from the Game view.
                    foreach (var label in game.Hud.GetComponentsInChildren<UnityEngine.UI.Text>())
                        label.SetVerticesDirty();
                    Canvas.ForceUpdateCanvases();
                    afterLayout?.Invoke();
                    camera.Render();
                }

                RenderTexture.active = srgbTarget;
                pixels.ReadPixels(new Rect(0f, 0f, width, height), 0, 0);
                pixels.Apply();
                record?.Invoke(pixels);
                if (name == null) return;
                File.WriteAllBytes(Path.Combine(output, name + ".png"), pixels.EncodeToPNG());
                Debug.Log("VISUAL_REVIEW_CAPTURE " + name + " draws=" + UnityStats.drawCalls
                    + " triangles=" + UnityStats.triangles);
            }
            finally
            {
                camera.targetTexture = previousTarget;
                camera.cullingMask = previousMask;
                camera.clearFlags = previousClear;
                if (post != null) post.enabled = postWasEnabled;
                RenderTexture.active = previousActive;
                for (var i = 0; i < canvases.Length; i++)
                {
                    canvases[i].renderMode = modes[i];
                    canvases[i].worldCamera = cameras[i];
                    canvases[i].planeDistance = distances[i];
                }
                UnityEngine.Object.Destroy(pixels);
                RenderTexture.ReleaseTemporary(srgbTarget);
                RenderTexture.ReleaseTemporary(hdrTarget);
            }
        }
    }
}
