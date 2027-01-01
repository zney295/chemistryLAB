using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using OrganicSample = ChemistryLab.Desktop.OrganicLabChemistry.Sample;

namespace ChemistryLab.Desktop
{
    // Educational single-site transformations. Swatches, yields and heat gates are
    // gameplay approximations, not predictions of equilibrium or selectivity.
    public static class OrganicReactionEngine
    {
        internal sealed class Rule
        {
            public string Family, LabelEn, ObservationEn;
            public bool Generated;
            public ReactionConditionProfile Conditions;
        }

        private static readonly Dictionary<string, Rule> Rules = new Dictionary<string, Rule>();
        internal static Rule Lookup(string id) => id != null && Rules.TryGetValue(id, out var rule) ? rule : null;

        // Stable aliases for intermediate-only inputs. Keep them out of the starter inventory.
        private static readonly ChemicalDefinition Copper = Solid("copper-hydroxide", "Đồng(II) hiđroxit", "Cu(OH)₂", 97.561, "#48A8D2");
        private static readonly ChemicalDefinition Iodine = Solid("iodine", "Iốt", "I₂", 253.809, "#584763");
        private static ChemicalDefinition Solid(string id, string name, string formula, double mass, string color) =>
            new ChemicalDefinition(id, name, formula, ChemicalPhase.Solid, ChemicalModelKind.Crystals, mass,
                "—", "—", "—", "—", "—", "Kích ứng", "", "", color, 0, .24f, false);

        internal static ChemicalDefinition Intermediate(string id) =>
            id == Copper.Id ? Copper : id == Iodine.Id ? Iodine : null;

        // The curated precipitation is always the primary result. This preview uses
        // only its estimated yield and never registers or collects another batch.
        internal static void AttachFollowUp(ReactionEvaluationContext context, ReactionOutcome primary)
        {
            if (primary.Reaction.Id != "copper-hydroxide" || primary.EstimatedProductGrams <= 0) return;
            foreach (var sample in OrganicLabChemistry.Samples)
            {
                if (!context.Grams.TryGetValue(sample.Chemical.Id, out var grams) || grams <= 0
                    || !(sample.Has("Polyol") || Reducing(sample))) continue;
                primary.OrganicFollowUp = ReactionSimulator.Evaluate(new[] { new VesselAddition(Copper.Id, primary.EstimatedProductGrams),
                    new VesselAddition(sample.Chemical.Id, grams) }, primary.Station, context.Environment);
                return;
            }
        }

        private static bool Reducing(OrganicSample s) => s.Has("Aldehyde") || s.Has("ReducingSugar");

        internal static bool TryResolve(ReactionEvaluationContext context, out ReactionDefinition reaction)
        {
            var grams = context.Grams;
            if (OrganicLabChemistry.TryCatalogRule(grams, out reaction)) return true;
            if (grams.Count < 2) return false;

            // Catalogue order makes competing functional groups independent of addition order.
            var partners = new List<string>();
            foreach (var pair in grams)
                if (pair.Value > 0) partners.Add(pair.Key);
            partners.Sort(StringComparer.Ordinal);
            foreach (var sample in OrganicLabChemistry.Samples)
            {
                if (!grams.TryGetValue(sample.Chemical.Id, out var mass) || mass <= 0) continue;
                foreach (var id in partners)
                {
                    if (id == sample.Chemical.Id) continue;
                    var partner = RuntimeChemicalRegistry.GetChemical(id);
                    if (partner == null) continue;
                    reaction = Pair(sample, partner, context.Environment.TemperatureC);
                    if (reaction != null) return true;
                }
            }
            return false;
        }

