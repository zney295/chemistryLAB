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
            LabGraphicsSettings.ValidateOrThrow();
            LabCatastropheSystem.ValidateOrThrow();
            ValidateOrganicLab();
            ValidateOrganicPartners();
            ValidateLabBuilderAndHealing();
            ValidateContractRecovery();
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

        private static void ValidateOrganicLab()
        {
            var path = Path.Combine(Application.temporaryCachePath, "organic-lab-" + Guid.NewGuid() + ".json");
            var now = new DateTime(2026, 1, 1, 23, 59, 0, DateTimeKind.Utc);
            try
            {
                var profile = new LabProfileStore(path);
                var access = new OrganicLabAccess(profile);
                var credits = profile.Data.Credits;
                Require(access.TryExchangeToken() && access.Tokens == 1
                    && profile.Data.Credits == credits - OrganicLabAccess.TokenPriceCredits, "Lab Token exchange");
                Require(access.TryOpen(true, now) && access.IsOpen && !access.TryOpen(false, now) && access.Tokens == 1,
                    "free visit leaves token intact and cannot reopen in the same session");

                access = new OrganicLabAccess(new LabProfileStore(path));
                Require(!access.IsOpen && access.NextFreeUtc == now.AddHours(24)
                    && !access.TryOpen(true, now.AddHours(24).AddTicks(-1)) && access.TryOpen(false, now.AddHours(2))
                    && access.Tokens == 0, "persisted cooldown and paid visit across sessions");
                access = new OrganicLabAccess(new LabProfileStore(path));
                Require(access.Tokens == 0 && !access.TryOpen(false, now) && access.TryOpen(true, now.AddHours(24)),
                    "paid visit leaves free timer intact and free visit opens at exactly 24 hours");
            }
            finally
            {
                File.Delete(path);
                File.Delete(path + ".bak");
                File.Delete(path + ".tmp");
            }

            const string prefix = "organic-lab-";
            foreach (var acid in new[] { "acetic", "lactic", "citric", "malic", "tartaric", "succinic", "fumaric", "gluconic" })
            {
                foreach (var reagent in new[] { "bicarbonate", "carbonate" })
                {
                    var mixture = new[] { new VesselAddition(prefix + acid, 2d), new VesselAddition(prefix + reagent, 2d) };
                    var result = ReactionSimulator.Evaluate(mixture, LabStation.FumeHood, 24f);
                    Require(result.Status == ReactionStatus.Reaction && result.OrganicLab && !result.CanCollectProduct
                        && result.Effect == ReactionEffect.Gas && result.ReleasedGasGrams > 0d,
                        "organic neutralization " + acid + " / " + reagent);
                }
            }

            var sugars = new[] { "sucrose", "lactose", "maltose" };
            var enzymes = new[] { "sucrase", "lactase", "maltase" };
            for (var i = 0; i < sugars.Length; i++)
            {
                var mixture = new List<VesselAddition>
                {
                    new VesselAddition(prefix + sugars[i], 2d), new VesselAddition(prefix + "water", 2d),
                    new VesselAddition(prefix + enzymes[(i + 1) % enzymes.Length], 1d)
                };
                var lifecycle = new VesselReactionLifecycle();
                var environment = new ReactionEnvironment(24f, .1d);
                var blocked = lifecycle.Advance(mixture, LabStation.Workbench, environment, out var committed);
                Require(blocked.Status == ReactionStatus.Blocked && !committed, "incorrect catalyst " + sugars[i]);
                mixture.Add(new VesselAddition(prefix + enzymes[i], 1d));
                var result = lifecycle.Advance(mixture, LabStation.Workbench, environment, out committed);
                Require(result.Status == ReactionStatus.Reaction && committed && !lifecycle.CanCollect
                    && lifecycle.RequiresCleanup && result.EstimatedProductGrams > 0d, "organic hydrolysis " + sugars[i]);
            }

            var unsupported = ReactionSimulator.Evaluate(new[] { new VesselAddition(prefix + "caffeine", 1d),
                new VesselAddition(prefix + "glucose", 1d) }, LabStation.Workbench, 24f);
            Require(unsupported.Status == ReactionStatus.NoMatch, "unsupported organic pairs stay unresolved");
        }

        private static void ValidateOrganicPartners()
        {
            const string p = "organic-lab-";
            const LabStation bench = LabStation.Workbench;
            ReactionOutcome Check(string family, float temperature, params string[] ids)
            {
                var additions = Array.ConvertAll(ids, id => new VesselAddition(id, 2d));
                var outcome = ReactionSimulator.Evaluate(additions, bench, temperature);
                Array.Reverse(additions);
                var lifecycle = new VesselReactionLifecycle();
                var reversed = lifecycle.Advance(additions, bench, new ReactionEnvironment(temperature, .1d), out var committed);
                Require(outcome.Status == ReactionStatus.Reaction && outcome.RuleFamily == family && outcome.OrganicLab
                    && !outcome.ReactionCommitted && committed && reversed.ReactionCommitted && !lifecycle.CanCollect
                    && reversed.Reaction.Id == outcome.Reaction.Id && reversed.Equation == outcome.Equation
                    && reversed.EstimatedProductGrams > 0d, family + " preview and reverse-order commitment");
                return outcome;
            }

            var esterInputs = new List<VesselAddition>
            {
                new VesselAddition(p + "acetic", 2d), new VesselAddition(p + "ethanol", 2d)
            };
            var vessel = new VesselReactionLifecycle();
            void Blocked(float temperature, string detail)
            {
                var blocked = vessel.Advance(esterInputs, bench, new ReactionEnvironment(temperature, .1d), out var committed);
                Require(!committed && !vessel.RequiresCleanup && blocked.Status == ReactionStatus.Blocked
                    && blocked.RuleFamily == "esterification" && !blocked.FormsOrganicLayer
                    && blocked.VisualProfile.Solution.EndLayerFraction == 0f, detail);
            }
            Blocked(70f, "Fischer requires sulfuric acid");
            esterInputs.Add(new VesselAddition("sulfuric-acid", 2d));
            Blocked(59f, "Fischer heat gate");
            var ester = vessel.Advance(esterInputs, bench, new ReactionEnvironment(70f, .1d), out var formed);
            Require(formed && ester.RuleFamily == "esterification" && ester.IsReversible && ester.Equation.Contains("⇌")
                && ester.FormsOrganicLayer && !vessel.CanCollect, "Fischer succeeds after correcting conditions");
            Require(Check("saponification", 65f, p + "ethyl-acetate", "sodium-hydroxide").Equation.Contains("C₂H₅OH"),
                "alkaline hydrolysis releases ethanol");
            Require(Check("chelation", 24f, p + "glucose", "copper-hydroxide").Effect == ReactionEffect.Colour
                && Check("fehling", 75f, p + "glucose", "copper-hydroxide").Reaction.ProductFormula == "Cu₂O",
                "cold copper complex and hot reducing sugar");
            Require(Check("tollens", 60f, p + "glucose", "silver-nitrate", "ammonia").FormsSilverMirror, "Tollens film");
            Require(Check("baeyer", 24f, p + "limonene", "potassium-permanganate").Reaction.ProductFormula == "MnO₂",
                "Baeyer reduction");
            Require(Check("iodine", 24f, p + "ascorbic", "iodine").Equation.Contains("2HI"), "vitamin C reduces iodine");
            Check("phenolate", 24f, p + "eugenol", "iron-chloride");
            Require(Check("amphoteric", 24f, p + "glycine", "hydrochloric-acid").Reaction.ProductFormula == "C₂H₆NO₂Cl"
                && Check("amphoteric", 24f, p + "glycine", "sodium-hydroxide").Reaction.ProductFormula == "C₂H₄NO₂Na",
                "glycine gains or loses one proton");

            var mixed = new[] { new VesselAddition(p + "glucose", 2d), new VesselAddition("copper-sulfate", 2d),
                new VesselAddition("sodium-hydroxide", 2d) };
            var copper = new VesselReactionLifecycle();
            var hot = new ReactionEnvironment(75f, .1d);
            var primary = copper.Advance(mixed, bench, hot, out var first);
            var preview = primary.OrganicFollowUp;
            Require(first && !primary.GeneratedByRule && primary.Reaction.Id == "copper-hydroxide"
                && primary.VisualProfile.Precipitates.Count == 1
                && primary.VisualProfile.Precipitates[0].Compound.Formula == "Cu(OH)2"
                && preview?.RuleFamily == "fehling" && preview.Status == ReactionStatus.Reaction
                && !preview.ReactionCommitted && !preview.CanCollectProduct
                && preview.VisualProfile.Precipitates.Count == 1
                && preview.VisualProfile.Precipitates[0].Compound.Formula == "Cu2O"
                && copper.Advance(mixed, bench, hot, out var repeated) == primary && !repeated,
                "curated copper hydroxide commits once and Cu2O remains a preview");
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

        private static void ValidateLabBuilderAndHealing()
        {
            var path = Path.Combine(Application.temporaryCachePath, "lab-builder-validation-" + Guid.NewGuid().ToString("N") + ".json");
            try
            {
                var store = new LabProfileStore(path);
                store.Data.Credits = 5000;
                store.Data.Health = 30f;
                var safety = new LabSafetySystem(store.Data);
                var inventory = new SynthesizedInventory(store);
                var economy = new LabEconomySystem(store, safety, inventory);
                Require(!economy.BuildModule(LabModuleId.EmergencyMedStation)
                    && safety.Credits == 5000 && economy.Receipts.Count == 0, "rank-locked module cannot spend credits");
                store.Data.Experience = 5000;
                store.Data.Credits = 1;
                Require(!economy.BuildModule(LabModuleId.PrecisionHotplate) && !economy.Buy("sodium-chloride", 25)
                    && !economy.BuySpare() && safety.Credits == 1 && economy.Receipts.Count == 0,
                    "insufficient balance cannot grant modules, supplies or spares");
                store.Data.Credits = 5000;
                Require(safety.TryHealAtMedStation(out var freeCost, out var freeHp) && freeCost == 0 && freeHp > 69f && safety.Health >= 99.9f,
                    "free emergency med-station heal below 50 HP");
                Require(!safety.TryHealAtMedStation(out _, out _), "no heal when already at full HP");
                store.Data.Health = 95f;
                Require(safety.TryHealAtMedStation(out var minorCost, out _) && minorCost == 0 && safety.Credits == 5000,
                    "minor damage is free to heal at 95 HP");
                store.Data.Health = 70f;
                var beforeHealCredits = safety.Credits;
                Require(safety.TryHealAtMedStation(out var paidCost, out _) && paidCost == 40 && safety.Credits == beforeHealCredits - 40,
                    "paid med-station heal at >= 50 HP");

                var startCap = economy.Capacity;
                var startRecovery = economy.RecoveryBonus;
                var startTokens = store.Data.OrganicLabTokens;
                Require(LabEconomySystem.Modules.Count == 8, "expected 8 buildable lab modules");
                foreach (var offer in LabEconomySystem.Modules)
                {
                    Require(!economy.HasModule(offer.Id), "module starts unbuilt " + offer.Id);
                    Require(economy.BuildModule(offer.Id), "build module " + offer.Id);
                    Require(economy.HasModule(offer.Id) && !economy.BuildModule(offer.Id), "duplicate build prevented " + offer.Id);
                }
                Require(economy.BuiltModuleCount == 8 && economy.Capacity == startCap + 8
                    && economy.MaxSpares == 10 && economy.RecoveryBonus >= startRecovery + 0.029f
                    && store.Data.OrganicLabTokens == startTokens + 1, "module gameplay bonuses applied");
                var reloaded = new LabProfileStore(path);
                var reloadedEconomy = new LabEconomySystem(reloaded, new LabSafetySystem(reloaded.Data), new SynthesizedInventory(reloaded));
                Require(reloadedEconomy.BuiltModuleCount == 8 && reloaded.Data.Receipts.Count == 8, "atomic reload of built modules and receipts");
            }
            finally
            {
                foreach (var file in new[] { path, path + ".bak", path + ".tmp" })
                    if (File.Exists(file)) File.Delete(file);
            }
        }

        private static void ValidateContractRecovery()
        {
            var store = new LabProfileStore();
            var profile = store.Data;
            var safety = new LabSafetySystem(profile);
            var economy = new LabEconomySystem(store, safety, new SynthesizedInventory(store));
            profile.Offers.Add(new LabContractOffer { Id = "offer-12", Tier = 0, TemplateId = "copper-hydroxide" });
            profile.Offers.Add(new LabContractOffer { Id = "offer-12", Tier = 1, TemplateId = "silver-chloride" });
            profile.PinnedContract = "offer-99";
            var generator = new EndlessContractGenerator(profile);
            Require(profile.Offers.Count == 3 && profile.Offers[0].Id == "offer-12" && profile.ContractSerial == 14
                && profile.PinnedContract == null && profile.Offers[1].Id != profile.Offers[0].Id,
                "contract reload heals duplicate offer IDs and stale serials");
            var task = generator.Objective(profile.Offers[0]);
            var input = task.Inputs[0];
            profile.Credits = 20;
            Require(economy.TryWithdraw(input.ChemicalId, economy.StockFor(input.ChemicalId))
                && economy.TryRecovery(task, out var grant) && grant == LabEconomySystem.RecoveryCredits,
                "first contract shortage in chapter receives aid");
            profile.Credits = 20;
            profile.CampaignIndex = 1;
            task.Id = "offer-15";
            Require(economy.TryWithdraw(input.ChemicalId, input.Grams) && !economy.TryRecovery(task, out _)
                && economy.StockFor(input.ChemicalId) == 0 && safety.Credits == 20,
                "switching missions and refreshing contracts within a chapter cannot renew aid");
            profile.CampaignIndex = 4;
            Require(economy.TryRecovery(task, out var next) && next == LabEconomySystem.RecoveryCredits,
                "a new chapter restores contract aid eligibility");
        }

        private static void ValidateBackup(string path, int credits)
        {
            var profile = new LabProfileStore(path);
            Require(profile.Data.Credits == credits && profile.Save(), "flush recovery grant and bank balance");
            File.WriteAllText(path, "");
            var recovered = new LabProfileStore(path);
            Require(recovered.Data.Credits == credits && recovered.Save(), "fallback to a valid backup");
            File.WriteAllText(path, "");
            Require(new LabProfileStore(path).Data.Credits == credits, "boot save preserves the last valid backup");
        }

        private static void Require(bool result, string detail)
        {
            if (!result) throw new InvalidOperationException("Lab operations validation failed: " + detail);
        }
    }
}
