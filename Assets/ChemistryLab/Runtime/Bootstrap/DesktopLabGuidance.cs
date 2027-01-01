using System;
using System.Collections.Generic;
using UnityEngine;
using static ChemistryLab.Desktop.LabLocalization;

namespace ChemistryLab.Desktop
{
    public sealed partial class DesktopLabGame
    {
        private const string GuidePreference = "chemistryLab.desktop.missionGuide";
        private readonly Dictionary<string, Collider> guideBottles = new Dictionary<string, Collider>();
        private Collider guideSink;
        private Transform guideFan;
        private bool guideDirty = true;
        public bool MissionGuideEnabled { get; private set; }

        public void SetMissionGuide(bool enabled, bool persist = true)
        {
            MissionGuideEnabled = enabled;
            guideDirty = true;
            if (!persist) return;
            PlayerPrefs.SetInt(GuidePreference, enabled ? 1 : 0);
            PlayerPrefs.Save();
            audioSystem.PlayUiClick();
        }

        private void LateUpdate()
        {
            if (IsLoading || hud == null || player == null) return;
            if (guideDirty)
            {
                guideDirty = false;
                RefreshMissionGuide();
            }
            hud.PositionGuideMarker(player.ViewCamera);
        }

        // Only inspect committed state and the actual station contents. Never evaluate a
        // reaction or move a sample to predict what a player should do next.
        private void RefreshMissionGuide()
        {
            var task = progression.PinnedObjective;
            var campaign = task != null && ReferenceEquals(task, progression.Current);
            var station = task?.RequiresHood == true ? LabStation.FumeHood : LabStation.Workbench;
            var heading = campaign
                ? Text("Chiến dịch ", "Campaign ") + (progression.CampaignIndex + 1) + "/" + progression.CampaignLength
                : Text("Đã ghim", "Pinned");
            var title = task == null ? MissionTitle() : task.Name == task.Formula
                ? task.Formula : task.Name + " · " + task.Formula;
            hud.SetMission(title, heading + " · " + ZoneLabel(station), false);
            hud.ClearGuideInputs();

            if (catastrophes.Broken(currentVesselStation) || GetVesselLifecycle(currentVesselStation).RequiresCleanup)
                station = currentVesselStation;
            if (catastrophes.Broken(station))
            {
                hud.SetGuidePhase(3);
                GuideToSink(Text("Thay bình hỏng ở bồn rửa", "Replace the broken vessel at the sink"));
                return;
            }
            if (task != null && !task.Observe && !task.RetainBatch && (campaign || progression.PinnedOffer != null))
            {
                foreach (var batch in synthesizedInventory.Batches)
                    if (progression.Qualifies(task, batch))
                    {
                        hud.SetGuidePhase(3);
                        hud.SetGuideStep("Tab", Text("Nộp lô ", "Deliver batch ") + batch.Formula);
                        return;
                    }
            }

            // Observations can advance the campaign before the previous product is collected.
            var lifecycle = GetVesselLifecycle(station);
            var vessel = GetVesselPosition(station) + Vector3.up * .12f;
            var vesselName = Text("Bình phản ứng", "Vessel");
            if (catastrophes.Stage(station) != LabWarningStage.Clear)
            {
                hud.SetGuidePhase(-1);
                hud.SetGuideStep("Tab", Text("Kiểm tra cảnh báo của trạm", "Check the station warning"));
                return;
            }
            if (lifecycle.RequiresCleanup)
            {
                hud.SetGuidePhase(3);
                var result = lifecycle.CommittedOutcome;
                var product = result.Reaction?.ProductFormula;
                hud.SetMission(result.Equation, Text("Kết quả", "Result") + " · " + ZoneLabel(station), true);
                if (!lifecycle.CanCollect || (result.Effect == ReactionEffect.Gas && station != LabStation.FumeHood))
                    GuideToSink(Text("Dọn bình tại bồn rửa", "Clear the vessel at the sink"));
                else if (synthesizedInventory.Count >= economy.Capacity)
                    hud.SetGuideStep("B", Text("Kho đầy · Giải phóng chỗ cho lô mới", "Storage full · Free a batch slot"));
                else if (result.Effect != ReactionEffect.Gas || !GuideExtraction())
                {
                    if (station != currentVesselStation && selectedChemical != null)
                        hud.SetGuideStep("Backspace", Text("Cất mẫu đang cầm · Hoặc nhắm chai khác nhấn E / X cất", "Put away the held sample · Or aim another bottle & press E / X"));
                    else hud.SetGuideStep(station == currentVesselStation ? "C" : "E",
                        Text("Đến bình để thu ", "Approach the vessel to collect ") + product, vessel, vesselName);
                }
                return;
            }

            if (task == null || (!campaign && progression.PinnedOffer == null))
            {
                hud.SetGuidePhase(-1);
                hud.SetGuideStep("Tab", Text("Chọn hợp đồng nghiên cứu", "Choose a research contract"));
                return;
            }
            if (task.RequiresPpe && !labSafety.RespiratorEquipped)
            {
                hud.SetGuidePhase(2);
                hud.SetGuideStep("F6", labSafety.RespiratorOwned ? Text("Đeo mặt nạ", "Equip respirator")
                    : Text("Mua và đeo mặt nạ", "Buy and equip respirator"));
                return;
            }
            if (task.RequiresHood && GuideExtraction(2)) return;
            if (task.MinDepth > 1)
            {
                hud.SetGuidePhase(-1);
                hud.SetGuideStep("Tab", Text("Xem chuỗi tổng hợp từ ", "View synthesis chain from ") + task.AncestorFormula);
                return;
            }

            GuideSamples(task, station, vessel, vesselName);
        }