        private static ReactionDefinition Pair(OrganicSample s, ChemicalDefinition b, float temperature)
        {
            var f = s.formula;
            var baseReagent = b.Id == "sodium-hydroxide" || b.Id == "potassium-hydroxide";
            if (baseReagent && (s.Has("CarboxylicAcid") || s.Has("Ester"))) return Alkaline(s, b);
            var alcohol = OrganicLabChemistry.GetSample(b.Id);
            if (s.Has("CarboxylicAcid") && alcohol != null && alcohol.Has("Alcohol")
                && !string.IsNullOrEmpty(alcohol.alkylFragment))
            {
                // One terminal carboxyl and one OH per extent, including polyfunctional samples.
                var ester = s.structuralFormula.Substring(0, s.structuralFormula.Length - 1)
                    + alcohol.alkylFragment;
                return Make(s, b, "esterification", "Este hóa Fischer", "Fischer esterification",
                    s.structuralFormula + " + " + alcohol.structuralFormula + " ⇌ " + ester + " + H₂O",
                    ester, s.molarMass + b.MolarMass - 18.015, ReactionEffect.Colour, "#F5E8BA",
                    "Mô hình minh họa lớp este có hương trái cây. Phản ứng thuận nghịch.",
                    "The model shows a fruity ester layer. The reaction is reversible.",
                    minimum: 60, catalyst: "sulfuric-acid");
            }
            if (s.Has("AminoAcid") && (b.Id == "hydrochloric-acid" || b.Id == "sodium-hydroxide"))
            {
                var salt = baseReagent ? Change(f, 'H', -1) + "Na" : Change(f, 'H', 1) + "Cl";
                return Make(s, b, "amphoteric", "Axit amin lưỡng tính", "Amphoteric amino acid",
                    f + (baseReagent ? " + NaOH → " : " + HCl → ") + salt + (baseReagent ? " + H₂O" : ""),
                    salt, s.molarMass + (baseReagent ? 21.982 : 36.461), ReactionEffect.Heat, "#EAF6F8",
                    baseReagent ? "Axit amin nhường proton, tạo muối natri." : "Axit amin nhận proton, tạo muối clorua.",
                    baseReagent ? "The amino acid loses a proton, forming a sodium salt." : "Protonation gives a chloride salt.");
            }

            var key = ChemicalOpticalCatalog.FormulaKey(b.Formula);
            if (key == "Cu(OH)2")
            {
                if (Reducing(s) && (temperature >= 70 || !s.Has("Polyol")))
                    return Make(s, b, "fehling", "Thử đường khử", "Fehling-type reduction",
                        f + " + 2Cu(OH)₂ → " + Change(f, 'O', 1) + " + Cu₂O↓ + 2H₂O",
                        "Cu₂O", 143.091, ReactionEffect.Precipitate, "#B74923",
                        "Cu(II) bị khử, tạo kết tủa Cu₂O đỏ gạch.", "Reduction of Cu(II) gives brick-red Cu₂O.",
                        countB: 2, minimum: 70);
                if (s.Has("Polyol"))
                {
                    var complex = "[Cu(" + Change(f, 'H', -1) + ")₂]";
                    return Make(s, b, "chelation", "Tạo phức đồng–polyol", "Copper–polyol chelation",
                        "2" + f + " + Cu(OH)₂ → " + complex + " + 2H₂O", complex,
                        2 * s.molarMass + 63.546 - 2.016, ReactionEffect.Colour, "#154BC9",
                        "Phức đồng–polyol có màu xanh lam đậm.", "A deep royal-blue copper–polyol complex forms.", countA: 2);
                }
            }
            if (Reducing(s) && b.Id == "silver-nitrate")
                return Make(s, b, "tollens", "Tráng bạc", "Tollens silver mirror",
                    f + " + 2AgNO₃ + 3NH₃ + H₂O → " + Change(Change(f, 'O', 1), 'H', -1)
                        + "NH₄ + 2Ag↓ + 2NH₄NO₃", "Ag", 215.7364, ReactionEffect.Precipitate, "#C6CED5",
                    "Bạc kim loại phủ thành bình như gương.", "Metallic silver coats the vessel like a mirror.",
                    countB: 2, minimum: 50, additional: "ammonia");

            if (b.Id == "potassium-permanganate" && (s.Has("Alkene") || s.Has("Enediol")))
            {
                var enediol = s.Has("Enediol");
                var oxidized = enediol ? Change(f, 'H', -2) : Change(Change(f, 'O', 2), 'H', 2);
                return Make(s, b, "baeyer", "Oxi hóa bằng pemanganat", "Permanganate oxidation",
                    "3" + f + " + 2KMnO₄" + (enediol ? "" : " + 4H₂O") + " → 3" + oxidized
                        + " + 2MnO₂↓ + 2KOH" + (enediol ? " + 2H₂O" : ""),
                    "MnO₂", 173.872, ReactionEffect.Precipitate, "#784226",
                    "Màu tím nhạt dần, xuất hiện MnO₂ nâu.", "Purple fades as brown MnO₂ precipitates.", 3, 2);
            }
            if (s.Has("Enediol") && key == "I2")
            {
                var oxidized = Change(f, 'H', -2);
                return Make(s, b, "iodine", "Khử iốt", "Iodine reduction",
                    f + " + I₂ → " + oxidized + " + 2HI", oxidized, s.molarMass - 2.016,
                    ReactionEffect.Colour, "#EAF6F8", "Vitamin C làm mất màu nâu của iốt.", "Vitamin C discharges the brown iodine colour.");
            }
            if (s.Has("Phenol") && b.Id == "iron-chloride")
            {
                var complex = "[Fe(" + Change(f, 'H', -1) + ")₃]";
                return Make(s, b, "phenolate", "Phức phenolat sắt(III)", "Ferric phenolate",
                    "3" + f + " + FeCl₃ → " + complex + " + 3HCl", complex, 55.845 + 3 * (s.molarMass - 1.008),
                    ReactionEffect.Colour, "#693EA7", "Phức phenolat sắt(III) có màu tím.", "A violet ferric phenolate complex forms.", 3);
            }
            return null;
        }

