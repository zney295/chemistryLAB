using UnityEngine;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    internal sealed class LabEquationBoard
    {
        public RectTransform Root { get; }
        public Text Caption { get; }
        public Text Equation { get; }
        public Text Notes { get; }

        public LabEquationBoard(Transform parent, string name, Font labels, Font formulas, int fontSize, bool closeUp = false)
        {
            var frame = Image(parent, name, new Color(.37f, .40f, .38f));
            Root = frame.rectTransform;
            var shadow = Root.gameObject.AddComponent<Shadow>();
            shadow.effectColor = new Color(.022f, .027f, .026f, .76f);
            shadow.effectDistance = new Vector2(3f, -6f);
            var slate = Rect(Root, "Photographic slate").gameObject.AddComponent<RawImage>();
            slate.raycastTarget = false;
            slate.texture = Resources.Load<Texture2D>("Art/Studio/SlateBoard");
            slate.color = slate.texture == null ? new Color(.095f, .14f, .127f) : new Color(.93f, .98f, .96f);
            Anchor(slate.rectTransform, 0f, 0f, 1f, 1f);
            slate.rectTransform.offsetMin = new Vector2(6f, 7f);
            slate.rectTransform.offsetMax = new Vector2(-6f, -6f);

            // Bottom rail and chalk sit inside the frame so the board fits in a clipped journal.
            var rail = Image(Root, "Chalk rail", new Color(.23f, .26f, .25f));
            Anchor(rail.rectTransform, .019f, 0f, .981f, 0f);
            rail.rectTransform.sizeDelta = new Vector2(0f, 7f);
            rail.rectTransform.anchoredPosition = new Vector2(0f, 4f);
            var chalk = Image(Root, "Chalk", new Color(.91f, .89f, .77f));
            Anchor(chalk.rectTransform, .08f, 0f, .08f, 0f);
            chalk.rectTransform.sizeDelta = new Vector2(29f, 5f);
            chalk.rectTransform.anchoredPosition = new Vector2(0f, 9f);

            Caption = Lettering(Root, "Equation board caption", labels, 20, new Color(.78f, .86f, .80f), TextAnchor.MiddleLeft);
            Anchor(Caption.rectTransform, .033f, .785f, .964f, .951f);
            var line = Image(Root, "Pencil line", new Color(.59f, .69f, .60f, .36f));
            Anchor(line.rectTransform, .033f, .783f, .967f, .783f);
            line.rectTransform.sizeDelta = new Vector2(0f, 1f);

            Equation = Lettering(Root, "Chalk equation", formulas, fontSize, new Color(.97f, .96f, .89f), TextAnchor.MiddleCenter);
            Equation.resizeTextMinSize = closeUp ? 23 : 28;
            Anchor(Equation.rectTransform, .034f, closeUp ? .340f : .200f, .966f, .773f);
            Notes = Lettering(Root, "Equation board notes", labels, 17, new Color(.82f, .86f, .80f), TextAnchor.MiddleLeft);
            Anchor(Notes.rectTransform, .034f, .059f, closeUp ? .827f : .966f, closeUp ? .321f : .193f);
        }

        public void Write(string caption, string equation, string notes)
        {
            Caption.text = caption;
            Equation.text = string.IsNullOrWhiteSpace(equation)
                ? LabLocalization.Text("Chưa có phương trình", "No equation recorded") : equation;
            Notes.text = notes;
        }

        private static Text Lettering(Transform parent, string name, Font font, int size, Color color, TextAnchor alignment)
        {
            var text = Rect(parent, name).gameObject.AddComponent<Text>();
            text.font = font;
            text.fontSize = size;
            text.color = color;
            text.alignment = alignment;
            text.horizontalOverflow = HorizontalWrapMode.Wrap;
            text.verticalOverflow = VerticalWrapMode.Truncate;
            text.resizeTextForBestFit = true;
            text.resizeTextMinSize = 13;
            text.resizeTextMaxSize = size;
            text.supportRichText = false;
            text.raycastTarget = false;
            text.lineSpacing = 1.13f;
            return text;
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
