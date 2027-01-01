using System;
using System.Collections.Generic;
using UnityEngine;

namespace ChemistryLab.Desktop.Editor
{
    internal static class ReactionOpticalValidation
    {
        public static void ValidateCatalog()
        {
            foreach (var chemical in DesktopChemistryDatabase.AllChemicals)
            {
                var profile = ChemicalOpticalCatalog.Resolve(chemical);
                CheckChemical(profile, chemical.Id);
                Require(profile.Confidence == CompoundConfidence.Reviewed && profile.Phase == chemical.Phase, chemical.Id);
            }
            var formulas = new HashSet<string>(StringComparer.Ordinal);
            var reviewed = 0;
            foreach (var compound in CompoundGenerationMatrix.GeneratedCompounds)
            {
                var profile = ChemicalOpticalCatalog.Resolve(compound);
                CheckChemical(profile, compound.Coordinate);
                Require(profile.Phase == compound.Phase && profile.Solubility == compound.Solubility, compound.Coordinate);
                if (compound.Confidence == CompoundConfidence.Reviewed)
                {
                    Require(profile.Confidence == CompoundConfidence.Reviewed, compound.Coordinate);
                    reviewed++;
                }
                formulas.Add(compound.Formula);
            }
            Require(formulas.Count == CompoundGenerationMatrix.UniqueFormulaCount
                && reviewed == CompoundGenerationMatrix.ReviewedCompoundCount, "matrix coverage");
            foreach (var gas in new[] { "H₂", "O₂", "CO", "CO₂", "H₂S", "SO₂", "NH₃", "HCl", "NO" })
            {
                var profile = ChemicalOpticalCatalog.ResolveFormula(gas, ChemicalPhase.Gas);
                CheckChemical(profile, gas);
                Require(profile.Airborne.Appearance == AirborneAppearance.Invisible
                    && profile.Airborne.Visibility == 0f, gas + " colourless gas");
            }
            foreach (var gas in new[] { "NO₂", "Cl₂", "Br₂", "I₂" })
            {
                var profile = ChemicalOpticalCatalog.ResolveFormula(gas, ChemicalPhase.Gas);
                CheckChemical(profile, gas);
                Require(profile.Airborne.Appearance == AirborneAppearance.ColouredGas
                    && profile.Airborne.Visibility > 0f && profile.Airborne.RelativeDensity > 1f, gas + " reviewed gas");
            }
            Require(ChemicalOpticalCatalog.ResolveFormula("NH₄Cl", ChemicalPhase.Solid)
                .Airborne.Appearance == AirborneAppearance.SolidAerosol, "NH4Cl solid aerosol");
            var ammine = ChemicalOpticalCatalog.ResolveFormula("[Cu(NH₃)₄]²⁺", ChemicalPhase.Aqueous);
            Require(ammine.SolutionColor.b > ammine.SolutionColor.r * 2f, "copper ammine optics");
        }

        public static void ValidateRedox()
        {
            var cases = new[]
            {
                ("redox-permanganate-peroxide", "potassium-permanganate", "hydrogen-peroxide", "sulfuric-acid", .100d, 24f, false),
                ("redox-permanganate-chloride", "potassium-permanganate", "hydrochloric-acid", null, .100d, 24f, true),
                ("redox-permanganate-iodide", "potassium-permanganate", "potassium-iodide", "sulfuric-acid", .100d, 24f, false),
                ("redox-peroxide-iodide", "hydrogen-peroxide", "potassium-iodide", "sulfuric-acid", .100d, 24f, false),
                ("redox-copper-nitric-dilute", "copper", "nitric-acid", null, .100d, 24f, false),
                ("redox-copper-nitric-concentrated", "copper", "nitric-acid", null, .010d, 24f, true),
                ("redox-copper-sulfuric", "copper", "sulfuric-acid", null, .010d, 80f, false),
                ("redox-permanganate-iron-two", "potassium-permanganate", "iron-sulfate", "sulfuric-acid", .100d, 24f, false)
            };
            Require(cases.Length == RedoxReactionEngine.RuleCount, "redox fixture coverage");
            foreach (var (id, a, b, acid, volume, temperature, plume) in cases)
            {
                var additions = new List<VesselAddition> { new VesselAddition(a, 6d), new VesselAddition(b, 12d) };
                if (acid != null) additions.Add(new VesselAddition(acid, 10d));
                var result = ReactionSimulator.Evaluate(additions, LabStation.FumeHood, new ReactionEnvironment(temperature, volume));
                Require(result.Status == ReactionStatus.Reaction && result.IsRedox && result.Reaction.Id == id, id);
                ValidateOutcome(result.VisualProfile, id);
                Require(result.VisualProfile.Gas.GasVisiblePlume == plume, id + " gas visibility");
            }
        }