        private static ReactionDefinition Alkaline(OrganicSample s, ChemicalDefinition b)
        {
            bool potassium = b.Id == "potassium-hydroxide";
            var metal = potassium ? "K" : "Na";
            var hydroxide = metal + "OH";
            if (s.Has("Ester"))
            {
                int split = s.structuralFormula.IndexOf("COO", StringComparison.Ordinal) + 3;
                var salt = s.structuralFormula.Substring(0, split) + metal;
                var alcohol = s.alcoholProduct;
                return Make(s, b, "saponification", "Thủy phân este trong kiềm", "Alkaline ester hydrolysis",
                    s.structuralFormula + " + " + hydroxide + " → " + salt + " + " + alcohol,
                    salt, s.molarMass + b.MolarMass - s.alcoholMass, ReactionEffect.Heat, "#E7EEE7",
                    "Este tạo muối cacboxylat và ancol.", "The ester yields a carboxylate and an alcohol.", minimum: 55);
            }
            bool soap = s.Has("FattyAcid");
            var product = s.salt.Replace("Na", metal);
            string count = s.protons == 1 ? "" : s.protons.ToString();
            return Make(s, b, soap ? "soap" : "neutralization",
                soap ? "Tạo xà phòng" : "Trung hòa axit", soap ? "Soap formation" : "Acid neutralization",
                s.formula + " + " + count + hydroxide + " → " + product + " + " + count + "H₂O",
                product, s.molarMass + s.protons * (b.MolarMass - 18.015), ReactionEffect.Heat, "#E8EFE8",
                soap ? "Axit béo tạo xà phòng và nước." : "Trung hòa tỏa nhiệt, tạo muối và nước.",
                soap ? "Fatty acid neutralization forms soap and water." : "Neutralization releases heat, forming salt and water.",
                countB: s.protons, minimum: soap ? 55 : float.NegativeInfinity);
        }

        // Molecular formula arithmetic only; do not apply to condensed structures.
        private static string Change(string formula, char element, int delta)
        {
            var raw = ChemicalOpticalCatalog.FormulaKey(formula);
            var pattern = element + @"(?![a-z])([0-9]*)";
            if (!Regex.IsMatch(raw, pattern))
            {
                if (delta <= 0) throw new InvalidOperationException("Missing element in " + formula);
                return ChemicalFormulaFormatter.FormatFormula(raw + element + (delta == 1 ? "" : delta.ToString()));
            }
            raw = Regex.Replace(raw, pattern, m =>
            {
                int n = (int.TryParse(m.Groups[1].Value, out int value) ? value : 1) + delta;
                return n == 0 ? "" : element.ToString() + (n == 1 ? "" : n.ToString());
            });
            return ChemicalFormulaFormatter.FormatFormula(raw);
        }

        private static ReactionDefinition Make(OrganicSample s, ChemicalDefinition b, string family, string vi, string en,
            string equation, string product, double mass, ReactionEffect effect, string color, string observationVi,
            string observationEn, int countA = 1, int countB = 1, float minimum = float.NegativeInfinity,
            string catalyst = null, string additional = null)
        {
            string id = s.Chemical.Id + "-" + family + "-" + b.Id;
            if (!Rules.TryGetValue(id, out var rule))
            {
                rule = new Rule
                {
                    Family = family, LabelEn = en, ObservationEn = observationEn, Generated = true,
                    Conditions = new ReactionConditionProfile
                    {
                        ReactionId = id, MinimumTemperatureC = minimum, RequiredCatalystId = catalyst,
                        AdditionalReagentId = additional, MinimumMolesPerMoleB = additional == null ? 0 : 2
                    }
                };
                Rules.Add(id, rule);
            }
            return new ReactionDefinition(id, vi, s.Chemical.Id, countA, b.Id, countB,
                ChemicalFormulaFormatter.FormatEquation(equation), product, mass, .9f, effect, color,
                effect == ReactionEffect.Heat ? 3f : 0f, false, observationVi,
                "Thu gom chất thải theo nhóm hóa chất.") { OrganicRule = rule };
        }

