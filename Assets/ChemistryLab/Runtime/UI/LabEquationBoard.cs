using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    // Keep the original equation as the Text value for inspection and copying.
    // Typeset its runs in one font atlas, with one scale for the entire line.
    internal sealed class EquationLine : Text
    {
        private readonly List<(string value, int size, FontStyle style, Color ink, float x, float y)> runs =
            new List<(string, int, FontStyle, Color, float, float)>();
        private readonly TextGenerator glyphs = new TextGenerator();
        private float width;

        public void Compose(string source, ReactionOutcome outcome)
        {
            text = source ?? "";
            runs.Clear();
            width = 0;
            var parsed = ChemicalFormulaFormatter.ParseEquation(text, outcome);
            Side(parsed.Reactants);
            if (parsed.Products.Count > 0)
            {
                var top = ChemicalFormulaFormatter.FormatFormula(parsed.ArrowTopAnnotation);
                var bottom = ChemicalFormulaFormatter.FormatFormula(parsed.ArrowBottomAnnotation);
                if (bottom == "NaOH dư" || bottom == "excess NaOH") bottom = LabLocalization.Text("NaOH dư", "excess NaOH");
                var arrow = parsed.IsReversible ? "⇌" : "→";
                var span = Mathf.Max(fontSize * 1.55f, Measure(top, 19), Measure(bottom, 19));
                var center = width + span * .5f + 16f;
                Add(arrow, fontSize, LabTheme.UiAccent, center, 0);
                Add(top, 19, LabTheme.UiText, center, fontSize * .68f);
                Add(bottom, 19, LabTheme.UiCyan, center, -fontSize * .68f);
                width += span + 32f;
                Side(parsed.Products);
            }
            if (font != null)
            {
                // Pre-warm all glyph sizes/styles outside OnPopulateMesh to avoid 1-frame missing glyphs or atlas loops.
                foreach (var run in runs) font.RequestCharactersInTexture(run.value, run.size, run.style);
            }
            SetVerticesDirty();
        }

        private void Side(IReadOnlyList<EquationTerm> terms)
        {
            for (var i = 0; i < terms.Count; i++)
            {
                var term = terms[i];
                if (i > 0)
                {
                    width += 16;
                    Inline("+", fontSize * 2 / 3, LabTheme.UiTextDim);
                    width += 16;
                }
                if (term.Coefficient != 1) Inline(term.Coefficient.ToString(), fontSize, LabTheme.UiTextDim);
                Inline(term.Formula, fontSize, LabTheme.UiText, FontStyle.Bold);
                Inline(term.PhaseSuffix, fontSize * 2 / 3, term.IsPrecipitate || term.IsGas
                    ? LabTheme.UiCyan : LabTheme.UiTextDim);
            }
        }

        private void Inline(string value, int size, Color ink, FontStyle style = FontStyle.Normal)
        {
            if (string.IsNullOrEmpty(value)) return;
            var advance = Measure(value, size, style);
            Add(value, size, ink, width + advance * .5f, (size - fontSize) * .25f, style);
            width += advance;
        }

        private void Add(string value, int size, Color ink, float x, float y, FontStyle style = FontStyle.Normal)
        {
            if (!string.IsNullOrEmpty(value)) runs.Add((value, size, style, ink, x, y));
        }

        private TextGenerationSettings Settings(int size, FontStyle style)
        {
            var settings = GetGenerationSettings(new Vector2(4096, 256));
            settings.pivot = Vector2.one * .5f;
            settings.resizeTextForBestFit = false;
            settings.fontStyle = style;
            settings.fontSize = size;
            settings.horizontalOverflow = HorizontalWrapMode.Overflow;
            settings.verticalOverflow = VerticalWrapMode.Overflow;
            settings.scaleFactor = 1;
            settings.color = Color.white;
            return settings;
        }

        private float Measure(string value, int size, FontStyle style = FontStyle.Normal) =>
            string.IsNullOrEmpty(value) ? 0 : glyphs.GetPreferredWidth(value, Settings(size, style));

        protected override void OnPopulateMesh(VertexHelper mesh)
        {
            mesh.Clear();
            if (width <= 0 || font == null) return;
            var rect = rectTransform.rect;
            var scale = Mathf.Min(1f, Mathf.Min(rect.width / width, rect.height / (fontSize * 1.9f)));
            if (scale <= 0) return;
            m_DisableFontTextureRebuiltCallback = true;
            try { DrawRuns(mesh, rect, scale); }
            finally { m_DisableFontTextureRebuiltCallback = false; }
        }

        private void DrawRuns(VertexHelper mesh, Rect rect, float scale)
        {
            foreach (var run in runs)
            {
                var settings = Settings(run.size, run.style);
                settings.color = run.ink;
                if (!glyphs.Populate(run.value, settings)) continue;
                var vertices = glyphs.verts;
                var origin = rect.center + new Vector2(run.x - width * .5f, run.y) * scale;
                for (var i = 0; i + 3 < vertices.Count; i += 4)
                {
                    var first = mesh.currentVertCount;
                    for (var j = 0; j < 4; j++)
                    {
                        var v = vertices[i + j];
                        var position = v.position;
                        if (run.value == "→" || run.value == "⇌") position.x *= 1.15f;
                        v.position = (Vector3)origin + position * scale;
                        mesh.AddVert(v);
                    }
                    mesh.AddTriangle(first, first + 1, first + 2);
                    mesh.AddTriangle(first + 2, first + 3, first);
                }
            }
        }
    }

    internal sealed class LabEquationBoard
    {
        public RectTransform Root { get; }
        public Text Caption { get; }
        public Text Equation => line;
        public Text Notes { get; }
        private readonly EquationLine line;
        private readonly Text preview;

        public LabEquationBoard(Transform parent, string name, Font labels, Font formulas, int fontSize, bool closeUp = false)
        {
            Root = Image(parent, name, LabTheme.WithAlpha(LabTheme.UiBackground, .84f)).rectTransform;
            Rule(1, LabTheme.UiCyan);
            Rule(.34f, LabTheme.WithAlpha(LabTheme.UiTextDim, .36f));
            Rule(0, LabTheme.WithAlpha(LabTheme.UiCyan, .58f));
            Caption = Label("Reaction context", labels, 17, LabTheme.UiCyan, .84f, .995f);
            line = Rect(Root, "Chalk equation").gameObject.AddComponent<EquationLine>();
            Anchor(line.rectTransform, .022f, .35f, .978f, .84f);
            line.font = formulas;
            line.fontSize = line.resizeTextMaxSize = fontSize;
            line.resizeTextMinSize = 8;
            line.resizeTextForBestFit = true;
            line.supportRichText = false;
            line.alignment = TextAnchor.MiddleCenter;
            line.raycastTarget = false;
            Notes = Label("Observation", labels, 21, LabTheme.UiText, .15f, .34f);
            preview = Label("Follow-up preview", formulas, 16, LabTheme.UiTextDim, .01f, .15f);
            if (closeUp)
            {
                Notes.alignment = preview.alignment = TextAnchor.MiddleLeft;
                Notes.rectTransform.anchorMax = new Vector2(.81f, .34f);
                preview.rectTransform.anchorMax = new Vector2(.81f, .15f);
            }
        }

        public void Write(string caption, string equation, string notes, ReactionOutcome outcome = null)
        {
            Caption.text = caption;
            line.Compose(equation, outcome);
            Notes.text = notes;
            var next = outcome?.OrganicFollowUp;
            Notes.rectTransform.anchorMin = new Vector2(.03f, next == null ? .01f : .15f);
            preview.text = next == null ? "" : LabLocalization.Text("Dự kiến  ·  ", "Preview  ·  ")
                + ChemicalFormulaFormatter.FormatEquation(next.Equation);
        }

        private void Rule(float y, Color ink)
        {
            var rule = Image(Root, "Hairline", ink).rectTransform;
            Anchor(rule, 0, y, 1, y);
            rule.sizeDelta = Vector2.up;
        }

        private Text Label(string name, Font font, int size, Color ink, float bottom, float top)
        {
            var label = Rect(Root, name).gameObject.AddComponent<Text>();
            Anchor(label.rectTransform, .03f, bottom, .97f, top);
            label.font = font;
            label.fontSize = label.resizeTextMaxSize = size;
            label.resizeTextMinSize = 10;
            label.resizeTextForBestFit = true;
            label.color = ink;
            label.alignment = TextAnchor.MiddleCenter;
            label.raycastTarget = false;
            return label;
        }

        private static Image Image(Transform parent, string name, Color color)
        {
            var image = Rect(parent, name).gameObject.AddComponent<Image>();
            image.color = color;
            image.raycastTarget = false;
            return image;
        }

        private static RectTransform Rect(Transform parent, string name)
        {
            var child = new GameObject(name, typeof(RectTransform));
            child.layer = parent.gameObject.layer;
            child.transform.SetParent(parent, false);
            return (RectTransform)child.transform;
        }

        private static void Anchor(RectTransform rect, float left, float bottom, float right, float top)
        {
            rect.anchorMin = new Vector2(left, bottom);
            rect.anchorMax = new Vector2(right, top);
            rect.offsetMin = rect.offsetMax = Vector2.zero;
        }
    }
}
