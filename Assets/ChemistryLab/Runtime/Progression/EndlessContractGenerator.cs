using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    /// <summary>Stable offer templates with an unbounded per-profile sequence of offer IDs.</summary>
    public sealed class EndlessContractGenerator
    {
        private sealed class Template
        {
            public ResearchObjective Objective;
            public int FirstTier;
        }

        private static readonly Lazy<Dictionary<string, Template>> Templates =
            new Lazy<Dictionary<string, Template>>(Build);
        private readonly LabProfile profile;

        public EndlessContractGenerator(LabProfile profile)
        {
            this.profile = profile;
            var valid = new LabContractOffer[3];
            var ids = new HashSet<string>(StringComparer.Ordinal);
            foreach (var offer in profile.Offers)
            {
                if (offer == null || offer.Tier < 0 || offer.Tier >= valid.Length || valid[offer.Tier] != null
                    || string.IsNullOrEmpty(offer.Id) || !offer.Id.StartsWith("offer-", StringComparison.Ordinal)
                    || !long.TryParse(offer.Id.Substring(6), out var serial) || serial <= 0 || serial == long.MaxValue
                    || string.IsNullOrEmpty(offer.TemplateId) || !Templates.Value.TryGetValue(offer.TemplateId, out var template)
                    || template.FirstTier > offer.Tier || !ids.Add(offer.Id)) continue;
                valid[offer.Tier] = offer;
                profile.ContractSerial = Math.Max(profile.ContractSerial, serial);
            }
            if (!ids.Contains(profile.PinnedContract)) profile.PinnedContract = null;
            profile.Offers.Clear();
            for (var tier = 0; tier < valid.Length; tier++)
            {
                if (tier == 0 && valid[tier] == null && profile.ContractSerial == 0)
                    valid[tier] = new LabContractOffer { Tier = 0, Id = "offer-" + ++profile.ContractSerial, TemplateId = "copper-hydroxide" };
                profile.Offers.Add(valid[tier] ?? Next(tier, null));
            }
        }

        public static int TemplateCount => Templates.Value.Count;

        public static string TierName(int tier)
        {
            if (tier >= 2) return LabLocalization.Text("Nâng cao", "Advanced");
            return tier == 1 ? LabLocalization.Text("Trung bình", "Intermediate") : LabLocalization.Text("Dễ", "Easy");
        }

        public static float Premium(int tier) => tier >= 2 ? .80f : tier == 1 ? .55f : .35f;

        public LabContractOffer Next(int tier, string excluded)
        {
            var candidates = new List<string>();
            var ignoredReaction = excluded != null && Templates.Value.TryGetValue(excluded, out var previous)
                ? previous.Objective.ReactionId : null;
            foreach (var pair in Templates.Value)
            {
                var reaction = pair.Value.Objective.ReactionId;
                if (pair.Value.FirstTier > tier || pair.Key == excluded || reaction != null && reaction == ignoredReaction
                    || profile.Offers.Exists(offer => offer.TemplateId == pair.Key
                        || reaction != null && Templates.Value[offer.TemplateId].Objective.ReactionId == reaction)) continue;
                candidates.Add(pair.Key);
            }
            candidates.Sort(StringComparer.Ordinal);
            var sequence = ++profile.ContractSerial;
            var random = new Random(unchecked((int)(sequence * 7919L + tier * 3187)));
            return new LabContractOffer
            {
                Tier = tier, Id = "offer-" + sequence, TemplateId = candidates[random.Next(candidates.Count)]
            };
        }

        public ResearchObjective Objective(LabContractOffer offer)
        {
            var basis = Templates.Value[offer.TemplateId].Objective;
            return new ResearchObjective
            {
                Id = offer.Id, Formula = basis.Formula, ReactionId = basis.ReactionId, AncestorFormula = basis.AncestorFormula,
                Inputs = basis.Inputs, RequiresHood = basis.RequiresHood, NoHealthLoss = basis.NoHealthLoss && offer.Tier > 0,
                MinDepth = basis.MinDepth, Grams = basis.Grams * (1d + offer.Tier * .30d),
                Purity = .78f + offer.Tier * .035f
            };
        }

        internal static LabSupplyNeed[] InputsFor(ReactionDefinition rule)
        {
            var list = new List<LabSupplyNeed>
            {
                new LabSupplyNeed(rule.ReactantA),
                new LabSupplyNeed(rule.ReactantB, rule.Id == "redox-copper-nitric-concentrated" ? 75d
                    : rule.Id == "redox-copper-sulfuric" ? 35d : 15d)
            };
            if ((rule.Id.StartsWith("redox-permanganate-", StringComparison.Ordinal) && rule.ReactantB != "hydrochloric-acid")
                || rule.Id == "redox-peroxide-iodide")
                list.Add(new LabSupplyNeed("sulfuric-acid"));
            return list.ToArray();
        }

        private static Dictionary<string, Template> Build()
        {
            var result = new Dictionary<string, Template>(StringComparer.Ordinal);
            var authoritative = new Dictionary<string, ReactionDefinition>(StringComparer.Ordinal);
            foreach (var rule in DesktopChemistryDatabase.AllReactions)
            {
                authoritative[PairKey(rule.ReactantA, rule.ReactantB)] = rule;
                Add(result, rule, rule.RequiresFumeHood ? 1 : 0);
            }
            foreach (var rule in RedoxReactionEngine.StudyReactions())
            {
                authoritative[PairKey(rule.ReactantA, rule.ReactantB)] = rule;
                Add(result, rule, 2);
            }
            var inputs = DesktopChemistryDatabase.AllChemicals;
            for (var i = 0; i < inputs.Count - 1; i++)
                for (var j = i + 1; j < inputs.Count; j++)
                {
                    var a = inputs[i].Id; var b = inputs[j].Id;
                    var mixture = new Dictionary<string, double>(StringComparer.Ordinal) { { a, 10d }, { b, 10d } };
                    if (DynamicReactionEngine.TryResolve(mixture, out var rule, out _))
                    {
                        // A template for a shadowed pair must accept the product the
                        // simulator actually returns from its authoritative tier.
                        var resolved = authoritative.TryGetValue(PairKey(a, b), out var reviewed) ? reviewed : rule;
                        Add(result, resolved, resolved.RequiresFumeHood ? 1 : 0, rule.Id);
                    }
                }
            AddChain(result, "contract-chain-oxide", "CuO", "Cu(OH)₂", 2);
            AddChain(result, "contract-chain-sulfate", "CuSO₄", "CuO", 3);
            return result;
        }

        private static void Add(Dictionary<string, Template> result, ReactionDefinition rule, int tier, string templateId = null)
        {
            var requirements = InputsFor(rule);
            var a = DesktopChemistryDatabase.GetChemical(rule.ReactantA);
            var b = DesktopChemistryDatabase.GetChemical(rule.ReactantB);
            var predicted = Math.Min(requirements[0].Grams / (a.MolarMass * rule.CoefficientA),
                requirements[1].Grams / (b.MolarMass * rule.CoefficientB)) * rule.ProductMolarMass;
            var collectGrams = Math.Max(.01d, Math.Min(6d, Math.Round(predicted * .21d, 2)));
            result[templateId ?? rule.Id] = new Template
            {
                FirstTier = tier, Objective = new ResearchObjective
                {
                    Formula = RuntimeChemicalRegistry.CanonicalProductFormula(rule.ProductFormula),
                    ReactionId = rule.Id, RequiresHood = rule.RequiresFumeHood, NoHealthLoss = !rule.RequiresFumeHood,
                    Inputs = requirements, Grams = collectGrams
                }
            };
        }

        private static void AddChain(Dictionary<string, Template> result, string id, string formula, string ancestor, int depth)
        {
            result[id] = new Template
            {
                FirstTier = 2, Objective = new ResearchObjective
                {
                    Formula = formula, AncestorFormula = ancestor, MinDepth = depth, Grams = .6d, NoHealthLoss = true,
                    Inputs = new[] { new LabSupplyNeed("copper-sulfate"), new LabSupplyNeed("sodium-hydroxide"),
                        new LabSupplyNeed("sulfuric-acid") }
                }
            };
        }

        private static string PairKey(string a, string b) => string.CompareOrdinal(a, b) <= 0 ? a + "|" + b : b + "|" + a;
    }
}
