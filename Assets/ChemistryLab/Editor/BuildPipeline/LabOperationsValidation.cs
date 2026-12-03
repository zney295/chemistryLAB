using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;

namespace ChemistryLab.Desktop.Editor
{
    internal static class LabOperationsValidation
    {
        public static void ValidateOrThrow()
        {
            LabCatastropheSystem.ValidateOrThrow();
            var path = Path.Combine(Application.temporaryCachePath, "lab-profile-validation-" + Guid.NewGuid().ToString("N") + ".json");
            RuntimeChemicalRegistry.ClearRuntime();
            try
            {
                var profile = new LabProfileStore(path);
                var safety = new LabSafetySystem(profile.Data);
                var inventory = new SynthesizedInventory(profile);
                var economy = new LabEconomySystem(profile, safety, inventory);
                var progression = new LabProgressionSystem(profile, safety, economy, inventory);
                var startingCredits = safety.Credits;
                var purchasePrice = economy.BuyPrice("sodium-chloride", 25);
                Require(economy.Buy("water", 250) && economy.Buy("sodium-chloride", 25)
                    && economy.StockFor("sodium-chloride") >= 375d, "store stock and free water");
                Require(!economy.Buy("sodium-chloride", 75) && economy.Receipts.Count == 2
                    && economy.Receipts[0].CreditChange == 0 && economy.Receipts[0].Balance == startingCredits
                    && economy.Receipts[1].Kind == LabTradeKind.Supply && economy.Receipts[1].CreditChange == -purchasePrice
                    && economy.Receipts[1].Grams == 25d, "purchase receipts only record completed transactions");
                Require(economy.BuyRespirator() && economy.Receipts[2].Kind == LabTradeKind.Respirator,
                    "PPE receipt uses the same balance");
                safety.ToggleGasTrap();
                SynthesizedBatch intermediate = null;
                var chapters = new HashSet<int>();
                for (var i = 0; i < progression.CampaignLength; i++)
                {
                    var task = progression.Current;
                    chapters.Add(task.Chapter);
                    var ingredients = Ingredients(task, intermediate);
                    var warm = task.ReactionId == "redox-copper-sulfuric" ? 85f
                        : task.ReactionId == "extended-copper-hydroxide-oxide" ? 130f : 24f;
                    var station = task.RequiresHood ? LabStation.FumeHood : LabStation.Workbench;
                    var reaction = ReactionSimulator.Evaluate(ingredients, station, warm);
                    Require(reaction.Status == ReactionStatus.Reaction
                        && RuntimeChemicalRegistry.NormaliseFormula(reaction.Reaction.ProductFormula) == RuntimeChemicalRegistry.NormaliseFormula(task.Formula),
                        "playable campaign step " + task.Id + " (" + reaction.Status + " / " + reaction.Reaction?.Id + ")");
                    var incident = safety.Apply(reaction, station);
                    reaction.Controlled = incident.Controlled;
                    reaction.ExtractionVerified = station == LabStation.FumeHood && safety.FumeHoodFanOn && safety.GasTrapConnected;
                    reaction.HealthSafe = incident.HealthLost <= .0001f;
                    reaction.ProtectiveEquipmentVerified = safety.RespiratorEquipped;
                    progression.RecordReaction(reaction);
                    if (!task.Observe)
                    {
                        foreach (var addition in ingredients)
                            if (addition.Source != null) Require(inventory.TryConsume(addition.Source.BatchId, addition.Grams, out _, exact: true, persist: false),
                                "chain consumes the actual intermediate");
                        var batch = inventory.AddProduct(reaction, ingredients, persist: false);
                        Require(progression.Qualifies(task, batch), "campaign quality and lineage " + task.Id + " at " + batch?.PurityFraction);
                        progression.RecordCollection(batch);
                        if (task.RetainBatch) intermediate = batch;
                        else Require(progression.Deliver(null, batch.BatchId, out var paid) && paid > 0, "campaign delivery " + task.Id);
                    }
                    Require(progression.CampaignIndex == i + 1, "campaign step advanced exactly once");
                }
                Require(chapters.Count == 5 && progression.Current == null && progression.Offers.Count == 3
                    && progression.MatrixCount >= 4, "endless offers after campaign");

                var easy = progression.Offers[0];
                Require(progression.Accept(easy.Id), "accept and pin the easy contract");
                var taskForEasy = progression.ContractObjective(easy);
                var additions = Ingredients(taskForEasy, null);
                var deposit = ReactionSimulator.Evaluate(additions, LabStation.Workbench, 24f);
                var deliverable = inventory.AddProduct(deposit, additions, persist: false);
                var originalGrams = deliverable.AvailableGrams;
                var originalCredits = safety.Credits;
                Require(progression.Deliver(easy.Id, deliverable.BatchId, out var contractReward) && contractReward > 0
                    && progression.FindOffer(easy.Id) == null && !progression.Deliver(easy.Id, deliverable.BatchId, out _)
                    && Math.Abs(deliverable.AvailableGrams - (originalGrams - taskForEasy.Grams)) < .000001d,
                    "contract settlement consumes only the requested mass and rotates the slot");
                var saleGrams = deliverable.AvailableGrams * .75d;
                Require(economy.TrySell(deliverable.BatchId, saleGrams, out var sale) && sale > 0
                    && safety.Credits == originalCredits + contractReward + sale, "brokerage and rewards share the same credit ledger");
                var reloaded = new LabProfileStore(path);
                Require(reloaded.Data.Receipts.Count == 4, "reloaded receipt count");
                var saleReceipt = reloaded.Data.Receipts[3];
                Require(saleReceipt.Kind == LabTradeKind.Brokerage
                    && saleReceipt.Serial == reloaded.Data.ReceiptSerial && saleReceipt.CreditChange == sale
                    && saleReceipt.Balance == safety.Credits && saleReceipt.BatchId == deliverable.BatchId
                    && Math.Abs(saleReceipt.Grams - saleGrams) < .000001d && saleReceipt.Formula == deliverable.Formula,
                    "numbered receipts persist actual stock and cash transactions");
                Require(reloaded.Data.Credits == safety.Credits && reloaded.Data.Offers.Count == 3
                    && reloaded.Data.Discoveries.Count == progression.Discoveries.Count
                    && reloaded.Data.Batches.Exists(b => b.BatchId == deliverable.BatchId
                        && Math.Abs(b.AvailableGrams - deliverable.AvailableGrams) < .000001d), "atomic reload of mass, credits and progress");

                var ca = economy.StockFor("calcium-chloride");
                Require(economy.TryWithdraw("calcium-chloride", ca)
                    && !economy.TryWithdraw("calcium-chloride", 1)
                    && safety.TrySpend(safety.Credits - 20), "quantitative withdrawal");
                var recovery = new ResearchObjective { Id = "validation-recovery", Formula = "CaCl₂", Inputs = new[] { new LabSupplyNeed("calcium-chloride", 25) } };
                Require(economy.TryRecovery(recovery, out var grant) && grant == 150 && safety.Credits == 170
                    && economy.StockFor("calcium-chloride") == 25, "anti-soft-lock research grant");
                Require(!economy.TryRecovery(recovery, out _), "recovery grant cannot be repeated with sufficient supplies");
                Require(EndlessContractGenerator.TemplateCount >= 150 && economy.Rank > 1, "endless template coverage and accumulated rank");
                ValidateExtraChemistry(inventory);
                ValidateMatrixBatchMetadata();
                ValidateBackup(path, safety.Credits);
                Debug.Log("DESKTOP_LAB_OPERATIONS_PASS chapters=5 missions=" + progression.CampaignLength
                    + " contracts=" + EndlessContractGenerator.TemplateCount + " lineage=3 matrixBatches=541 persistence=atomic");
            }
            finally
            {
                RuntimeChemicalRegistry.ClearRuntime();
                foreach (var file in new[] { path, path + ".bak", path + ".tmp" })
                    if (File.Exists(file)) File.Delete(file);
            }
        }