        private void GuideSamples(ResearchObjective task, LabStation station, Vector3 vessel, string vesselName)
        {
            var additions = vesselAdditions[station];
            stagedSamples.TryGetValue(station, out var staged);
            var tray = stagedSampleVisualRoots[station].parent.GetComponent<BoxCollider>();
            var trayName = Text("Khay đặt mẫu", "Sample tray");
            string missing = null;
            var heldNeeded = false;
            var trayNeeded = false;
            var loaded = 0;
            foreach (var input in task.Inputs)
            {
                // The recovery bundle for the chain includes supplies for later objectives.
                if (task.RetainBatch && input.ChemicalId == "sulfuric-acid") continue;
                var id = input.ChemicalId;
                var present = additions.Exists(a => a.ChemicalId == id);
                hud.AddGuideInput(RuntimeChemicalRegistry.GetChemical(id)?.Formula ?? id, present);
                if (present) { loaded++; continue; }
                missing ??= id;
                heldNeeded |= selectedChemical?.Id == id;
                trayNeeded |= staged?.ChemicalId == id;
            }
            if (additions.Count > loaded)
            {
                hud.SetGuidePhase(2);
                hud.SetGuideStep("V", Text("Bình có mẫu khác · Kiểm tra thành phần", "Extra sample · Check vessel contents"));
            }
            else if (selectedChemical != null && (staged != null || !heldNeeded))
            {
                hud.SetGuidePhase(staged != null ? 1 : 0);
                hud.SetGuideStep("Backspace", Text("Cất mẫu đang cầm · Hoặc nhắm chai khác nhấn E / X cất", "Put away held sample · Or aim another bottle & press E / X"));
            }
            else if (staged != null)
            {
                var shortStock = string.IsNullOrEmpty(staged.BatchId)
                    ? economy.StockFor(staged.ChemicalId) + .000001 < staged.Grams
                    : synthesizedInventory.Find(staged.BatchId) == null;
                if (!trayNeeded || shortStock)
                {
                    hud.SetGuidePhase(1);
                    hud.SetGuideStep("E", shortStock ? Text("Lấy lại mẫu · Kiểm tra kho (B)", "Retrieve sample · Check stock (B)")
                        : Text("Lấy mẫu khác ra khỏi khay", "Retrieve the other sample"), tray.bounds.center, trayName, tray);
                }
                else
                {
                    hud.SetGuidePhase(2);
                    hud.SetGuideStep("E", Text("Nạp ", "Load ") + GetStagedSampleLabel(station), vessel, vesselName);
                }
            }
            else if (heldNeeded)
            {
                if (selectedBatchId == null && economy.StockFor(selectedChemical.Id) + .000001 < selectedAmountGrams)
                {
                    hud.SetGuidePhase(0);
                    hud.SetGuideStep("B", Text("Thiếu mẫu · Mua thêm hoặc giảm bằng [", "Low stock · Buy more or reduce with ["));
                }
                else
                {
                    hud.SetGuidePhase(1);
                    hud.SetGuideStep("E", Text("Đặt lên khay · ", "Place on tray · ") + selectedChemical.Formula,
                        tray.bounds.center, trayName, tray);
                }
            }
            else if (missing != null)
            {
                hud.SetGuidePhase(0);
                var formula = RuntimeChemicalRegistry.GetChemical(missing)?.Formula ?? missing;
                if (economy.StockFor(missing) < 1 || !guideBottles.TryGetValue(missing, out var bottle))
                    hud.SetGuideStep("B", Text("Kiểm tra kho · ", "Check supplies · ") + formula);
                else
                {
                    var slot = Array.IndexOf(QuickChemicalIds, missing);
                    hud.SetGuideStep("E", Text("Lấy ", "Pick up ") + formula
                        + (slot >= 0 ? Text("  ·  Hoặc phím ", "  ·  Or press ") + (slot + 1) : ""), bottle.bounds.center, formula);
                }
            }
            else
            {
                hud.SetGuidePhase(2);
                hud.SetGuideStep("V", Text("Kiểm tra điều kiện trong bình", "Check vessel conditions"), vessel, vesselName);
            }
        }

        private bool GuideExtraction(int phase = 3)
        {
            if (!labSafety.FumeHoodFanOn)
            {
                hud.SetGuidePhase(phase);
                hud.SetGuideStep("F", Text("Bật quạt tủ hút", "Switch on the hood fan"), guideFan.position, Text("Quạt", "Fan"));
            }
            else if (!labSafety.GasTrapConnected)
            {
                hud.SetGuidePhase(phase);
                hud.SetGuideStep("F7", Text("Nối hệ rửa khí", "Connect the gas trap"),
                    gasTrapStation.transform.position + Vector3.up * .2f, Text("Hệ rửa khí", "Gas trap"));
            }
            else return false;
            return true;
        }

        private void GuideToSink(string action)
        {
            hud.SetGuideStep("E", action, guideSink.bounds.center, Text("Bồn rửa", "Sink"));
        }
    }
}
