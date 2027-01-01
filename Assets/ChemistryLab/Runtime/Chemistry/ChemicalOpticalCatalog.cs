using System;
using System.Collections.Generic;
using System.Globalization;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    public enum PrecipitateMorphology { None, Gelatinous, Flocculent, FinePowder, CrystallineSparkle }
    public enum AirborneAppearance { Invisible, ColouredGas, SolidAerosol }

    public readonly struct AirborneOptics
    {
        public readonly AirborneAppearance Appearance;
        public readonly Color Color;
        public readonly float RelativeDensity;
        public readonly float Visibility;
        public readonly float VisibleFromC;

        public AirborneOptics(AirborneAppearance appearance, Color color, float density,
            float visibility, float visibleFromC = -20f)
        {
            Appearance = appearance;
            Color = color;
            RelativeDensity = density;
            Visibility = visibility;
            VisibleFromC = visibleFromC;
        }
    }

    public sealed class ChemicalOpticalProfile
    {
        public string Formula { get; internal set; }
        public ChemicalPhase Phase { get; internal set; }
        public CompoundConfidence Confidence { get; internal set; }
        public CompoundSolubility Solubility { get; internal set; }
        public ChemicalModelKind SolidForm { get; internal set; }
        public Color SolidColor { get; internal set; }
        public Color SolutionColor { get; internal set; }
        public Color? DiluteSolutionColor { get; internal set; }
        public float MolarAbsorption { get; internal set; }
        public float RelativeViscosity { get; internal set; } = 1f;
        public float RefractiveHighlight { get; internal set; } = .62f;
        public double MolarMass { get; internal set; }
        public float DensityKgM3 { get; internal set; } = 2400f;
        internal bool Pigment { get; set; }
        internal bool UpperPhase { get; set; }
        public float Metallic { get; internal set; }
        public float Smoothness { get; internal set; } = .35f;
        public PrecipitateMorphology Morphology { get; internal set; }
        public Color SurfaceOxidationColor { get; internal set; } = Color.white;
        public float SurfaceOxidation { get; internal set; }
        public AirborneOptics Airborne { get; internal set; }
    }

    /// <summary>
    /// RGB presentation swatches, using ion identity (including oxidation state) from the
    /// canonical matrix. The coefficients are display approximations at a reference path.
    /// </summary>
    public static class MatrixOpticalRules
    {
        internal static readonly Color ClearSolution = Color.white;
        internal static readonly Color WhiteSalt = new Color(.942f, .94f, .924f);

        private static readonly Dictionary<string, (string color, float absorption)> Chromophores =
            new Dictionary<string, (string, float)>(StringComparer.Ordinal)
            {
                { "permanganate", ("#692092", 38f) },
                { "chromate", ("#F0DF2E", 12f) },
                { "dichromate", ("#EE7522", 16f) },
                { "copper-two", ("#41A7DF", 5f) },
                { "iron-two", ("#CAE7C6", 2.7f) },
                { "iron-three", ("#DDA850", 7f) },
                { "manganese-two", ("#FBEDF0", 1.3f) },
                { "chromium-three", ("#668674", 5f) },
                { "nickel-two", ("#63BE89", 5f) },
                { "cobalt-two", ("#E384A6", 5f) }
            };

        private static readonly Dictionary<string, string> SulfideColors =
            new Dictionary<string, string>(StringComparer.Ordinal)
            {
                { "copper-one", "#252727" }, { "copper-two", "#222325" },
                { "lead-two", "#272729" }, { "silver", "#242526" },
                { "iron-two", "#282A29" }, { "mercury-two", "#272525" },
                { "nickel-two", "#272C2A" }, { "cobalt-two", "#2C2C2A" },
                { "cadmium", "#E2C132" }, { "tin-two", "#775447" },
                { "tin-four", "#E5CE57" }, { "manganese-two", "#D5AA9C" }
            };

        internal static void Apply(GeneratedCompoundDefinition compound, ChemicalOpticalProfile profile)
        {
            // Anion chromophores dominate weak colours from hydrated cations.
            if (Chromophores.TryGetValue(compound.AnionId ?? "", out var chromophore)
                || Chromophores.TryGetValue(compound.CationId ?? "", out chromophore))
            {
                profile.SolutionColor = ChemicalOpticalCatalog.Swatch(chromophore.color);
                profile.MolarAbsorption = chromophore.absorption;
            }

            if (compound.CationId == "copper-two" && compound.AnionId == "chloride")
            {
                profile.DiluteSolutionColor = profile.SolutionColor;
                profile.SolutionColor = ChemicalOpticalCatalog.Swatch("#43AC9A");
            }

            if (compound.Phase == ChemicalPhase.Gas)
            {
                profile.SolutionColor = ClearSolution;
                profile.MolarAbsorption = 0f;
            }

            var insoluble = compound.Solubility == CompoundSolubility.Insoluble
                || compound.Solubility == CompoundSolubility.SlightlySoluble;
            var oxide = compound.Family == GeneratedCompoundFamily.MetalOxide
                || compound.Family == GeneratedCompoundFamily.NonmetalOxide;
            if (compound.Phase == ChemicalPhase.Solid)
            {
                profile.Morphology = compound.Family == GeneratedCompoundFamily.Hydroxide && insoluble
                    ? PrecipitateMorphology.Gelatinous
                    : insoluble || oxide ? PrecipitateMorphology.FinePowder : PrecipitateMorphology.CrystallineSparkle;
                profile.SolidForm = insoluble || oxide ? ChemicalModelKind.Powder : ChemicalModelKind.Crystals;
            }

            if (compound.Confidence == CompoundConfidence.Reviewed || oxide)
                profile.SolidColor = ChemicalOpticalCatalog.Swatch(compound.Colour);
            else if (compound.AnionId == "sulfide" && SulfideColors.TryGetValue(compound.CationId ?? "", out var sulfide))
                profile.SolidColor = ChemicalOpticalCatalog.Swatch(sulfide);
            else if (profile.MolarAbsorption > 0f)
                profile.SolidColor = Color.Lerp(WhiteSalt, profile.SolutionColor, .76f);

            if (compound.AnionId == "permanganate")
                profile.SolidColor = ChemicalOpticalCatalog.Swatch("#342038");
        }
    }

    /// <summary>
    /// Appearance only. Bulk swatches come from the reviewed reagent and matrix
    /// records, with phase-specific authored overrides taking precedence. No use
    /// of a hazard colour or ReactionOutcome.DisplayColour as an airborne tint.
    /// </summary>
    public static class ChemicalOpticalCatalog
    {
        private static readonly Dictionary<string, (string color, PrecipitateMorphology form, float density)>
            ReviewedSolids = new Dictionary<string, (string, PrecipitateMorphology, float)>(StringComparer.Ordinal)
            {
                { "Cu(OH)2", ("#52A9D0", PrecipitateMorphology.Gelatinous, 1250f) },
                { "Fe(OH)2", ("#C0CEAE", PrecipitateMorphology.Gelatinous, 1190f) },
                { "Fe(OH)3", ("#9F4F31", PrecipitateMorphology.Gelatinous, 1320f) },
                { "Al(OH)3", ("#F0EFE8", PrecipitateMorphology.Gelatinous, 1150f) },
                { "Zn(OH)2", ("#F2F2EB", PrecipitateMorphology.Gelatinous, 1280f) },
                { "Mg(OH)2", ("#F5F3ED", PrecipitateMorphology.Flocculent, 1400f) },
                { "Ca(OH)2", ("#F2F1EB", PrecipitateMorphology.FinePowder, 2210f) },
                { "AgCl", ("#F3F0E8", PrecipitateMorphology.Flocculent, 3450f) },
                { "AgBr", ("#EEE0AF", PrecipitateMorphology.Flocculent, 3660f) },
                { "AgI", ("#E6CE56", PrecipitateMorphology.Flocculent, 3400f) },
                { "BaSO4", ("#F4F1E8", PrecipitateMorphology.FinePowder, 4500f) },
                { "CaCO3", ("#F2F0E8", PrecipitateMorphology.FinePowder, 2710f) },
                { "CuCO3", ("#4C9D80", PrecipitateMorphology.FinePowder, 3850f) },
                { "FePO4", ("#D4C589", PrecipitateMorphology.FinePowder, 2850f) },
                { "CuS", ("#222426", PrecipitateMorphology.FinePowder, 4600f) },
                { "PbS", ("#242325", PrecipitateMorphology.FinePowder, 7600f) },
                { "Ag2S", ("#272729", PrecipitateMorphology.FinePowder, 7100f) },
                { "FeS", ("#272927", PrecipitateMorphology.FinePowder, 4700f) },
                { "PbI2", ("#FFBD0A", PrecipitateMorphology.CrystallineSparkle, 6150f) },
                { "Cu2O", ("#C54820", PrecipitateMorphology.FinePowder, 6000f) },
                { "CuO", ("#272625", PrecipitateMorphology.FinePowder, 6300f) },
                { "MnO2", ("#332F2E", PrecipitateMorphology.FinePowder, 5020f) },
                { "S", ("#E9D43F", PrecipitateMorphology.FinePowder, 2070f) },
                { "I2", ("#463844", PrecipitateMorphology.CrystallineSparkle, 4930f) }
            };

        private static readonly Dictionary<string, (string color, float mass, float density, float polish)>
            Metals = new Dictionary<string, (string, float, float, float)>(StringComparer.Ordinal)
            {
                { "Fe", ("#777D82", 55.845f, 7870f, .50f) },
                { "Cu", ("#D97540", 63.546f, 8960f, .79f) },
                { "Ag", ("#D2DCE0", 107.868f, 10490f, .88f) },
                { "Zn", ("#A6ADB1", 65.380f, 7140f, .48f) },
                { "Mg", ("#C6CBCC", 24.305f, 1740f, .62f) },
                { "Al", ("#C7CDCF", 26.982f, 2700f, .67f) },
                { "Na", ("#C6C4BA", 22.990f, 970f, .53f) },
                { "Sn", ("#B5BDC4", 118.710f, 7310f, .62f) },
                { "Pb", ("#8F939D", 207.200f, 11340f, .42f) }
            };

        // Missing entries, including NO, get no visible plume. NH4Cl is a solid aerosol.
        private static readonly Dictionary<string, (float mass, AirborneOptics optics)> Airborne =
            new Dictionary<string, (float, AirborneOptics)>(StringComparer.Ordinal)
            {
                { "H2", (2.016f, InvisibleGas(.07f)) }, { "O2", (31.998f, InvisibleGas(1.10f)) },
                { "CO", (28.010f, InvisibleGas(.97f)) }, { "CO2", (44.009f, InvisibleGas(1.52f)) },
                { "H2S", (34.081f, InvisibleGas(1.18f)) }, { "SO2", (64.066f, InvisibleGas(2.21f)) },
                { "NH3", (17.031f, InvisibleGas(.59f)) }, { "HCl", (36.461f, InvisibleGas(1.26f)) },
                { "NO", (30.006f, InvisibleGas(1.04f)) },
                { "NO2", (46.006f, Visible("#A63414", 1.59f, .82f)) },
                { "Cl2", (70.906f, Visible("#B9CC52", 2.45f, .48f)) },
                { "Br2", (159.808f, Visible("#9B3822", 5.52f, .65f)) },
                { "I2", (253.808f, Visible("#7A1FA2", 8.76f, .57f, 75f)) },
                { "NH4Cl", (53.491f, new AirborneOptics(AirborneAppearance.SolidAerosol,
                    Swatch("#F4F4EF"), 1.06f, .46f)) }
            };

        private static readonly Dictionary<string, (string color, float absorption)> OtherSolutes =
            new Dictionary<string, (string, float)>(StringComparer.Ordinal)
            {
                { "Mn²⁺", ("#FBEDF0", 1.1f) }, { "Fe³⁺", ("#DDA850", 7f) },
                { "KMnO4", ("#9510BF", 38f) },
                { "[Cu(NH3)4]2+", ("#303BA7", 24f) },
                { "[Cu(C6H12O6)2]", ("#123AE0", 23f) },
                { "[Cu(C3H8O3)2]", ("#103FDC", 23f) },
                { "[Cu(C6H14O6)2]", ("#153ADC", 23f) },
                { "[Fe(OR)3]", ("#7621A4", 28f) },
                { "Fe(C10H11O2)3", ("#7621A4", 28f) },
                { "Fe(C8H7O3)3", ("#6720A6", 28f) },
                { "FeSO4", ("#CAE7C6", 2.7f) }, { "Cu(NO3)2", ("#419FDB", 5.5f) },
                { "Fe2(SO4)3", ("#DDA850", 7f) }, { "CuSO4", ("#41A7DF", 5f) },
                { "I2", ("#804A2F", 16f) }, { "I3⁻", ("#784022", 16f) },
                { "[Cu(NH3)4]²⁺", ("#303BA7", 24f) },
                { "[Cu(NH3)4(H2O)2]²⁺", ("#303BA7", 24f) }
            };

        // Display coefficients at the reference path. Viscosity is compressed for playback.
        private static readonly Dictionary<string, (string tint, float absorption, float viscosity,
            float sheen, float density, bool floats)> OrganicLiquids = new Dictionary<string,
            (string, float, float, float, float, bool)>(StringComparer.Ordinal)
        {
            { "C2H6O", ("#FFFFFF", 0f, 1.2f, .71f, 789f, false) },
            { "C2H4O2", ("#FFFFFF", 0f, 1.1f, .76f, 1049f, false) },
            { "C3H8O", ("#FFFFFF", 0f, 2f, .81f, 785f, false) },
            { "C3H8O3", ("#FFFFFF", 0f, 18f, .98f, 1260f, false) },
            { "C10H16O", ("#FFE596", 9f, 2f, .92f, 888f, true) },
            { "C10H16", ("#FFF5C6", 8f, 1f, .90f, 841f, true) },
            { "C18H34O2", ("#FFE6A5", 9f, 14f, .94f, 895f, true) },
            { "C18H32O2", ("#FFE797", 9f, 12f, .93f, 902f, true) },
            { "C4H8O2", ("#FFFFFF", 0f, 1f, .74f, 902f, true) },
            { "C7H14O2", ("#FFFFFF", 0f, 1f, .83f, 876f, true) },
            { "C6H12O2", ("#FFFFFF", 0f, 1f, .82f, 879f, true) }
        };

        private static readonly Lazy<Dictionary<string, ChemicalOpticalProfile>> ReviewedReagents =
            new Lazy<Dictionary<string, ChemicalOpticalProfile>>(BuildReagents);
        private static readonly Lazy<Dictionary<string, GeneratedCompoundDefinition>> MatrixByFormula =
            new Lazy<Dictionary<string, GeneratedCompoundDefinition>>(IndexMatrix);

        public static ChemicalOpticalProfile Resolve(ChemicalDefinition chemical)
        {
            if (ReviewedReagents.Value.TryGetValue(chemical.Id, out var reviewed)) return reviewed;
            return FromChemical(chemical, CompoundConfidence.RuleDerived);
        }

        public static ChemicalOpticalProfile Resolve(GeneratedCompoundDefinition compound)
        {
            var key = FormulaKey(compound.Formula);
            var profile = NewProfile(key, compound.Phase, compound.MolarMass, compound.Confidence);
            profile.Solubility = compound.Solubility;
            MatrixOpticalRules.Apply(compound, profile);
            ApplyReviewed(key, profile);
            return profile;
        }

        public static ChemicalOpticalProfile ResolveFormula(string formula, ChemicalPhase phase,
            double fallbackMass = 0d, bool reviewedProduct = false)
        {
            var key = FormulaKey(formula);
            if (FindMatrix(key, out var compound)) return Resolve(compound);

            var profile = NewProfile(key, phase, fallbackMass,
                reviewedProduct ? CompoundConfidence.Reviewed : CompoundConfidence.RuleDerived);
            if (phase == ChemicalPhase.Solid)
            {
                profile.Morphology = PrecipitateMorphology.FinePowder;
                profile.SolidForm = ChemicalModelKind.Powder;
            }
            ApplyReviewed(key, profile);
            return profile;
        }

        internal static Color Swatch(string hex)
        {
            if (!ColorUtility.TryParseHtmlString(hex, out var color))
                throw new ArgumentException("Invalid optical swatch " + hex);
            return color;
        }

        internal static string FormulaKey(string formula)
        {
            if (string.IsNullOrWhiteSpace(formula)) return string.Empty;
            var chars = formula.Trim().ToCharArray();
            var length = 0;
            var started = false;
            for (var i = 0; i < chars.Length; i++)
            {
                var c = chars[i];
                if (char.IsWhiteSpace(c) || c == '↑' || c == '↓') continue;
                if (!started && c >= '0' && c <= '9') continue;
                started = true;
                chars[length++] = c >= '₀' && c <= '₉' ? (char)('0' + c - '₀') : c;
            }
            var key = new string(chars, 0, length);
            foreach (var suffix in PhaseSuffixes)
                if (key.EndsWith(suffix, StringComparison.Ordinal))
                    return key.Substring(0, key.Length - suffix.Length);
            return key;
        }

        private static readonly string[] PhaseSuffixes = { "(aq)", "(s)", "(l)", "(g)" };

        private static ChemicalOpticalProfile NewProfile(string key, ChemicalPhase phase,
            double mass, CompoundConfidence confidence)
        {
            return new ChemicalOpticalProfile
            {
                Formula = key, Phase = phase, MolarMass = mass, Confidence = confidence,
                SolidColor = MatrixOpticalRules.WhiteSalt, SolutionColor = MatrixOpticalRules.ClearSolution,
                Airborne = InvisibleGas(1f), SolidForm = ChemicalModelKind.Crystals
            };
        }

        private static Dictionary<string, ChemicalOpticalProfile> BuildReagents()
        {
            var result = new Dictionary<string, ChemicalOpticalProfile>(StringComparer.Ordinal);
            foreach (var chemical in DesktopChemistryDatabase.AllChemicals)
                result.Add(chemical.Id, FromChemical(chemical, CompoundConfidence.Reviewed));
            return result;
        }

        private static ChemicalOpticalProfile FromChemical(ChemicalDefinition chemical, CompoundConfidence confidence)
        {
            var key = FormulaKey(chemical.Formula);
            var profile = FindMatrix(key, out var compound) ? Resolve(compound)
                : NewProfile(key, chemical.Phase, chemical.MolarMass, confidence);
            profile.Formula = key;
            profile.Phase = chemical.Phase;
            if (confidence == CompoundConfidence.Reviewed) profile.Confidence = confidence;
            profile.SolidForm = chemical.ModelKind;
            profile.SolidColor = chemical.ModelColour;
            profile.Metallic = chemical.Metallic;
            profile.Smoothness = chemical.Smoothness;
            if (compound == null && chemical.Phase == ChemicalPhase.Solid)
                profile.Solubility = chemical.ModelKind == ChemicalModelKind.Crystals
                    ? CompoundSolubility.Soluble : CompoundSolubility.Insoluble;
            ApplyReviewed(key, profile);
            profile.MolarMass = chemical.MolarMass;
            return profile;
        }

        private static bool FindMatrix(string key, out GeneratedCompoundDefinition compound)
        {
            var hydrate = key.IndexOf('·');
            if (hydrate >= 0) key = key.Substring(0, hydrate);
            return MatrixByFormula.Value.TryGetValue(key, out compound);
        }

        private static Dictionary<string, GeneratedCompoundDefinition> IndexMatrix()
        {
            var result = new Dictionary<string, GeneratedCompoundDefinition>(StringComparer.Ordinal);
            foreach (var compound in CompoundGenerationMatrix.GeneratedCompounds)
            {
                var key = FormulaKey(compound.Formula);
                if (!result.TryGetValue(key, out var existing) || compound.Confidence < existing.Confidence)
                    result[key] = compound;
            }
            return result;
        }

        private static void ApplyReviewed(string key, ChemicalOpticalProfile profile)
        {
            if (ReviewedSolids.TryGetValue(key, out var solid))
            {
                profile.Confidence = CompoundConfidence.Reviewed;
                profile.SolidColor = Swatch(solid.color);
                profile.Morphology = solid.form;
                profile.DensityKgM3 = solid.density;
            }
            if (Metals.TryGetValue(key, out var metal))
            {
                profile.Confidence = CompoundConfidence.Reviewed;
                profile.SolidColor = Swatch(metal.color);
                profile.SolidForm = ChemicalModelKind.Metal;
                profile.Solubility = CompoundSolubility.Insoluble;
                profile.Morphology = PrecipitateMorphology.CrystallineSparkle;
                profile.DensityKgM3 = metal.density;
                profile.MolarMass = metal.mass;
                profile.Metallic = .88f;
                profile.Smoothness = metal.polish;
            }
            if (OtherSolutes.TryGetValue(key, out var solute))
            {
                profile.Confidence = CompoundConfidence.Reviewed;
                profile.SolutionColor = Swatch(solute.color);
                profile.MolarAbsorption = solute.absorption;
            }
            if (Airborne.TryGetValue(key, out var airborne))
            {
                profile.Confidence = CompoundConfidence.Reviewed;
                profile.Airborne = airborne.optics;
                if (profile.MolarMass <= 0d) profile.MolarMass = airborne.mass;
            }
            var organicKey = key switch
            {
                "CH3COOH" => "C2H4O2", "C2H5OH" => "C2H6O", "(CH3)2CHOH" => "C3H8O",
                "CH3COOC2H5" => "C4H8O2", "CH3COOC5H11" => "C7H14O2", "C3H7COOC2H5" => "C6H12O2",
                _ => key
            };
            if (OrganicLiquids.TryGetValue(organicKey, out var liquid))
            {
                profile.SolidColor = profile.SolutionColor = Swatch(liquid.tint);
                profile.MolarAbsorption = liquid.absorption;
                profile.RefractiveHighlight = liquid.sheen;
                profile.RelativeViscosity = liquid.viscosity;
                profile.DensityKgM3 = liquid.density;
                profile.UpperPhase = liquid.floats;
            }
            if (key == "C21H20O6" || key == "C40H56" || key == "C17H20N4O6")
            {
                profile.SolidColor = profile.SolutionColor = Swatch(key == "C21H20O6" ? "#FFCD04"
                    : key == "C40H56" ? "#FF5108" : "#DCFA24");
                profile.Pigment = true;
                profile.MolarAbsorption = 155f;
                profile.Morphology = PrecipitateMorphology.FinePowder;
            }
            if (key == "Fe(OH)2")
            {
                profile.SurfaceOxidation = .82f;
                profile.SurfaceOxidationColor = Swatch("#99543A");
            }
            if (key == "H2SO4") { profile.RelativeViscosity = 18f; profile.RefractiveHighlight = .84f; }
            if (key == "H3PO4") { profile.RelativeViscosity = 12f; profile.RefractiveHighlight = .80f; }
            if (key == "HNO3") profile.RefractiveHighlight = .72f;
        }

        private static AirborneOptics Visible(string color, float density, float visibility, float fromC = -20f)
        {
            return new AirborneOptics(AirborneAppearance.ColouredGas, Swatch(color), density, visibility, fromC);
        }

        private static AirborneOptics InvisibleGas(float density)
        {
            return new AirborneOptics(AirborneAppearance.Invisible, Color.white, density, 0f);
        }
    }
}
