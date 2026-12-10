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
            labProfile.Save();
        }

        public void OpenOperations(LabOperationsPage page)
        {
            if (hud.OperationsVisible && hud.OperationsPage == page) { CloseOperations(); return; }
            hud.HideMenus();
            ToggleInspector(false);
            hud.ShowOperations(page);
            player.SetPausedFromUi(true);
            audioSystem.PlayUiClick();
            GrantRecoveryIfNeeded();
        }

        public void CloseOperations()
        {
            hud.HideOperations();
            player.SetPausedFromUi(false);
            audioSystem.PlayUiClick();
        }

        public void TakeSupplySample(string id)
        {
            if (economy.StockFor(id) < 1d) return;
            CloseOperations();
            SelectChemical(id);
            if (economy.StockFor(id) < SelectedAmountGrams)
                AdjustSelectedAmount((float)economy.StockFor(id) - SelectedAmountGrams);
        }

        internal void TakeOrganicSample(string id)
        {
            if (!OrganicLab.IsOpen || OrganicLabChemistry.GetSample(id) == null) return;
            CloseOperations();
            SelectChemical(id);
        }

        internal void OperationsChanged(bool success, string message)
        {
            if (!string.IsNullOrEmpty(selectedBatchId) && synthesizedInventory.Find(selectedBatchId) == null) ClearSelectedChemical();
            RefreshGuidance();
            hud.SetSafetySystem(labSafety);
            if (success) audioSystem.PlayUiClick();
            else audioSystem.PlayError();
            hud.SetOperationsNotice(message, !success);
            if (success) GrantRecoveryIfNeeded();
        }

        private void SaveOperations()
        {
            if (!GrantRecoveryIfNeeded() && !labProfile.Save() && hud != null)
                hud.ShowTransient(LabLocalization.Text("Chưa lưu được hồ sơ, sẽ thử lại.",
                    "Profile save failed. The lab will retry."), true);
            hud?.SetSafetySystem(labSafety);
        }

        private bool GrantRecoveryIfNeeded()
        {
            var task = progression?.PinnedObjective;
            if (!economy.TryRecovery(task, out var credits)) return false;
            var message = LabLocalization.Text("Viện trợ nguyên liệu hoặc bảo hộ cho mục tiêu ghim",
                    "Recovery supplies or protective equipment for the pinned objective")
                + " · " + task.Formula + (credits > 0 ? " · +" + credits : "");
            hud?.ShowTransient(message);
            if (hud != null && hud.OperationsVisible) hud.SetOperationsNotice(message, false);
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
                    vesselVisuals[station].ApplySafetyAgitation(stage, reduced);
                if (stage == displayedWarnings[i] && cause == displayedCauses[i]) continue;
                if (stage == LabWarningStage.Clear) vesselVisuals[station].ApplySafetyAgitation(stage, reduced);
                displayedWarnings[i] = stage;
                displayedCauses[i] = cause;
                if (stage == LabWarningStage.Warning || stage == LabWarningStage.Critical)
                {
                    audioSystem.PlayInstabilityWarning(vesselVisuals[station].Root.position, stage == LabWarningStage.Critical);
                    SkipReactionCamera();
                }
                hud.SetStationWarning(station, stage, cause);
            }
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
            labProfile.Save();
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
