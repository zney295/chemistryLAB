using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    /// <summary>Bounded teaching reactions evaluated after the original resolution tiers.</summary>
    public static class ExtendedSynthesisEngine
    {
        private sealed class Rule
        {
            public string Id, Input, PartnerId, Equation, Product, Swatch, Observation;
            public double Coefficient = 1d, ProductMass;
            public float HeatGate = float.NegativeInfinity;
            public bool HydroxideExcess, Hood;
            public ReactionEffect Effect;
        }

        private static readonly Rule[] Rules =
        {
            new Rule { Id = "extended-copper-hydroxide-oxide", Input = "Cu(OH)2",
                Equation = "Cu(OH)₂ → CuO↓ + H₂O↑", Product = "CuO", ProductMass = 79.545,
                HeatGate = 105f, Effect = ReactionEffect.Precipitate, Swatch = "#292727",
                Observation = "Chất rắn chuyển từ xanh sang đen; hơi nước thoát ra." },
            new Rule { Id = "extended-copper-carbonate-oxide", Input = "CuCO3",
                Equation = "CuCO₃ → CuO↓ + CO₂↑", Product = "CuO", ProductMass = 79.545,
                HeatGate = 225f, Effect = ReactionEffect.Precipitate, Swatch = "#292727", Hood = true,
                Observation = "Cặn chuyển đen và bọt CO₂ thoát ra." },
            new Rule { Id = "extended-aluminate", Input = "Al(OH)3", PartnerId = "sodium-hydroxide",
                HydroxideExcess = true, Equation = "Al(OH)₃ + NaOH → Na[Al(OH)₄]",
                Product = "Na[Al(OH)₄]", ProductMass = 118.002, Swatch = "#F3F4F1",
                Effect = ReactionEffect.Colour, Observation = "Gel trắng tan trong môi trường kiềm dư." },
            new Rule { Id = "extended-zincate", Input = "Zn(OH)2", PartnerId = "sodium-hydroxide", Coefficient = 2d,
                HydroxideExcess = true, Equation = "Zn(OH)₂ + 2NaOH → Na₂[Zn(OH)₄]",
                Product = "Na₂[Zn(OH)₄]", ProductMass = 179.388, Swatch = "#F3F4F1",
                Effect = ReactionEffect.Colour, Observation = "Kết tủa trắng tan trong môi trường kiềm dư." }
        };

        public static bool TryResolve(IReadOnlyDictionary<string, double> inputs, out ReactionDefinition reaction)
        {
            reaction = null;
            foreach (var rule in Rules)
            {
                if (inputs.Count != (rule.PartnerId == null ? 1 : 2)) continue;
                foreach (var pair in inputs)
                {
                    var chemical = RuntimeChemicalRegistry.GetChemical(pair.Key);
                    if (pair.Value <= 0d || chemical == null || ChemicalOpticalCatalog.FormulaKey(chemical.Formula) != rule.Input
                        || rule.PartnerId != null && (!inputs.TryGetValue(rule.PartnerId, out var partnerMass) || partnerMass <= 0d))
                        continue;
                    reaction = new ReactionDefinition(rule.Id, rule.Product, pair.Key, 1d, rule.PartnerId,
                        rule.Coefficient, rule.Equation, rule.Product, rule.ProductMass, .93f, rule.Effect,
                        rule.Swatch, 0f, rule.Hood, rule.Observation, "Thu gom sản phẩm vào ngăn chất thải phù hợp.")
                    {
                        AirborneByproductFormula = rule.Hood ? "CO₂" : null,
                        AirborneGramsPerExtent = rule.Hood ? 44.009d : 0d
                    };
                    return true;
                }
            }
            return false;
        }

        internal static ReactionConditionProfile ConditionsFor(ReactionDefinition reaction)
        {
            foreach (var rule in Rules)
                if (rule.Id == reaction.Id)
                    return new ReactionConditionProfile
                    {
                        ReactionId = rule.Id, MinimumTemperatureC = rule.HeatGate, BaseCompletionSeconds = 12f
                    };
            return null;
        }

        internal static bool RequiresExcessBase(ReactionDefinition reaction)
        {
            foreach (var rule in Rules)
                if (rule.Id == reaction.Id) return rule.HydroxideExcess;
            return false;
        }

        internal static string EnglishObservation(string id)
        {
            switch (id)
            {
                case "extended-copper-hydroxide-oxide": return "The blue solid turns black as water vapour leaves.";
                case "extended-copper-carbonate-oxide": return "A black residue remains as carbon dioxide is released.";
                case "extended-aluminate":
                case "extended-zincate": return "The white precipitate dissolves in excess base.";
                default: return null;
            }
        }
    }
}