        public static void ValidateDynamic(ReactionDefinition reaction, IReadOnlyDictionary<string, double> mixture)
        {
            var a = DesktopChemistryDatabase.GetChemical(reaction.ReactantA);
            var b = DesktopChemistryDatabase.GetChemical(reaction.ReactantB);
            var molesA = mixture[a.Id] / a.MolarMass;
            var molesB = mixture[b.Id] / b.MolarMass;
            var mass = Math.Min(molesA / reaction.CoefficientA, molesB / reaction.CoefficientB) * reaction.ProductMolarMass;
            var sample = new ReactionOutcome
            {
                Status = ReactionStatus.Reaction, Reaction = reaction, GeneratedByRule = true,
                Equation = reaction.Equation, Effect = reaction.Effect, TemperatureC = 24f + reaction.TemperatureDelta,
                RateMultiplier = 1f, VolumeLitres = .100d, TheoreticalProductGrams = mass,
                EstimatedProductGrams = mass * reaction.YieldFraction, TotalConcentrationMolar = (molesA + molesB) * 10d
            };
            var profile = ReactionVisualResolver.Resolve(sample,
                new[] { new VesselAddition(a.Id, mixture[a.Id]), new VesselAddition(b.Id, mixture[b.Id]) });
            ValidateOutcome(profile, reaction.Id);
            Require(sample.Effect != ReactionEffect.Precipitate || profile.Precipitates.Count > 0, reaction.Id + " precipitate");
            Require(sample.Effect != ReactionEffect.Gas || profile.Gas.HasBubbles, reaction.Id + " bubbles");
        }

        public static void ValidateOutcome(ReactionVisualProfile profile, string context)
        {
            Require(profile != null, context);
            var solution = profile.Solution;
            Require(Valid(solution.StartColor) && Valid(solution.EndColor) && Valid(solution.BeforePourColor)
                && Valid(solution.SecondaryColor) && Valid(solution.Absorbance) && Valid(solution.StartAbsorbance)
                && Unit(solution.StartLayerFraction) && Unit(solution.EndLayerFraction)
                && Valid(solution.EndLayerColor) && Valid(solution.EndLayerAbsorbance)
                && Unit(solution.Turbidity) && Unit(solution.ResidualTurbidity)
                && Finite(solution.Viscosity) && solution.Viscosity >= 1f && Unit(solution.RefractiveHighlight), context + " liquid");
            foreach (var deposit in profile.Precipitates)
                Require(Valid(deposit.Color) && deposit.Morphology != PrecipitateMorphology.None
                    && Positive(deposit.SettlingSpeed) && Positive(deposit.LayerThickness)
                    && Unit(deposit.Turbidity) && Unit(deposit.Redissolution), context + " precipitate");
            foreach (var solid in profile.Solids)
                Require(Valid(solid.Compound.SolidColor) && Positive(solid.Grams)
                    && Unit(solid.RemainingFraction) && (solid.Coating == null || Valid(solid.Coating.SolidColor)), context + " solid");
            var gas = profile.Gas;
            Require(Valid(gas.Plume.Color) && Unit(gas.Plume.Visibility) && Positive(gas.Plume.RelativeDensity)
                && Finite(gas.BubbleRate) && Positive(gas.BubbleDiameter) && Positive(gas.RiseSpeed) && Unit(gas.Foam)
                && (!gas.GasVisiblePlume || gas.Plume.Appearance != AirborneAppearance.Invisible), context + " gas");
            var thermal = profile.Thermal;
            Require(Finite(thermal.StartTemperature) && Finite(thermal.PeakTemperature) && Unit(thermal.Glow)
                && Unit(thermal.Condensation) && Unit(thermal.Haze) && Unit(thermal.Convection), context + " thermal");
        }

