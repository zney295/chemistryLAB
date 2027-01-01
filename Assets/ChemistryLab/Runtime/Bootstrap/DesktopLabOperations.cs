using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    public sealed partial class DesktopLabGame
    {
        private static readonly LabStation[] ReactionStations = { LabStation.Workbench, LabStation.FumeHood };
        private readonly Dictionary<LabStation, VesselAccidentVisual> accidentVisuals =
            new Dictionary<LabStation, VesselAccidentVisual>();
        private readonly LabWarningStage[] displayedWarnings = new LabWarningStage[2];
        private readonly CatastropheTrigger[] displayedCauses = new CatastropheTrigger[2];
        private LabProfileStore labProfile;
        private LabEconomySystem economy;
        private LabProgressionSystem progression;
        private LabCatastropheSystem catastrophes;
        private LabDeskDocuments deskDocuments;
        private LabBuilderVisuals builderVisuals;
        private int lastKnownCampaignIndex;

        public LabEconomySystem Economy => economy;
        public LabProgressionSystem Progression => progression;
        public LabCatastropheSystem Catastrophes => catastrophes;
        public IReadOnlyList<SynthesizedBatch> ProductBatches => synthesizedInventory.Batches;
        internal OrganicLabAccess OrganicLab { get; private set; }

        private void InitialiseLabOperations()
        {
            var reviewMethod = GetCommandLineValue("-executeMethod");
            var isolated = HasCommandLineFlag("-smokeTest") || HasCommandLineFlag("-profileLab") || HasCommandLineFlag("-captureTest")
                || string.Equals(reviewMethod, "ChemistryLab.Desktop.Editor.LabVisualReview.Capture", StringComparison.Ordinal);
            labProfile = new LabProfileStore(isolated ? null : Path.Combine(Application.persistentDataPath, "lab-progression.json"));
            OrganicLab = new OrganicLabAccess(labProfile);
            RuntimeChemicalRegistry.ClearRuntime();
            synthesizedInventory = new SynthesizedInventory(labProfile);
            synthesizedInventory.RestoreProfile(isolated ? null : Path.Combine(Application.persistentDataPath, "chemistry-inventory.json"));
            labSafety = new LabSafetySystem(labProfile.Data);
            economy = new LabEconomySystem(labProfile, labSafety, synthesizedInventory);
            progression = new LabProgressionSystem(labProfile, labSafety, economy, synthesizedInventory);
            catastrophes = new LabCatastropheSystem(labProfile.Data);
            lastKnownCampaignIndex = progression.CampaignIndex;
            SyncModuleBonuses();
            labProfile.Save();
        }

        private void BuildLabModules()
        {
            builderVisuals?.Dispose();
            builderVisuals = new LabBuilderVisuals(worldRoot, this);
            builderVisuals.SyncFromEconomy(economy, false);
        }

        private void SyncModuleBonuses()
        {
            if (economy == null) return;
            if (progression != null)
                progression.ExperienceMultiplier = economy.HasModule(LabModuleId.AnalyticalMonitor) ? 1.10f : 1f;
            if (catastrophes != null)
            {
                catastrophes.WarningBonusSeconds = economy.HasModule(LabModuleId.SafetyAlarmBeacon) ? 1.2f : 0f;
                catastrophes.ExtractionSpeedMultiplier = economy.HasModule(LabModuleId.AutoFumeScrubber) ? 1.25f : 1f;
                catastrophes.ThermalBuildMultiplier = economy.HasModule(LabModuleId.PrecisionHotplate) ? 0.80f : 1f;
            }
        }

        public bool BuildLabModule(LabModuleId id)
        {
            if (economy == null || !economy.BuildModule(id))
            {
                return false;
            }

            SyncModuleBonuses();
            builderVisuals?.SyncFromEconomy(economy, true);
            audioSystem?.PlayBuildModule();
            hud?.RefreshLobbySummary();
            return true;
        }

        public void HealAtMedStation()
        {
            if (labSafety == null) return;
            if (!labSafety.TryHealAtMedStation(out var cost, out var restored))
            {
                var msg = labSafety.Health >= 99.5f
                    ? LabLocalization.Text("Sức khỏe đã đầy (100/100).", "Health is already full (100/100).")
                    : LabLocalization.Text("Không đủ 40 tín dụng để hồi phục.", "Need 40 credits to recover at the med station.");
                hud?.ShowTransient(msg, labSafety.Health < 99.5f);
                audioSystem?.PlayError();
                return;
            }

            SaveOperations();
            audioSystem?.PlayHeal();
            hud?.SetSafetySystem(labSafety);
            hud?.ShowTransient(cost == 0
                ? LabLocalization.Text("Cứu trợ khẩn miễn phí · +", "Free emergency aid · +")
                    + Mathf.RoundToInt(restored) + " HP (100/100)."
                : LabLocalization.Text("Đã hồi phục · +", "Recovered · +")
                    + Mathf.RoundToInt(restored) + " HP (−" + cost + LabLocalization.Text(" tín dụng).", " credits)."));
        }

        public void OpenOperationsFromLobby(LabOperationsPage page)
        {
            hud.HideMenus();
            ToggleInspector(false);
            hud.ShowOperationsFromLobby(page);
            player.SetPausedFromUi(true);
            if (page == LabOperationsPage.OrganicLab && OrganicLab.IsOpen) audioSystem?.PlayOrganicOpen();
            else audioSystem?.PlayUiClick();
            if (GrantRecoveryIfNeeded()) RefreshGuidance();
        }

        public void OpenOperations(LabOperationsPage page)
        {
            if (hud.OperationsVisible && hud.OperationsPage == page) { CloseOperations(); return; }
            var preserveLobby = hud.OperationsVisible && hud.OperationsOpenedFromLobby;
            hud.HideMenus();
            ToggleInspector(false);
            if (preserveLobby) hud.ShowOperationsFromLobby(page);
            else hud.ShowOperations(page);
            player.SetPausedFromUi(true);
            if (page == LabOperationsPage.OrganicLab && OrganicLab.IsOpen) audioSystem?.PlayOrganicOpen();
            else audioSystem?.PlayUiClick();
            if (GrantRecoveryIfNeeded()) RefreshGuidance();
        }

        public void CloseOperations()
        {
            var returnToLobby = hud.OperationsOpenedFromLobby;
            hud.HideOperations();
            if (returnToLobby)
            {
                hud.ShowMainMenu();
                player.SetPausedFromUi(true);
            }
            else
            {
                player.SetPausedFromUi(false);
            }
            audioSystem?.PlayUiClick();
        }

        public void TakeSupplySample(string id)
        {
            if (economy.StockFor(id) < 1d) return;
            var wasLobby = hud.OperationsOpenedFromLobby;
            hud.ClearLobbyReturn();
            CloseOperations();
            if (wasLobby)
            {
                ResumeFromUi();
            }
            SelectChemical(id);
            if (economy.StockFor(id) < SelectedAmountGrams)
                AdjustSelectedAmount((float)economy.StockFor(id) - SelectedAmountGrams);
        }

        internal void TakeOrganicSample(string id)
        {
            if (!OrganicLab.IsOpen || OrganicLabChemistry.GetSample(id) == null) return;
            var wasLobby = hud.OperationsOpenedFromLobby;
            hud.ClearLobbyReturn();
            CloseOperations();
            if (wasLobby)
            {
                ResumeFromUi();
            }
            SelectChemical(id);
        }

        internal void OperationsChanged(bool success, string message)
        {
            if (success)
            {
                if (!string.IsNullOrEmpty(selectedBatchId) && synthesizedInventory.Find(selectedBatchId) == null) ClearSelectedChemical();
                if (hud.OperationsVisible && hud.OperationsPage == LabOperationsPage.Store) audioSystem?.PlayShopBuy();
                else if (hud.OperationsVisible && hud.OperationsPage == LabOperationsPage.OrganicLab && OrganicLab.IsOpen) audioSystem?.PlayOrganicOpen();
                else audioSystem?.PlayUiClick();
                // Refresh once, after all balance and stock changes. Failed actions must
                // leave input fields, typed amounts and keyboard focus intact.
                if (GrantRecoveryIfNeeded(out var recovery)) message += "  ·  " + recovery;
                RefreshGuidance();
                hud.SetSafetySystem(labSafety);
            }
            else audioSystem?.PlayError();
            if (success && labProfile.SavePending)
            {
                labProfile.Save();
                if (labProfile.SavePending)
                {
                    message += LabLocalization.Text(" (Chưa lưu được hồ sơ, sẽ thử lại.)", " (Profile save pending, will retry.)");
                }
            }
            hud.SetOperationsNotice(message, !success);
        }

        private void SaveOperations()
        {
            guideDirty = true;
            if (!GrantRecoveryIfNeeded() && !labProfile.Save() && hud != null)
                hud.ShowTransient(LabLocalization.Text("Chưa lưu được hồ sơ, sẽ thử lại.",
                    "Profile save failed. The lab will retry."), true);
            hud?.SetSafetySystem(labSafety);
        }

        private bool GrantRecoveryIfNeeded()
        {
            if (!GrantRecoveryIfNeeded(out var message)) return false;
            hud?.ShowTransient(message);
            if (hud != null && hud.OperationsVisible) hud.SetOperationsNotice(message, false);
            return true;
        }

        private bool GrantRecoveryIfNeeded(out string message)
        {
            message = null;
            var task = progression?.PinnedObjective;
            if (!economy.TryRecovery(task, out var credits)) return false;
            guideDirty = true;
            message = LabLocalization.Text("Viện trợ cho mục tiêu ghim", "Pinned objective aid")
                + " · " + task.Formula + (credits > 0 ? " · +" + credits : "");
            return true;
        }

        private void BuildAccidentVisuals()
        {
            foreach (var station in ReactionStations)
            {
                var visual = new VesselAccidentVisual(vesselVisuals[station].Root);
                accidentVisuals.Add(station, visual);
                if (catastrophes.Broken(station)) visual.RestoreDamage();
            }
        }

        private void AssessStationRisk(LabStation station, ReactionOutcome outcome, List<VesselAddition> additions,
            ReactionEnvironment environment)
        {
            var classes = ChemicalHazardFlags.None;
            foreach (var addition in additions)
            {
                var substance = RuntimeChemicalRegistry.GetChemical(addition.ChemicalId);
                if (substance == null) continue;
                if (CompoundGenerationMatrix.TryFindNormalised(substance.Formula, out var matrix)) classes |= matrix.Hazards;
                if (substance.Hazards.IndexOf("oxi hóa", StringComparison.OrdinalIgnoreCase) >= 0) classes |= ChemicalHazardFlags.Oxidizer;
                if (substance.Hazards.IndexOf("phản ứng với nước", StringComparison.OrdinalIgnoreCase) >= 0) classes |= ChemicalHazardFlags.WaterReactive;
            }
            var hotBand = Mathf.InverseLerp(BaselineTemperatureC, ReactionEnvironment.MaximumTemperatureC,
                Mathf.Max(environment.TemperatureC, outcome.TemperatureC));
            var kineticBand = Mathf.Clamp01(outcome.RateMultiplier / 5f);
            var incompatible = additions.Count > 1 && (classes & (ChemicalHazardFlags.Oxidizer | ChemicalHazardFlags.WaterReactive))
                == (ChemicalHazardFlags.Oxidizer | ChemicalHazardFlags.WaterReactive);
            var heatBurst = outcome.Status == ReactionStatus.Reaction &&
                (outcome.Effect == ReactionEffect.Heat || outcome.Reaction.TemperatureDelta > 10f);
            catastrophes.Observe(station, new LabRiskInput(hotBand, kineticBand, incompatible, heatBurst));
        }

        public void OperateThermalAppliance(LabStation station)
        {
            if (!EnsureCanOperateVesselStation(station, "gia nhiệt")) return;
            if (!catastrophes.Broken(station)) catastrophes.RequestApplianceHeat(station);
            AdjustVesselTemperature(station, 25f);
        }

        private bool TryCoolPendingStation(LabStation station, float deltaC)
        {
            var stage = catastrophes.Stage(station);
            if (stage != LabWarningStage.Warning && stage != LabWarningStage.Critical
                || !EnsureCanOperateVesselStation(station, "làm nguội")) return false;
            catastrophes.StopApplianceHeat(station, -deltaC / (ReactionEnvironment.MaximumTemperatureC - BaselineTemperatureC));
            hud.ShowTransient(LabLocalization.Text("Đã ngắt gia nhiệt trạm.", "Station heating stopped."));
            return true;
        }

        private void TickLabOperations(float dt, bool reduced)
        {
            var anyActiveWarning = false;
            var anyCritical = false;
            for (var i = 0; i < ReactionStations.Length; i++)
            {
                var station = ReactionStations[i];
                var extraction = station == LabStation.FumeHood && labSafety.FumeHoodFanOn;
                var trigger = catastrophes.Tick(station, dt, extraction);
                if (trigger != CatastropheTrigger.None) ApplyCatastrophe(station, trigger, reduced);
                var visual = accidentVisuals[station];
                var stage = catastrophes.Stage(station);
                var cause = catastrophes.Cause(station);
                visual.Tick(dt, stage, reduced, extraction);
                if (stage == LabWarningStage.Warning || stage == LabWarningStage.Critical)
                {
                    vesselVisuals[station].ApplySafetyAgitation(stage, reduced);
                    anyActiveWarning = true;
                    if (stage == LabWarningStage.Critical) anyCritical = true;
                }
                if (stage != displayedWarnings[i] || cause != displayedCauses[i])
                {
                    if (stage == LabWarningStage.Clear) vesselVisuals[station].ApplySafetyAgitation(stage, reduced);
                    displayedWarnings[i] = stage;
                    guideDirty = true;
                    displayedCauses[i] = cause;
                    if (stage == LabWarningStage.Warning || stage == LabWarningStage.Critical)
                    {
                        audioSystem.PlayInstabilityWarning(vesselVisuals[station].Root.position, stage == LabWarningStage.Critical);
                        SkipReactionCamera();
                    }
                    hud.SetStationWarning(station, stage, cause);
                }
            }
            if (anyActiveWarning) audioSystem?.PlayWarningTick(anyCritical);
            builderVisuals?.SetAlarmBeaconState(catastrophes.Stage(LabStation.Workbench),
                catastrophes.Stage(LabStation.FumeHood), reduced, Time.time);
            hud.SetStationWarningProgress(
                catastrophes.Stage(LabStation.Workbench), catastrophes.WarningProgress(LabStation.Workbench), catastrophes.WarningSecondsRemaining(LabStation.Workbench),
                catastrophes.Stage(LabStation.FumeHood), catastrophes.WarningProgress(LabStation.FumeHood), catastrophes.WarningSecondsRemaining(LabStation.FumeHood));
            hud.TickStationWarning(reduced, Time.time);
        }

        private void ApplyCatastrophe(LabStation station, CatastropheTrigger trigger, bool reduced)
        {
            var incident = labSafety.ApplyCatastrophe(station, trigger, economy.Owns(LabUpgrade.HoodShield));
            var additions = vesselAdditions[station];
            additions.Clear();
            GetVesselLifecycle(station).Reset();
            vesselEnvironments[station].Reset(BaselineTemperatureC, .100d);
            UpdateVesselVisual(station, additions, null);
            currentVesselStation = station;
            SkipReactionCamera();
            RefreshOutcome(station);
            var visual = accidentVisuals[station];
            visual.Play(reduced);
            audioSystem.PlayLabExplosion(vesselVisuals[station].Root.position);
            if (!reduced) player.AddAccidentTrauma(station == LabStation.FumeHood ? .66f : .92f);
            if (incident.EmergencyEvacuation)
            {
                player.transform.position = new Vector3(0f, .02f, 5.2f);
                player.ClearAccidentTrauma();
            }
            SaveOperations();
            hud.ShowTransient(incident.Title + " · " + incident.Message + " " + LabLocalization.Text("Xem nhật ký trong Tab.",
                "See the safety log in Tab."), true);
        }

        public bool RepairStation(LabStation station)
        {
            if (!catastrophes.TryRepair(station)) return false;
            accidentVisuals[station].Repair();
            hud.SetStationWarning(station, LabWarningStage.Clear, CatastropheTrigger.None);
            SaveOperations();
            return true;
        }

#if UNITY_EDITOR
        public void ObserveReviewInstability(LabStation station)
        {
            catastrophes.Observe(station, new LabRiskInput(.99f, .99f, true, false));
        }
#endif
    }
}
