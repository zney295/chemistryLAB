using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;

namespace ChemistryLab.Desktop
{
    public sealed class EquationTerm
    {
        public int Coefficient { get; internal set; }
        public string Formula { get; internal set; }
        public string PhaseSuffix { get; internal set; }
        public bool IsGas => PhaseSuffix == "↑" || PhaseSuffix == "(g)";
        public bool IsPrecipitate => PhaseSuffix == "↓";
        public override string ToString() => (Coefficient == 1 ? "" : Coefficient.ToString()) + Formula + PhaseSuffix;
    }

    public sealed class ParsedReactionEquation
    {
        public IReadOnlyList<EquationTerm> Reactants { get; internal set; }
        public IReadOnlyList<EquationTerm> Products { get; internal set; }
        public bool IsReversible { get; internal set; }
        public string ArrowTopAnnotation { get; internal set; }
        public string ArrowBottomAnnotation { get; internal set; }
    }

    public static class ChemicalFormulaFormatter
    {
        private static readonly Regex Arrow = new Regex(@"<=>|<->|⇌|↔|⇄|→|->|=>");
        private static readonly Regex Phase = new Regex(@"\s*(↑|↓|\((?:aq|s|l|g)\))$");
        private static readonly Regex Separator = new Regex(@"\+(?!\s*\((?:aq|s|l|g)\))(?=\s*(?:\d+\s*)?(?:[A-Z\[(]|e[-⁻]|trans-))");
        private static readonly Regex Count = new Regex(@"(?<=[a-zA-Z)\]])[0-9]+");
        private static readonly Regex Charge = new Regex(@"(?:\^([0-9]*)|(?<=\])([0-9]+)|(?<=^[0-9]*[A-Z][a-z]?)([0-9]+))?([+\-−])$");

        private static string Digits(string digits, string alphabet)
        {
            var chars = digits.ToCharArray();
            for (int i = 0; i < chars.Length; i++) chars[i] = alphabet[chars[i] - '0'];
            return new string(chars);
        }

        public static string FormatFormula(string raw)
        {
            var text = (raw ?? "").Trim();
            var phase = Phase.Match(text);
            if (phase.Success) text = text.Substring(0, phase.Index);
            text = Charge.Replace(text, m => Digits(m.Groups[1].Value + m.Groups[2].Value + m.Groups[3].Value,
                "⁰¹²³⁴⁵⁶⁷⁸⁹") + (m.Groups[4].Value == "+" ? "⁺" : "⁻"));
            return Count.Replace(text, m => Digits(m.Value, "₀₁₂₃₄₅₆₇₈₉")) + phase.Value.Trim();
        }

        private static List<EquationTerm> Terms(string side)
        {
            var terms = new List<EquationTerm>();
            foreach (var part in Separator.Split(side))
            {
                var text = part.Trim();
                if (text.Length == 0) continue;
                var number = Regex.Match(text, @"^[0-9]+");
                if (int.TryParse(number.Value, out int coefficient)) text = text.Substring(number.Length).Trim();
                else coefficient = 1;
                var phase = Phase.Match(text);
                terms.Add(new EquationTerm
                {
                    Coefficient = coefficient,
                    Formula = FormatFormula(phase.Success ? text.Substring(0, phase.Index) : text),
                    PhaseSuffix = phase.Value.Trim()
                });
            }
            return terms;
        }

        public static ParsedReactionEquation ParseEquation(string equation, ReactionOutcome outcome = null)
        {
            var text = equation ?? "";
            var arrow = Arrow.Match(text);
            return new ParsedReactionEquation
            {
                Reactants = Terms(arrow.Success ? text.Substring(0, arrow.Index) : text),
                Products = Terms(arrow.Success ? text.Substring(arrow.Index + arrow.Length) : ""),
                IsReversible = outcome?.IsReversible == true || arrow.Success && IsReversibleArrow(arrow.Value),
                ArrowTopAnnotation = outcome?.ArrowConditionTop ?? "",
                ArrowBottomAnnotation = outcome?.ArrowConditionBottom ?? ""
            };
        }

        private static bool IsReversibleArrow(string arrow) =>
            arrow.StartsWith("<", StringComparison.Ordinal) || arrow == "⇌" || arrow == "↔" || arrow == "⇄";

        public static string FormatEquation(string raw)
        {
            var equation = ParseEquation(raw);
            var left = string.Join(" + ", equation.Reactants);
            return equation.Products.Count == 0 ? left : left + (equation.IsReversible ? " ⇌ " : " → ")
                + string.Join(" + ", equation.Products);
        }

        public static void ValidateOrThrow()
        {
            if (FormatEquation("C6H8O7+3NaHCO3 -> C6H5Na3O7+3CO2↑+3H2O")
                    != "C₆H₈O₇ + 3NaHCO₃ → C₆H₅Na₃O₇ + 3CO₂↑ + 3H₂O"
                || FormatEquation("Fe3+ + 3OH- -> Fe(OH)3↓") != "Fe³⁺ + 3OH⁻ → Fe(OH)₃↓"
                || FormatEquation("Fe3+(aq) + e- -> Fe2+(aq)") != "Fe³⁺(aq) + e⁻ → Fe²⁺(aq)"
                || FormatFormula("CuSO4·5H2O") != "CuSO₄·5H₂O"
                || FormatFormula("MnO4-") != "MnO₄⁻"
                || FormatFormula("[Cu(NH3)4]2+") != "[Cu(NH₃)₄]²⁺"
                || !ParseEquation("CH3COOH + C2H5OH <=> CH3COOC2H5 + H2O").IsReversible
                || !ParseEquation("2H2O(l) -> 2H2(g) + O2(g)").Products[0].IsGas)
                throw new InvalidOperationException("Chemical equation formatting failed.");
        }
    }
}
