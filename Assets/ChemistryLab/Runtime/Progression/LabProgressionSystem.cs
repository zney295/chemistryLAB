using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    public readonly struct LabSupplyNeed
    {
        public readonly string ChemicalId;
        public readonly double Grams;
        public LabSupplyNeed(string chemicalId, double grams = 10d) { ChemicalId = chemicalId; Grams = grams; }
    }

    public sealed class ResearchObjective
    {
        public string Id, Vietnamese, English, Formula, ReactionId, AncestorFormula;
        public int Chapter, MinDepth = 1;
        public double Grams;
        public float Purity;
        public bool Observe, RetainBatch, RequiresHood, RequiresPpe, NoHealthLoss, MatrixOnly;
        public LabSupplyNeed[] Inputs = Array.Empty<LabSupplyNeed>();
        public string Name => LabLocalization.Text(Vietnamese ?? Formula, English ?? Formula);
    }

    [Serializable]
    public sealed class LabContractOffer
    {
        public string Id, TemplateId;
        public int Tier;
        public bool Accepted;
    }

    public sealed class LabProgressionSystem
    {
        private static readonly ResearchObjective[] Campaign =
        {
            Observation(1, "copper-hydroxide", "Keo xanh đầu tiên", "First blue precipitate"),
            Observation(1, "barium-sulfate", "Nhận biết ion sunfat", "Identify sulfate"),
            Observation(1, "silver-chloride", "Kết tủa bạc clorua", "Silver chloride precipitate"),
            Observation(1, "neutralization", "Trung hòa", "Neutralization"),
            Gas(2, "carbonate-acid", "Giữ CO₂ trong hệ thu", "Contain carbon dioxide", .35),
            Gas(2, "zinc-hydrogen", "Thu mẫu H₂ có kiểm soát", "Controlled hydrogen capture", .05),
            Gas(2, "sulfide-acid", "Bảo vệ khi thao tác khí độc", "Contain a toxic gas sample", .25),
            Gas(2, "redox-copper-sulfuric", "Thu mẫu SO₂ trong tủ hút", "Contain sulfur dioxide", .20),
            Gas(2, "ammonium-base", "Cách ly NH₃", "Isolate ammonia", .15),
            Observation(3, "peroxide-decomposition", "Vai trò của xúc tác", "The role of a catalyst", true),
            Observation(3, "redox-copper-sulfuric", "Điều kiện gia nhiệt", "Thermal conditions", true),
            Observation(3, "redox-copper-nitric-dilute", "Nhánh loãng", "The dilute branch", true),
            Observation(3, "redox-copper-nitric-concentrated", "Nhánh đậm đặc", "The concentrated branch", true),
            Chain("chain-hydroxide", "Giữ lô trung gian trong kho", "Keep the intermediate batch", "Cu(OH)₂", null, 1,
                "copper-hydroxide"),
            Chain("chain-oxide", "Tái nạp lô Cu(OH)₂ bằng I", "Reuse the Cu(OH)₂ batch with I", "CuO", "Cu(OH)₂", 2,
                "extended-copper-hydroxide-oxide"),
            Chain("chain-salt", "Tái nạp lô CuO bằng I", "Reuse the CuO batch with I", "CuSO₄", "CuO", 3, null),
            Matrix("matrix-phosphate", "Ca₃(PO₄)₂", "calcium-chloride", "sodium-phosphate"),
            Matrix("matrix-nitrate", "Ca(NO₃)₂", "nitric-acid", "calcium-hydroxide"),
            Matrix("matrix-aluminium", "AlPO₄", "aluminium-chloride", "sodium-phosphate")
        };

        private readonly LabProfileStore store;
        private readonly LabSafetySystem safety;
        private readonly LabEconomySystem economy;
        private readonly SynthesizedInventory inventory;
        private readonly HashSet<string> observed;
        private readonly HashSet<string> discovered = new HashSet<string>(StringComparer.Ordinal);
        private readonly HashSet<string> matrixFound = new HashSet<string>(StringComparer.Ordinal);
        private readonly EndlessContractGenerator generator;

        public LabProgressionSystem(LabProfileStore store, LabSafetySystem safety, LabEconomySystem economy,
            SynthesizedInventory inventory)
        {
            this.store = store; this.safety = safety; this.economy = economy; this.inventory = inventory;
            observed = new HashSet<string>(store.Data.Observed, StringComparer.Ordinal);
            generator = new EndlessContractGenerator(store.Data);
            store.Data.CampaignIndex = Math.Max(0, Math.Min(Campaign.Length, store.Data.CampaignIndex));
            store.Data.Discoveries.RemoveAll(item => item == null || string.IsNullOrEmpty(item.Formula));
            foreach (var entry in store.Data.Discoveries)
            {
                entry.RestoreMetadata();
                RuntimeChemicalRegistry.RegisterProduct(null, entry);
                IndexDiscovery(entry);
            }
            foreach (var batch in inventory.Batches) Discover(batch, false);
        }

        public int CampaignIndex => store.Data.CampaignIndex;
        public int CampaignLength => Campaign.Length;
        public static int CampaignMissionCount => Campaign.Length;
        internal static int ChapterAt(int index) => index >= 0 && index < Campaign.Length ? Campaign[index].Chapter : 0;
        public float ExperienceMultiplier { get; set; } = 1f;
        public long Experience => store.Data.Experience;
        public int MatrixCount => matrixFound.Count;
        public int CuratedCount => CountObserved(DesktopChemistryDatabase.AllReactions);
        public int RedoxCount => CountObserved(RedoxReactionEngine.StudyReactions());
        public int ObservedCount => observed.Count;
        public IReadOnlyList<SynthesizedBatch> Discoveries => store.Data.Discoveries;
        public IReadOnlyList<LabReactionRecord> ObservedReactions => store.Data.ObservedReactions;
        public IReadOnlyList<LabContractOffer> Offers => store.Data.Offers;
        public IReadOnlyList<LabIncidentRecord> Incidents => store.Data.Incidents;
        public ResearchObjective Current => CampaignIndex < Campaign.Length ? Campaign[CampaignIndex] : null;
        public string PinnedOffer => store.Data.PinnedContract;
        public string RankTitle => economy.Rank > 10
            ? LabLocalization.Text("Nhà nghiên cứu · Uy tín ", "Researcher · Prestige ") + (economy.Rank - 10)
            : LabLocalization.Text("Phòng lab cấp ", "Lab rank ") + economy.Rank;

        public ResearchObjective PinnedObjective
        {
            get
            {
                var offer = FindOffer(store.Data.PinnedContract);
                return offer != null && offer.Accepted ? generator.Objective(offer) : Current ?? generator.Objective(Offers[0]);
            }
        }

        public ResearchObjective ContractObjective(LabContractOffer offer) => generator.Objective(offer);
        public LabContractOffer FindOffer(string id) => store.Data.Offers.Find(offer => offer.Id == id);
        public static string ChapterName(int chapter)
        {
            switch (chapter)
            {
                case 1: return LabLocalization.Text("Khởi đầu và kết tủa", "Foundations and precipitation");
                case 2: return LabLocalization.Text("Khí, tủ hút và PPE", "Gas, extraction and PPE");
                case 3: return LabLocalization.Text("Động học và điều kiện", "Kinetics and conditions");
                case 4: return LabLocalization.Text("Chuỗi điều chế", "Synthesis chain");
                default: return LabLocalization.Text("Tinh khiết và ma trận", "Purity and compound matrix");
            }
        }

        public bool Accept(string id)
        {
            var offer = FindOffer(id);
            if (offer == null) return false;
            offer.Accepted = true;
            store.Data.PinnedContract = id;
            store.Save();
            return true;
        }

        public void PinCampaign()
        {
            store.Data.PinnedContract = null;
            store.Save();
        }

        public bool RefreshOffer(string id)
        {
            var offer = FindOffer(id);
            if (offer == null || !safety.TrySpend(25)) return false;
            Replace(offer);
            store.Save();
            return true;
        }

        public void RecordReaction(ReactionOutcome outcome)
        {
            var id = outcome.Reaction?.Id;
            if (id == null) return;
            if (observed.Add(id))
            {
                store.Data.Observed.Add(id);
                store.Data.ObservedReactions.Add(new LabReactionRecord
                {
                    Id = id, Product = outcome.Reaction.ProductFormula, Equation = outcome.Equation,
                    FirstUtc = DateTime.UtcNow.ToString("o"), Derived = outcome.GeneratedByRule, Redox = outcome.IsRedox
                });
                AddExperience(12);
            }
            var next = Current;
            if (next != null && next.Observe && next.ReactionId == id && outcome.Controlled
                && (!next.RequiresHood || outcome.Station == LabStation.FumeHood && outcome.ExtractionVerified))
                AdvanceCampaign();
        }

        public void RecordCollection(SynthesizedBatch batch)
        {
            Discover(batch, true);
            if (Current != null && Current.RetainBatch && Qualifies(Current, batch))
                AdvanceCampaign();
        }

        public bool Qualifies(ResearchObjective objective, SynthesizedBatch batch)
        {
            return objective != null && !objective.Observe && batch != null
                && ChemicalOpticalCatalog.FormulaKey(batch.Formula) == ChemicalOpticalCatalog.FormulaKey(objective.Formula)
                && (objective.ReactionId == null || batch.SourceReactionId == objective.ReactionId)
                && batch.AvailableGrams + .000001d >= objective.Grams && batch.PurityFraction >= objective.Purity
                && batch.SynthesisDepth >= objective.MinDepth && (!objective.MatrixOnly || batch.MatrixBacked)
                && (objective.AncestorFormula == null || batch.HasAncestor(objective.AncestorFormula))
                && (!objective.RequiresHood || batch.Station == LabStation.FumeHood && batch.ExtractionVerified && batch.Controlled)
                && (!objective.RequiresPpe || batch.ProtectiveEquipmentVerified)
                && (!objective.NoHealthLoss || batch.HealthSafe);
        }

        public bool Deliver(string offerId, string batchId, out int reward)
        {
            reward = 0;
            var offer = offerId == null ? null : FindOffer(offerId);
            if (offerId != null && (offer == null || !offer.Accepted)) return false;
            var objective = offer == null ? Current : generator.Objective(offer);
            var batch = inventory.Find(batchId);
            if (!Qualifies(objective, batch) || objective.RetainBatch) return false;
            reward = offer == null ? CampaignReward(objective.Chapter) :
                Math.Max(1, economy.SellPrice(batch, objective.Grams, EndlessContractGenerator.Premium(offer.Tier)));
            if (!inventory.TryConsume(batchId, objective.Grams, out _, exact: true, persist: false)) return false;
            if (offer == null) AdvanceCampaign();
            else
            {
                safety.Credit(reward);
                AddExperience(45 + offer.Tier * 35);
                Replace(offer);
            }
            store.Save();
            return true;
        }

        private void Replace(LabContractOffer offer)
        {
            if (store.Data.PinnedContract == offer.Id) store.Data.PinnedContract = null;
            var index = store.Data.Offers.IndexOf(offer);
            store.Data.Offers[index] = generator.Next(offer.Tier, offer.TemplateId);
        }

        private int CountObserved(IEnumerable<ReactionDefinition> reactions)
        {
            var count = 0;
            foreach (var reaction in reactions) if (observed.Contains(reaction.Id)) count++;
            return count;
        }

        private void Discover(SynthesizedBatch batch, bool reward)
        {
            if (!IndexDiscovery(batch))
            {
                var key = ChemicalOpticalCatalog.FormulaKey(batch.Formula);
                var index = store.Data.Discoveries.FindIndex(entry => ChemicalOpticalCatalog.FormulaKey(entry.Formula) == key);
                if (index >= 0 && store.Data.Discoveries[index].SynthesisDepth < batch.SynthesisDepth)
                    store.Data.Discoveries[index] = CopyBatch(batch);
                return;
            }
            store.Data.Discoveries.Add(CopyBatch(batch));
            if (!reward) return;
            AddExperience(20);
            if (!batch.MatrixBacked) return;
            var milestone = MatrixCount;
            if (milestone == 5 || milestone == 15 || milestone == 30 || milestone == 50)
            {
                safety.Credit(100 + milestone * 8);
                AddExperience(60 + milestone * 4);
            }
        }

        private static SynthesizedBatch CopyBatch(SynthesizedBatch batch) =>
            UnityEngine.JsonUtility.FromJson<SynthesizedBatch>(UnityEngine.JsonUtility.ToJson(batch));

        private bool IndexDiscovery(SynthesizedBatch batch)
        {
            var key = ChemicalOpticalCatalog.FormulaKey(batch.Formula);
            if (!discovered.Add(key)) return false;
            if (batch.MatrixBacked) matrixFound.Add(key);
            return true;
        }

        private void AddExperience(long amount)
        {
            var scaled = Math.Max(0L, (long)Math.Round(amount * Math.Max(1f, ExperienceMultiplier)));
            store.Data.Experience = Math.Min(long.MaxValue - scaled, store.Data.Experience) + scaled;
        }

        private void AdvanceCampaign()
        {
            var chapter = Current.Chapter;
            store.Data.CampaignIndex++;
            safety.Credit(CampaignReward(chapter));
            AddExperience(55 + 25 * chapter);
        }
        private static int CampaignReward(int chapter) => 90 + chapter * 42;

        private static ResearchObjective Observation(int chapter, string id, string vi, string en, bool hood = false)
        {
            var rule = FindReaction(id);
            return new ResearchObjective { Id = "study-" + chapter + "-" + id, Chapter = chapter, ReactionId = id, Formula = rule.ProductFormula,
                Vietnamese = vi, English = en, Observe = true, RequiresHood = hood,
                Inputs = EndlessContractGenerator.InputsFor(rule) };
        }

        private static ResearchObjective Gas(int chapter, string id, string vi, string en, double grams)
        {
            var task = Observation(chapter, id, vi, en, true);
            task.Observe = false;
            task.RequiresPpe = true;
            task.Grams = grams;
            task.Purity = .80f;
            return task;
        }

        private static ResearchObjective Chain(string id, string vi, string en, string formula, string ancestor, int depth, string reaction)
            => new ResearchObjective { Id = id, Vietnamese = vi, English = en, Formula = formula, AncestorFormula = ancestor,
                MinDepth = depth, ReactionId = reaction, Chapter = 4, Grams = .25d, RetainBatch = true, NoHealthLoss = true,
                Inputs = new[] { new LabSupplyNeed("copper-sulfate"), new LabSupplyNeed("sodium-hydroxide"), new LabSupplyNeed("sulfuric-acid") } };

        private static ResearchObjective Matrix(string id, string formula, string a, string b)
            => new ResearchObjective { Id = id, Chapter = 5, Formula = formula, Grams = 1d, Purity = .85f, NoHealthLoss = true,
                MatrixOnly = true, Inputs = new[] { new LabSupplyNeed(a), new LabSupplyNeed(b) } };

        private static ReactionDefinition FindReaction(string id)
        {
            var reaction = DesktopChemistryDatabase.GetReaction(id);
            if (reaction != null) return reaction;
            foreach (var rule in RedoxReactionEngine.StudyReactions()) if (rule.Id == id) return rule;
            throw new InvalidOperationException("Unknown campaign reaction " + id);
        }
    }
}
