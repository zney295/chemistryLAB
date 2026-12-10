using System;
using System.Collections.Generic;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    internal static class OrganicLabChemistry
    {
        private const string Prefix = "organic-lab-";
        private const string Water = Prefix + "water";

        [Serializable]
        private sealed class Catalog
        {
            public Group[] groups;
            public Hydrolysis[] hydrolysis;
        }

        [Serializable]
        private sealed class Group
        {
            public string vi, en, phase;
            public Sample[] samples;
        }

        [Serializable]
        private sealed class Hydrolysis
        {
            public string sugar, catalyst, firstProduct, secondProduct;
        }

        [Serializable]
        internal sealed class Sample
        {
            public string id, nameVi, nameEn, formula, sourceVi, sourceEn, phase, salt, hazard;
            public double molarMass;
            public int protons;
            internal string GroupVi, GroupEn;
            internal ChemicalDefinition Chemical;

            public string Name => LabLocalization.Text(nameVi, nameEn);
            public string Family => LabLocalization.Text(GroupVi, GroupEn);
            public string Source => LabLocalization.Text(sourceVi, sourceEn);
            public string Hazard => hazard == "Flammable" ? LabLocalization.Text("Dễ cháy", "Flammable")
                : hazard == "Irritant" ? LabLocalization.Text("Kích ứng", "Irritant")
                : LabLocalization.Text("Dữ liệu nguy hại chưa đầy đủ", "Limited hazard data");
        }

        private sealed class Rule
        {
            public ReactionDefinition Reaction;
            public ReactionConditionProfile Conditions;
            public string ObservationEn;
        }

        private sealed class Engine
        {
            public readonly Dictionary<string, Sample> ById = new Dictionary<string, Sample>(StringComparer.Ordinal);
            public readonly List<Sample> Samples = new List<Sample>();
            public readonly List<Rule> Rules = new List<Rule>();
            public readonly Dictionary<string, Rule> RulesById = new Dictionary<string, Rule>(StringComparer.Ordinal);

            public Engine()
            {
                var resource = Resources.Load<TextAsset>("Chemistry/organic-lab");
                if (resource == null) throw new InvalidOperationException("Missing organic lab chemistry catalogue.");
                var data = JsonUtility.FromJson<Catalog>(resource.text);
                foreach (var group in data.groups)
                {
                    foreach (var sample in group.samples)
                    {
                        sample.GroupVi = group.vi;
                        sample.GroupEn = group.en;
                        var phase = (ChemicalPhase)Enum.Parse(typeof(ChemicalPhase),
                            string.IsNullOrEmpty(sample.phase) ? group.phase : sample.phase);
                        var liquid = phase == ChemicalPhase.Liquid || phase == ChemicalPhase.Aqueous;
                        var id = Prefix + sample.id;
                        var formula = string.IsNullOrEmpty(sample.formula) ? sample.nameEn : sample.formula;
                        var hazardVi = sample.hazard == "Flammable" ? "Dễ cháy"
                            : sample.hazard == "Irritant" ? "Kích ứng" : "Dữ liệu nguy hại chưa đầy đủ";
                        sample.Chemical = new ChemicalDefinition(id, sample.nameVi, formula, phase,
                            liquid ? ChemicalModelKind.Liquid : ChemicalModelKind.Powder, sample.molarMass,
                            "—", "—", "—", "—", "—", hazardVi, "", sample.sourceVi,
                            liquid ? "#BADAD3" : "#E8E1D0", 0f, .24f, liquid);
                        ById.Add(id, sample);
                        Samples.Add(sample);
                    }
                }

                foreach (var sample in Samples)
                {
                    if (sample.protons <= 0) continue;
                    AddNeutralization(sample, true);
                    AddNeutralization(sample, false);
                }
                foreach (var row in data.hydrolysis)
                    AddHydrolysis(row);
            }

            private void AddNeutralization(Sample acid, bool bicarbonate)
            {
                var reagent = ById[Prefix + (bicarbonate ? "bicarbonate" : "carbonate")].Chemical;
                var acidCount = bicarbonate || acid.protons % 2 == 0 ? 1 : 2;
                var baseCount = acidCount * acid.protons / (bicarbonate ? 1 : 2);
                var equation = Term(acidCount, acid.formula) + " + " + Term(baseCount, reagent.Formula)
                    + " → " + Term(acidCount, acid.salt) + " + " + Term(baseCount, "CO₂↑")
                    + " + " + Term(baseCount, "H₂O");
                var reaction = new ReactionDefinition(Prefix + acid.id + "-" + (bicarbonate ? "bicarbonate" : "carbonate"),
                    "Trung hòa axit cacboxylic", acid.Chemical.Id, acidCount, reagent.Id, baseCount,
                    equation, "CO₂", baseCount * 44.009d, .9f, ReactionEffect.Gas, "#CFE9E4", 0f, false,
                    "Bọt CO₂ thoát ra. Mô hình biểu diễn sự trung hòa hoàn toàn tạo muối natri và nước.",
                    "Dọn bình ở bồn rửa sau khi quan sát.");
                AddRule(reaction, null,
                    "CO₂ bubbles rise. The model represents full neutralization to a sodium salt and water.");
            }

            private void AddHydrolysis(Hydrolysis row)
            {
                var sugar = ById[Prefix + row.sugar];
                var catalyst = ById[Prefix + row.catalyst];
                var first = ById[Prefix + row.firstProduct];
                var second = ById[Prefix + row.secondProduct];
                var sameProduct = ReferenceEquals(first, second);
                var products = sameProduct ? Term(2, first.formula) : first.formula + " + " + second.formula;
                var reaction = new ReactionDefinition(Prefix + row.sugar + "-hydrolysis",
                    "Thủy phân " + sugar.nameVi, sugar.Chemical.Id, 1d, Water, 1d,
                    sugar.formula + " + H₂O → " + products, first.formula,
                    first.molarMass * (sameProduct ? 2 : 1), .9f, ReactionEffect.None, "#CFE9E4", 0f, false,
                    catalyst.nameEn + " xúc tác cắt liên kết của đường đôi, tạo " + first.nameVi
                    + (sameProduct ? " (hai phân tử)." : " và " + second.nameVi + "."),
                    "Dọn bình ở bồn rửa sau khi quan sát.");
                AddRule(reaction, new ReactionConditionProfile
                {
                    RequiredCatalystId = catalyst.Chemical.Id,
                    BaseCompletionSeconds = 30f
                }, catalyst.nameEn + " breaks the disaccharide bond, yielding " + first.nameEn
                    + (sameProduct ? " (two molecules)." : " and " + second.nameEn + "."));
            }

            private void AddRule(ReactionDefinition reaction, ReactionConditionProfile conditions, string observationEn)
            {
                var rule = new Rule { Reaction = reaction, Conditions = conditions, ObservationEn = observationEn };
                Rules.Add(rule);
                RulesById.Add(reaction.Id, rule);
            }
        }

        private static readonly Lazy<Engine> Data = new Lazy<Engine>(() => new Engine());

        public static IReadOnlyList<Sample> Samples => Data.Value.Samples;
        public static bool IsSampleId(string id) => id != null && id.StartsWith(Prefix, StringComparison.Ordinal);
        public static bool IsWater(string id) => string.Equals(Water, id, StringComparison.Ordinal);

        public static Sample GetSample(string id) => IsSampleId(id) && Data.Value.ById.TryGetValue(id, out var sample)
            ? sample : null;

        public static bool TryResolve(IReadOnlyDictionary<string, double> grams, out ReactionDefinition reaction)
        {
            foreach (var rule in Data.Value.Rules)
            {
                var candidate = rule.Reaction;
                if (grams.TryGetValue(candidate.ReactantA, out var a) && a > 0d
                    && grams.TryGetValue(candidate.ReactantB, out var b) && b > 0d)
                {
                    reaction = candidate;
                    return true;
                }
            }
            reaction = null;
            return false;
        }

        public static ReactionConditionProfile ConditionsFor(string id) => FindRule(id)?.Conditions;
        public static string EnglishObservation(string id) => FindRule(id)?.ObservationEn;

        private static Rule FindRule(string id) => IsSampleId(id) && Data.Value.RulesById.TryGetValue(id, out var rule)
            ? rule : null;

        private static string Term(int coefficient, string formula) => coefficient == 1 ? formula : coefficient + formula;
    }
}