        public static void ValidateOrThrow()
        {
            ChemicalFormulaFormatter.ValidateOrThrow();
            const string p = "organic-lab-";
            ReactionOutcome Check(string family, float temp, params string[] ids)
            {
                var additions = Array.ConvertAll(ids, id => new VesselAddition(id, 2));
                var result = ReactionSimulator.Evaluate(additions, LabStation.Workbench, temp);
                if (family == "blocked" ? result.Status != ReactionStatus.Blocked :
                    result.Status != ReactionStatus.Reaction || result.RuleFamily != family || !result.OrganicLab
                    || result.CanCollectProduct || result.EstimatedProductGrams <= 0)
                    throw new InvalidOperationException("Organic rule: " + string.Join(", ", ids) + " expected " + family);
                return result;
            }

            foreach (var sample in OrganicLabChemistry.Samples)
            {
                if (!sample.Has("CarboxylicAcid")) continue;
                foreach (var reagent in new[] { "bicarbonate", "carbonate" })
                {
                    var gas = Check("carbonate", 24, sample.Chemical.Id, p + reagent);
                    if (gas.ReleasedGasGrams <= 0 || gas.Effect != ReactionEffect.Gas)
                        throw new InvalidOperationException(gas.Equation);
                }
            }
            foreach (var pair in new[] { ("sucrose", "sucrase"), ("lactose", "lactase"), ("maltose", "maltase") })
            {
                var wrong = pair.Item2 == "lactase" ? "maltase" : "lactase";
                Check("blocked", 24, p + pair.Item1, p + "water", p + wrong);
                var hydrolysis = Check("hydrolysis", 24, p + pair.Item1, p + "water", p + pair.Item2);
                if (string.IsNullOrEmpty(hydrolysis.ArrowConditionBottom))
                    throw new InvalidOperationException("Missing enzyme annotation.");
            }
            var acid = Check("neutralization", 24, "potassium-hydroxide", p + "citric");
            Check("blocked", 60, p + "acetic", p + "ethanol");
            Check("blocked", 59, p + "acetic", p + "ethanol", "sulfuric-acid");
            var ester = Check("esterification", 60, p + "acetic", p + "ethanol", "sulfuric-acid");
            Check("blocked", 54, p + "ethyl-acetate", "sodium-hydroxide");
            Check("saponification", 55, p + "ethyl-acetate", "sodium-hydroxide");
            Check("soap", 55, p + "oleic", "potassium-hydroxide");
            Check("chelation", 24, p + "glycerol", Copper.Id);
            Check("chelation", 69, p + "glucose", Copper.Id);
            var copper = Check("fehling", 70, p + "glucose", Copper.Id);
            Check("blocked", 49, p + "vanillin", "silver-nitrate", "ammonia");
            Check("blocked", 50, p + "glucose", "silver-nitrate");
            var mirror = Check("tollens", 50, p + "glucose", "silver-nitrate", "ammonia");
            var alkene = Check("baeyer", 24, p + "limonene", "potassium-permanganate");
            Check("baeyer", 24, p + "ascorbic", "potassium-permanganate");
            Check("iodine", 24, p + "ascorbic", Iodine.Id);
            Check("phenolate", 24, p + "eugenol", "iron-chloride");
            Check("amphoteric", 24, p + "glycine", "hydrochloric-acid");
            Check("amphoteric", 24, p + "glycine", "sodium-hydroxide");
            var staged = ReactionSimulator.Evaluate(new[] { new VesselAddition(p + "glucose", 2),
                new VesselAddition("copper-sulfate", 2), new VesselAddition("sodium-hydroxide", 2) }, LabStation.Workbench, 70);
            var unsupported = ReactionSimulator.Evaluate(new[] { new VesselAddition(p + "caffeine", 1),
                new VesselAddition(p + "glucose", 1) }, LabStation.Workbench, 24);
            if (unsupported.Status != ReactionStatus.NoMatch || ester.ArrowConditionTop != "t° ≥ 60 °C"
                || !alkene.Equation.Contains("C₁₀H₁₈O₂") || acid.Reaction.CoefficientB != 3 || !acid.Equation.Contains("K₃") || !ester.FormsOrganicLayer
                || !ester.IsReversible || ester.Reaction.ProductFormula != "CH₃COOC₂H₅" || !mirror.FormsSilverMirror
                || copper.Reaction.CoefficientB != 2 || !copper.Equation.Contains("Cu₂O↓")
                || staged.Reaction?.Id != "copper-hydroxide" || staged.OrganicFollowUp?.RuleFamily != "fehling")
                throw new InvalidOperationException("Organic stoichiometry, presentation or precedence failed.");
        }
    }
}