        public static void ValidatePhaseSeparation()
        {
            var copper = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition("iron", 10d), new VesselAddition("copper-sulfate", 10d)
            }, LabStation.Workbench, 24f).VisualProfile;
            var iron = copper.Solids[0];
            Require(copper.Solution.StartColor.b > copper.Solution.StartColor.r
                && copper.Solution.EndColor.g > copper.Solution.EndColor.r
                && copper.Solution.EndColor.g > copper.Solution.EndColor.b
                && iron.Compound.Formula == "Fe" && iron.RemainingFraction > 0f && iron.RemainingFraction < 1f
                && iron.Coating?.Formula == "Cu" && iron.Coating.SolidColor.r > iron.Coating.SolidColor.b, "Fe/Cu phase separation");
            var gel = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition("copper-sulfate", 10d), new VesselAddition("sodium-hydroxide", 10d)
            }, LabStation.Workbench, 24f).VisualProfile;
            Require(gel.Precipitates.Count == 1 && gel.Precipitates[0].Morphology == PrecipitateMorphology.Gelatinous
                && gel.Precipitates[0].Color.b > gel.Precipitates[0].Color.r
                && gel.Solution.EndColor == Color.white, "Cu hydroxide phase separation");
            var amphoteric = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition("aluminium-chloride", 2d), new VesselAddition("sodium-hydroxide", 10d)
            }, LabStation.Workbench, 24f).VisualProfile;
            Require(amphoteric.Precipitates.Count == 1 && amphoteric.Precipitates[0].Redissolution > .95f,
                "reviewed aluminium hydroxide redissolution");
            var gas = ReactionSimulator.Evaluate(new[]
            {
                new VesselAddition("calcium-carbonate", 10d), new VesselAddition("hydrochloric-acid", 10d)
            }, LabStation.FumeHood, 24f).VisualProfile;
            Require(gas.Gas.SurfaceNucleation && !gas.Gas.GasVisiblePlume && gas.Solids[0].RemainingFraction < .001f,
                "carbonate bubbles originate on dissolving solid");
        }

        public static void ValidateOrganicOptics()
        {
            const string p = "organic-lab-";
            Color Sample(string id)
            {
                var sample = ReactionSimulator.Evaluate(new[] { new VesselAddition(p + id, 2d) },
                    LabStation.Workbench, 24f);
                return sample.VisualProfile.Solution.StartColor;
            }

            var yellow = Sample("curcumin");
            var orange = Sample("beta-carotene");
            var green = Sample("riboflavin");
            Require(yellow.r > .9f && yellow.g > .65f && yellow.g < yellow.r && yellow.b < .2f, "curcumin yellow");
            Require(orange.r > .9f && orange.g > .15f && orange.g < .5f && orange.b < .2f, "beta-carotene orange-red");
            Require(green.g > .9f && green.g > green.r && green.r > .65f && green.b < .3f, "riboflavin yellow-green");
            Require(Sample("ethanol") == Color.white, "clear ethanol");

            ReactionVisualProfile Resolve(string family, float temperature, params VesselAddition[] additions)
            {
                var result = ReactionSimulator.Evaluate(additions, LabStation.Workbench, temperature);
                Require(result.Status == ReactionStatus.Reaction && result.RuleFamily == family, family);
                ValidateOutcome(result.VisualProfile, family);
                return result.VisualProfile;
            }

            var ester = Resolve("esterification", 70f, new VesselAddition(p + "acetic", 6d),
                new VesselAddition(p + "ethanol", 5d), new VesselAddition("sulfuric-acid", 1d)).Solution;
            Require(ester.StartLayerFraction == 0f && ester.EndLayerFraction > 0f && ester.EndLayerFraction < .5f
                && ester.EndColor == Color.white && ester.EndLayerColor.r > ester.EndLayerColor.b
                && ester.EndLayerAbsorbance.z > ester.EndLayerAbsorbance.x, "straw ester over clear solution");

            var glucose = new VesselAddition(p + "glucose", 2d);
            var reduction = Resolve("fehling", 75f, glucose, new VesselAddition("copper-hydroxide", 2d));
            Require(reduction.Precipitates.Count == 1 && reduction.Precipitates[0].Compound.Formula == "Cu2O"
                && reduction.Precipitates[0].Color.r > 2f * reduction.Precipitates[0].Color.g, "brick-red Cu2O");
            var silver = Resolve("tollens", 60f, glucose, new VesselAddition("silver-nitrate", 2d),
                new VesselAddition("ammonia", 2d));
            Require(silver.SilverMirror && silver.Precipitates.Count == 0, "Ag on glass only");

            // Keep the coloured inorganic reagent limiting so excess reagent cannot mask the endpoint.
            var oxidation = Resolve("baeyer", 24f, new VesselAddition(p + "limonene", 3d),
                new VesselAddition("potassium-permanganate", 2d));
            var purple = oxidation.Solution.StartColor;
            Require(purple.b > purple.g && purple.r > purple.g && oxidation.Solution.EndColor.g > purple.g + .3f
                && oxidation.Precipitates.Count == 1 && oxidation.Precipitates[0].Compound.Formula == "MnO2",
                "purple permanganate fades and MnO2 settles");
            var brown = oxidation.Precipitates[0].Color;
            Require(brown.r > brown.g && brown.g > brown.b && brown.r < .65f, "brown MnO2");
            var complex = Resolve("phenolate", 24f, new VesselAddition(p + "eugenol", 6d),
                new VesselAddition("iron-chloride", 1.6d)).Solution;
            Require(complex.StartColor.r > complex.StartColor.b && complex.EndColor.b > complex.EndColor.r + .1f
                && complex.EndColor.r > complex.EndColor.g && complex.EndColor.g < complex.StartColor.g - .2f,
                "amber iron chloride becomes violet ferric phenolate");
        }

        private static void CheckChemical(ChemicalOpticalProfile profile, string context)
        {
            Require(profile != null && !string.IsNullOrWhiteSpace(profile.Formula)
                && Valid(profile.SolidColor) && Valid(profile.SolutionColor) && Valid(profile.Airborne.Color)
                && Positive(profile.MolarMass) && Positive(profile.DensityKgM3)
                && Finite(profile.MolarAbsorption) && profile.MolarAbsorption >= 0f
                && profile.RelativeViscosity >= 1f && Unit(profile.RefractiveHighlight)
                && (profile.Phase != ChemicalPhase.Gas || profile.Confidence == CompoundConfidence.Reviewed
                    || profile.Airborne.Appearance == AirborneAppearance.Invisible), context);
        }

        private static void Require(bool condition, string context)
        {
            if (!condition) throw new InvalidOperationException("Optical validation failed: " + context);
        }

        private static bool Valid(Color value) => Unit(value.r) && Unit(value.g) && Unit(value.b) && Positive(value.a);
        private static bool Valid(Vector3 value) => Finite(value.x) && Finite(value.y) && Finite(value.z)
            && value.x >= 0f && value.y >= 0f && value.z >= 0f;
        private static bool Unit(float value) => value >= 0f && value <= 1f;
        private static bool Positive(double value) => value > 0d && !double.IsInfinity(value);
        private static bool Finite(float value) => !float.IsNaN(value) && !float.IsInfinity(value);
    }
}
