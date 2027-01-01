using System;
using System.Collections.Generic;
using System.Globalization;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    public readonly struct SolutionOpticalState
    {
        public readonly Color StartColor, EndColor, BeforePourColor, SecondaryColor;
        public readonly Vector3 StartAbsorbance, Absorbance, BeforePourAbsorbance, SecondaryAbsorbance;
        public readonly float Turbidity, ResidualTurbidity, Viscosity, RefractiveHighlight;
        public readonly float StartLayerFraction, EndLayerFraction;
        internal readonly SolutionSample StartLayer, EndLayer;
        public Color EndLayerColor => EndLayer.Color;
        public Vector3 EndLayerAbsorbance => EndLayer.Absorbance;

        internal SolutionOpticalState(SolutionSample start, SolutionSample end,
            SolutionSample beforePour, SolutionSample incoming, float turbidity,
            SolutionSample startLayer, SolutionSample endLayer, float startFraction, float endFraction)
        {
            StartLayer = startLayer;
            EndLayer = endLayer;
            StartLayerFraction = Mathf.Clamp01(startFraction);
            EndLayerFraction = Mathf.Clamp01(endFraction);
            StartColor = start.Color;
            EndColor = end.Color;
            BeforePourColor = beforePour.Color;
            SecondaryColor = incoming.Color;
            StartAbsorbance = start.Absorbance;
            Absorbance = end.Absorbance;
            BeforePourAbsorbance = beforePour.Absorbance;
            SecondaryAbsorbance = incoming.Absorbance;
            Turbidity = Mathf.Clamp01(Mathf.Max(start.Scatter, turbidity));
            ResidualTurbidity = end.Scatter;
            Viscosity = start.Viscosity;
            RefractiveHighlight = start.RefractiveHighlight;
        }
    }

    internal struct SolutionSample
    {
        public Color Color;
        public Vector3 Absorbance;
        public float Scatter, Viscosity, RefractiveHighlight;
    }

    public readonly struct PrecipitateVisualState
    {
        public readonly ChemicalOpticalProfile Compound;
        public Color Color => Compound.SolidColor;
        public PrecipitateMorphology Morphology => Compound.Morphology;
        public readonly float SettlingSpeed, LayerThickness, Turbidity, Redissolution;

        internal PrecipitateVisualState(ChemicalOpticalProfile compound, float grams,
            float viscosity, float litres, float redissolution)
        {
            Compound = compound;
            // Effective aggregate diameters and wet densities are display-model parameters.
            var diameter = compound.Morphology switch
            {
                PrecipitateMorphology.Gelatinous => .00012f,
                PrecipitateMorphology.Flocculent => .00015f,
                PrecipitateMorphology.CrystallineSparkle => .000069f,
                _ => .00010f
            };
            SettlingSpeed = Mathf.Clamp(9.81f * Mathf.Max(80f, compound.DensityKgM3 - 998f)
                * diameter * diameter / (.018f * viscosity), .0019f, .078f);
            LayerThickness = Mathf.Clamp(grams / compound.DensityKgM3 / 5.1f, .00032f, .012f);
            Turbidity = Mathf.Clamp01(.12f + .42f * Mathf.Sqrt(grams / (litres * 35f)));
            Redissolution = redissolution;
        }
    }

    public readonly struct SolidReactantState
    {
        public readonly ChemicalOpticalProfile Compound, Coating;
        public readonly float Grams, RemainingFraction, CoatingGrams;
        public readonly bool Nucleates;

        internal SolidReactantState(ChemicalOpticalProfile compound, float grams, float remainingFraction,
            bool nucleates, ChemicalOpticalProfile coating, float coatingGrams)
        {
            Compound = compound;
            Grams = grams;
            RemainingFraction = remainingFraction;
            Nucleates = nucleates;
            Coating = coating;
            CoatingGrams = coatingGrams;
        }
    }

    public readonly struct GasVisualState
    {
        public readonly string Formula;
        public readonly bool HasBubbles, SurfaceNucleation, GasVisiblePlume;
        public readonly float BubbleRate, BubbleDiameter, RiseSpeed, Foam;
        public readonly AirborneOptics Plume;

        internal GasVisualState(string formula, bool hasBubbles, bool nucleates, AirborneOptics plume,
            float gasMoles, float rate, float viscosity, float temperature)
        {
            Formula = formula;
            HasBubbles = hasBubbles;
            SurfaceNucleation = hasBubbles && nucleates;
            Plume = plume;
            GasVisiblePlume = plume.Appearance != AirborneAppearance.Invisible && temperature >= plume.VisibleFromC;
            var energy = Mathf.Clamp01(.29f * Mathf.Sqrt(rate) + 1.7f * Mathf.Sqrt(gasMoles));
            BubbleRate = hasBubbles ? Mathf.Lerp(14f, nucleates ? 196f : 112f, energy) : 0f;
            BubbleDiameter = Mathf.Lerp(.0015f, .0042f, energy);
            RiseSpeed = Mathf.Lerp(.034f, .105f, energy) / Mathf.Sqrt(viscosity);
            Foam = hasBubbles ? Mathf.InverseLerp(.46f, .9f, energy) : 0f;
        }
    }

    public readonly struct ThermalVisualState
    {
        public readonly float StartTemperature, PeakTemperature, Condensation, Haze, Convection, Glow;

        internal ThermalVisualState(float peak, float delta)
        {
            StartTemperature = peak - delta;
            PeakTemperature = peak;
            var warm = Mathf.InverseLerp(75f, 112f, peak);
            var exothermic = Mathf.InverseLerp(17f, 34f, delta);
            Condensation = Mathf.Clamp01(warm * .88f + exothermic * .54f);
            Haze = Mathf.Clamp01(warm * .42f + exothermic * .16f);
            Convection = Mathf.Clamp01(warm * .58f + exothermic * .54f);
            Glow = Mathf.Clamp01(warm * .31f + exothermic * .15f);
        }
    }

    public sealed class ReactionVisualProfile
    {
        public const float MixingSeconds = 1.53f;
        public SolutionOpticalState Solution { get; internal set; }
        public IReadOnlyList<PrecipitateVisualState> Precipitates { get; internal set; }
        public IReadOnlyList<SolidReactantState> Solids { get; internal set; }
        public GasVisualState Gas { get; internal set; }
        public bool SilverMirror { get; internal set; }
        internal float StartLayerFraction => Solution.StartLayerFraction;
        internal float EndLayerFraction => Solution.EndLayerFraction;
        internal SolutionSample StartLayer => Solution.StartLayer;
        internal SolutionSample EndLayer => Solution.EndLayer;
        public ThermalVisualState Thermal { get; internal set; }
    }

    /// <summary>
    /// Projects the completed assessment into optical phases. RHS term markers identify
    /// gas and deposits, while matrix solubility and ion optics distinguish the liquid.
    /// Inputs, equations, safety and inventory all retain their original authority.
    /// </summary>
    public static class ReactionVisualResolver
    {
        private sealed class Input
        {
            public ChemicalOpticalProfile Optics;
            public double Grams, ConsumedMoles;
            public bool Catalyst;
            public double Moles => Grams / Optics.MolarMass;
            public bool HoldsSolid => Optics.Phase == ChemicalPhase.Solid && Optics.Solubility != CompoundSolubility.Soluble;
        }

        private struct OpticalMixture
        {
            private Vector3 absorbance;
            private Color weightedTint;
            private float colorWeight, viscosity, highlight, scatter, amount;

            public void Add(ChemicalOpticalProfile profile, double molarity, bool suspended = false)
            {
                var concentration = Mathf.Clamp((float)molarity, 0f, 24f);
                if (concentration <= 0f || profile.Phase == ChemicalPhase.Gas) return;
                if (suspended)
                {
                    scatter += Mathf.Clamp01(concentration * .16f) * (profile.SolidForm == ChemicalModelKind.Powder ? .42f : .06f);
                    if (profile.Solubility == CompoundSolubility.SlightlySoluble) concentration *= .035f;
                    else if (!profile.Pigment) return;
                }
                var tint = profile.DiluteSolutionColor.HasValue
                    ? Color.Lerp(profile.DiluteSolutionColor.Value, profile.SolutionColor, Mathf.InverseLerp(.07f, 1.2f, concentration))
                    : profile.SolutionColor;
                var strength = profile.MolarAbsorption * concentration;
                var linear = tint.linear;
                // Convert reference transmittance to optical depth before adding species.
                // Keep Beer-Lambert linear up to a reference-path display limit.
                // Capping all channels together preserves hue in concentrated samples.
                absorbance -= new Vector3(Mathf.Log(Mathf.Max(.003f, linear.r)),
                    Mathf.Log(Mathf.Max(.003f, linear.g)), Mathf.Log(Mathf.Max(.003f, linear.b))) * strength;
                weightedTint += tint * strength;
                colorWeight += strength;
                var viscosityScale = profile.Phase == ChemicalPhase.Liquid ? .4f : 6f;
                viscosity += concentration * (profile.RelativeViscosity - 1f)
                    * Mathf.SmoothStep(0f, 1f, concentration / viscosityScale);
                highlight += concentration * (profile.RefractiveHighlight - .62f);
                amount += concentration;
            }

            public SolutionSample Sample()
            {
                var color = colorWeight > .0001f
                    ? Color.Lerp(MatrixOpticalRules.ClearSolution, weightedTint / colorWeight, 1f - Mathf.Exp(-colorWeight * 2f))
                    : MatrixOpticalRules.ClearSolution;
                color = new Color(Mathf.Clamp01(color.r), Mathf.Clamp01(color.g), Mathf.Clamp01(color.b));
                return new SolutionSample
                {
                    Color = color,
                    Absorbance = absorbance / Mathf.Max(1f, colorWeight / 1.55f),
                    Scatter = Mathf.Clamp01(scatter),
                    Viscosity = Mathf.Clamp(1f + viscosity / (1f + amount), 1f, 18f),
                    RefractiveHighlight = Mathf.Clamp01(.62f + highlight / (1f + amount))
                };
            }
        }

        private static readonly string[] TermSeparator = { " + " };
        // Explicitly described by the reviewed observation for this reaction.
        private static readonly HashSet<string> ReviewedAmphotericObservations = new HashSet<string>(StringComparer.Ordinal)
        {
            "aluminium-hydroxide"
        };

        internal static ReactionOutcome Attach(ReactionOutcome outcome, IReadOnlyList<VesselAddition> additions)
        {
            outcome.VisualProfile = Resolve(outcome, additions);
            return outcome;
        }

        public static ReactionVisualProfile Resolve(ReactionOutcome outcome, IReadOnlyList<VesselAddition> additions)
        {
            var reaction = outcome.Status == ReactionStatus.Reaction ? outcome.Reaction : null;
            var litres = Mathf.Max(.010f, (float)outcome.VolumeLitres);
            var extent = reaction == null ? 0d : outcome.TheoreticalProductGrams / reaction.ProductMolarMass;
            var input = new Dictionary<string, Input>(StringComparer.Ordinal);
            var lastInput = additions != null && additions.Count > 0 ? additions[additions.Count - 1] : null;
            var totalMoles = 0d;
            if (additions != null)
            {
                foreach (var addition in additions)
                {
                    if (!input.TryGetValue(addition.ChemicalId, out var next))
                    {
                        var chemical = RuntimeChemicalRegistry.GetChemical(addition.ChemicalId);
                        if (chemical == null || chemical.MolarMass <= 0d) continue;
                        next = new Input { Optics = ChemicalOpticalCatalog.Resolve(chemical) };
                        input.Add(addition.ChemicalId, next);
                    }
                    var grams = Math.Max(0d, addition.Grams);
                    next.Grams += grams;
                    totalMoles += grams / next.Optics.MolarMass;
                }
            }

            var concentration = outcome.TotalConcentrationMolar > 0d ? outcome.TotalConcentrationMolar : totalMoles / litres;
            var molarityPerMole = totalMoles > 0d ? concentration / totalMoles : 1d / litres;
            var equation = reaction == null ? string.Empty : outcome.Equation ?? reaction.Equation ?? string.Empty;
            var arrow = Math.Max(equation.LastIndexOf('→'), equation.LastIndexOf('⇌'));
            var products = arrow >= 0
                ? equation.Substring(arrow + 1).Split(TermSeparator, StringSplitOptions.RemoveEmptyEntries)
                : Array.Empty<string>();
            var aqueous = false;
            var metalInput = false;
            foreach (var pair in input)
            {
                var optics = pair.Value.Optics;
                aqueous |= optics.Phase == ChemicalPhase.Aqueous || optics.Formula == "H2O";
                metalInput |= optics.Phase == ChemicalPhase.Solid && optics.SolidForm == ChemicalModelKind.Metal;
            }
            foreach (var term in products)
                aqueous |= ChemicalOpticalCatalog.FormulaKey(term) == "H2O" && !term.Contains("(g)");
            var startOil = new OpticalMixture();
            var endOil = new OpticalMixture();
            var initialOilLitres = 0f;
            var finalOilLitres = 0f;
            var silverMirror = reaction != null && outcome.FormsSilverMirror;
            var start = new OpticalMixture();
            var end = new OpticalMixture();
            var beforePour = new OpticalMixture();
            var incoming = new OpticalMixture();
            foreach (var pair in input)
            {
                var component = pair.Value;
                var molarity = component.Moles * molarityPerMole;
                var floating = aqueous && component.Optics.UpperPhase;
                if (!floating) start.Add(component.Optics, molarity, component.HoldsSolid);
                var incomingMolarity = lastInput != null && pair.Key == lastInput.ChemicalId
                    ? Math.Min(component.Moles, Math.Max(0d, lastInput.Grams) / component.Optics.MolarMass) * molarityPerMole
                    : 0d;
                if (!floating) beforePour.Add(component.Optics, molarity - incomingMolarity, component.HoldsSolid);
                incoming.Add(component.Optics, incomingMolarity * 2d, component.HoldsSolid);

                if (reaction != null)
                {
                    component.Catalyst = ReactionConditionEngine.IsCatalystParticipant(reaction, pair.Key);
                    var coefficient = pair.Key == reaction.ReactantA ? reaction.CoefficientA
                        : pair.Key == reaction.ReactantB ? reaction.CoefficientB : 0d;
                    component.ConsumedMoles = component.Catalyst ? 0d : Math.Min(component.Moles, extent * coefficient);
                }
                var remainingMoles = component.Moles - component.ConsumedMoles;
                if (floating)
                {
                    initialOilLitres += (float)component.Grams / component.Optics.DensityKgM3;
                    finalOilLitres += (float)(remainingMoles * component.Optics.MolarMass) / component.Optics.DensityKgM3;
                    startOil.Add(component.Optics, molarity);
                    endOil.Add(component.Optics, remainingMoles * molarityPerMole);
                }
                else end.Add(component.Optics, remainingMoles * molarityPerMole, component.HoldsSolid);
            }

            var startSample = start.Sample();
            var precipitates = new List<PrecipitateVisualState>();
            var solids = new List<SolidReactantState>();
            ChemicalOpticalProfile coating = null;
            var gasOptics = new AirborneOptics(AirborneAppearance.Invisible, Color.white, 1f, 0f);
            var gasFormula = string.Empty;
            var gasMoles = 0d;
            var hasBubbles = reaction != null && (outcome.Effect == ReactionEffect.Gas || outcome.ReleasedGasGrams > 0d);
            var peakTurbidity = 0f;
            if (reaction != null)
            {
                var primary = ChemicalOpticalCatalog.FormulaKey(reaction.ProductFormula);
                var released = outcome.Effect == ReactionEffect.Gas ? primary
                    : ChemicalOpticalCatalog.FormulaKey(reaction.AirborneByproductFormula);
                var primaryGas = hasBubbles && !string.IsNullOrEmpty(released)
                    ? ChemicalOpticalCatalog.ResolveFormula(released, ChemicalPhase.Gas, reaction.ProductMolarMass)
                    : null;
                if (primaryGas != null)
                {
                    gasFormula = released;
                    gasOptics = primaryGas.Airborne;
                    gasMoles = (outcome.ReleasedGasGrams > 0d ? outcome.ReleasedGasGrams : outcome.EstimatedProductGrams)
                        / Math.Max(.01d, primaryGas.MolarMass);
                }
                var observedExtent = outcome.EstimatedProductGrams / reaction.ProductMolarMass;
                if (arrow >= 0)
                {
                    foreach (var term in products)
                    {
                        var key = ChemicalOpticalCatalog.FormulaKey(term);
                        var isPrimary = key == primary;
                        var markedSolid = key == "Cu2O" || term.Contains("↓") || term.TrimEnd().EndsWith("(s)", StringComparison.Ordinal)
                            || isPrimary && outcome.Effect == ReactionEffect.Precipitate;
                        var markedGas = term.Contains("↑") || term.TrimEnd().EndsWith("(g)", StringComparison.Ordinal)
                            || isPrimary && outcome.Effect == ReactionEffect.Gas;
                        var phase = markedSolid ? ChemicalPhase.Solid : markedGas ? ChemicalPhase.Gas : ChemicalPhase.Aqueous;
                        var coeff = TermCoefficient(term);
                        var product = ChemicalOpticalCatalog.ResolveFormula(key, phase,
                            isPrimary ? reaction.ProductMolarMass / coeff : 0d, !outcome.GeneratedByRule || outcome.IsRedox);
                        var grams = Mathf.Max(0f, (float)(isPrimary ? outcome.EstimatedProductGrams
                            : (product.MolarMass > 0d ? product.MolarMass : 100d) * coeff * observedExtent));
                        if (markedGas || product.Phase == ChemicalPhase.Gas)
                        {
                            if (!hasBubbles)
                            {
                                gasMoles = coeff * observedExtent;
                                gasFormula = key;
                            }
                            hasBubbles = true;
                            if (product.Airborne.Visibility > gasOptics.Visibility)
                            {
                                gasOptics = product.Airborne;
                                gasFormula = key;
                            }
                            continue;
                        }

                        var airborne = product.Airborne;
                        var aerosol = airborne.Appearance == AirborneAppearance.SolidAerosol && input.ContainsKey("ammonia");
                        var heatedVapour = airborne.Appearance == AirborneAppearance.ColouredGas
                            && outcome.TemperatureC >= airborne.VisibleFromC;
                        if ((aerosol || heatedVapour) && airborne.Visibility > gasOptics.Visibility)
                        {
                            gasOptics = airborne;
                            gasFormula = key;
                        }

                        // ResolveFormula creates a fresh profile. Keep reaction-specific colours
                        // out of the catalogue and the separate copper follow-up preview.
                        if (isPrimary && outcome.FormsOrganicLayer)
                        {
                            var density = product.UpperPhase ? product.DensityKgM3 : 900f;
                            finalOilLitres += grams / density;
                            product.SolutionColor = reaction.ProductColour;
                            product.MolarAbsorption = 1f;
                            endOil.Add(product, 1d);
                            continue;
                        }
                        if (product.UpperPhase && aqueous)
                        {
                            finalOilLitres += grams / product.DensityKgM3;
                            endOil.Add(product, coeff * observedExtent * molarityPerMole);
                            continue;
                        }
                        if (silverMirror && key == "Ag") continue;
                        if (isPrimary && outcome.OrganicLab && outcome.Effect == ReactionEffect.Colour
                            && key.StartsWith("[", StringComparison.Ordinal) && product.MolarAbsorption == 0f)
                        {
                            product.SolutionColor = reaction.ProductColour;
                            product.MolarAbsorption = 24f;
                        }
                        if (isPrimary && outcome.RuleFamily == "baeyer") product.SolidColor = reaction.ProductColour;
                        if (markedSolid && metalInput && product.SolidForm == ChemicalModelKind.Metal)
                        {
                            coating = product;
                            continue;
                        }
                        var undissolved = product.Phase == ChemicalPhase.Solid
                            && (product.Solubility == CompoundSolubility.Insoluble
                                || product.Solubility == CompoundSolubility.SlightlySoluble)
                            && product.MolarAbsorption <= 0f;
                        if ((markedSolid || undissolved) && product.Morphology != PrecipitateMorphology.None && grams > 0f)
                        {
                            var redissolve = Redissolution(reaction, input, litres);
                            var precipitate = new PrecipitateVisualState(product, grams, startSample.Viscosity, litres, redissolve);
                            precipitates.Add(precipitate);
                            peakTurbidity += precipitate.Turbidity;
                            continue;
                        }
                        end.Add(product, coeff * observedExtent * molarityPerMole);
                    }
                }
            }

            var nucleation = false;
            foreach (var component in input.Values)
            {
                if (!component.HoldsSolid || component.Grams <= 0d) continue;
                var remaining = (float)(1d - component.ConsumedMoles / component.Moles);
                var surface = hasBubbles && (component.ConsumedMoles > 0d || component.Catalyst);
                nucleation |= surface;
                var deposit = component.ConsumedMoles > 0d && component.Optics.SolidForm == ChemicalModelKind.Metal
                    ? coating : null;
                solids.Add(new SolidReactantState(component.Optics, (float)component.Grams, Mathf.Clamp01(remaining),
                    surface, deposit, deposit != null ? (float)outcome.EstimatedProductGrams : 0f));
            }

            return new ReactionVisualProfile
            {
                SilverMirror = silverMirror,
                Solution = new SolutionOpticalState(startSample, end.Sample(), beforePour.Sample(), incoming.Sample(),
                    peakTurbidity, startOil.Sample(), endOil.Sample(), initialOilLitres / litres, finalOilLitres / litres),
                Precipitates = precipitates,
                Solids = solids,
                Gas = new GasVisualState(gasFormula, hasBubbles, nucleation, gasOptics,
                    (float)gasMoles, Mathf.Max(0f, outcome.RateMultiplier), startSample.Viscosity, outcome.TemperatureC),
                Thermal = new ThermalVisualState(outcome.TemperatureC, reaction?.TemperatureDelta ?? 0f)
            };
        }

        private static float Redissolution(ReactionDefinition reaction, Dictionary<string, Input> input, float litres)
        {
            if (!ReviewedAmphotericObservations.Contains(reaction.Id)) return 0f;
            if (!input.TryGetValue("sodium-hydroxide", out var basis) || basis.ConsumedMoles <= 0d) return 0f;
            var excess = (float)(basis.Moles - basis.ConsumedMoles);
            return Mathf.InverseLerp(.35f, .85f, excess / litres)
                * Mathf.InverseLerp(.9f, 1.5f, excess / (float)basis.ConsumedMoles);
        }

        private static int TermCoefficient(string term)
        {
            var text = term.TrimStart();
            var digits = 0;
            while (digits < text.Length && text[digits] >= '0' && text[digits] <= '9') digits++;
            return digits > 0 && int.TryParse(text.Substring(0, digits), NumberStyles.None,
                CultureInfo.InvariantCulture, out var value) ? Math.Max(1, value) : 1;
        }
    }
}