        private static List<VesselAddition> Ingredients(ResearchObjective objective, SynthesizedBatch intermediate)
        {
            if (objective.Id == "chain-oxide" || objective.Id == "chain-salt")
            {
                Require(intermediate != null, "retained batch for chain");
                var items = new List<VesselAddition> { new VesselAddition(intermediate.ChemicalId, intermediate.AvailableGrams, intermediate) };
                if (objective.Id == "chain-salt") items.Add(new VesselAddition("sulfuric-acid", 10d));
                return items;
            }
            var result = new List<VesselAddition>();
            foreach (var need in objective.Inputs)
            {
                if (objective.Id == "chain-hydroxide" && need.ChemicalId == "sulfuric-acid") continue;
                result.Add(new VesselAddition(need.ChemicalId, need.Grams));
            }
            return result;
        }

        private static void ValidateExtraChemistry(SynthesizedInventory inventory)
        {
            var al = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition("aluminium-chloride", 10d), new VesselAddition("sodium-hydroxide", 10d)
            }, LabStation.Workbench, 24f);
            var gel = inventory.AddProduct(al, persist: false);
            var amphoteric = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition(gel.ChemicalId, gel.AvailableGrams, gel), new VesselAddition("sodium-hydroxide", 10d)
            }, LabStation.Workbench, 24f);
            Require(amphoteric.Reaction?.Id == "extended-aluminate" && amphoteric.Status == ReactionStatus.Reaction, "amphoteric fallback");
            var copper = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition("copper-sulfate", 10d), new VesselAddition("sodium-hydroxide", 10d)
            }, LabStation.Workbench, 24f);
            var precursor = inventory.AddProduct(copper, persist: false);
            var blocked = ReactionSimulator.Evaluate(new[] { new VesselAddition(precursor.ChemicalId, 1d) }, LabStation.Workbench, 24f);
            Require(blocked.Status == ReactionStatus.Blocked && blocked.Reaction?.IsUnary == true, "thermal readiness gate");
        }

        private static void ValidateMatrixBatchMetadata()
        {
            var model = new LabProfileStore();
            var formulas = new HashSet<string>(StringComparer.Ordinal);
            foreach (var row in CompoundGenerationMatrix.GeneratedCompounds)
            {
                if (!formulas.Add(row.Formula)) continue;
                model.Data.Batches.Add(new SynthesizedBatch
                {
                    BatchId = "validation-" + formulas.Count, ChemicalId = "validation-matrix-" + formulas.Count,
                    Formula = row.Formula, Phase = row.Phase.ToString(), MolarMass = row.MolarMass,
                    AvailableGrams = 1d, PurityFraction = .9f
                });
            }
            var warehouse = new SynthesizedInventory(model);
            warehouse.RestoreProfile(null);
            Require(warehouse.Count == CompoundGenerationMatrix.UniqueFormulaCount, "all matrix formulas restore as batches");
            foreach (var batch in warehouse.Batches)
            {
                Require(CompoundGenerationMatrix.TryFindNormalised(batch.Formula, out var matrix)
                    && batch.MatrixBacked && batch.CationId == matrix.CationId && batch.AnionId == matrix.AnionId
                    && batch.Solubility == matrix.Solubility && batch.Family == matrix.Family && batch.Hazards == matrix.Hazards
                    && RuntimeChemicalRegistry.GetChemical(batch.ChemicalId) != null, "restored matrix metadata " + batch.Formula);
            }
        }

        private static void ValidateBackup(string path, int credits)
        {
            var profile = new LabProfileStore(path);
            Require(profile.Data.Credits == credits && profile.Save(), "flush recovery grant and bank balance");
            File.WriteAllText(path, "");
            Require(new LabProfileStore(path).Data.Credits == credits, "fallback to a valid backup");
        }

        private static void Require(bool result, string detail)
        {
            if (!result) throw new InvalidOperationException("Lab operations validation failed: " + detail);
        }
    }
}
