using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    internal sealed class LabDeskDocuments : MonoBehaviour
    {
        private Mesh ticketMesh;
        private Font printFont;
        private Text clipboardText, receiptText;

        public void Build(DesktopLabGame game)
        {
            var paper = Resources.Load<Material>("Art/Label");
            var grain = Resources.Load<Texture2D>("Art/Studio/PaperStock");
            var rubber = Resources.Load<Material>("Art/Rubber");
            var steel = Resources.Load<Material>("Art/Steel");
            printFont = LabTheme.CreateBodyFont(24);
            var clipboard = Place("Research clipboard", new Vector3(4.43f, 1.032f, -2.06f), 98f);
            Block(clipboard, "Clipboard backing", new Vector3(0f, .006f, 0f), new Vector3(.258f, .012f, .355f), rubber);
            var spareSheet = Block(clipboard, "Stacked sheets", new Vector3(-.003f, .015f, .003f),
                new Vector3(.226f, .005f, .318f), paper);
            ApplyStock(spareSheet, grain);
            var sheet = Block(clipboard, "Contract paper", new Vector3(.003f, .018f, -.003f),
                new Vector3(.225f, .002f, .319f), paper);
            ApplyStock(sheet, grain);
            Block(clipboard, "Brushed steel spring clip", new Vector3(0f, .026f, .142f),
                new Vector3(.113f, .013f, .040f), steel);
            Block(clipboard, "Clip rubber jaw", new Vector3(0f, .021f, .1205f),
                new Vector3(.099f, .006f, .010f), rubber);
            clipboardText = Print(clipboard, new Vector3(0f, .020f, -.007f), .191f, .23f, 20);
            AddInteraction(clipboard, new Vector3(.258f, .034f, .355f), game, LabOperationsPage.Missions);

            var ticket = Place("Receipt tray", new Vector3(4.45f, 1.032f, -2.44f), 85f);
            Block(ticket, "Receipt tray base", new Vector3(0f, .006f, 0f), new Vector3(.152f, .012f, .239f), rubber);
            foreach (var x in new[] { -.070f, .070f })
                Block(ticket, "Anodized side rail", new Vector3(x, .011f, .003f),
                    new Vector3(.005f, .011f, .221f), steel);
            var stub = Block(ticket, "Receipt stack", new Vector3(0f, .014f, .005f),
                new Vector3(.089f, .003f, .184f), paper);
            ApplyStock(stub, grain);
            var curl = new GameObject("Curled receipt", typeof(MeshFilter), typeof(MeshRenderer));
            curl.transform.SetParent(ticket, false);
            curl.transform.localPosition = new Vector3(0f, .016f, 0f);
            ticketMesh = BuildTicket();
            curl.GetComponent<MeshFilter>().sharedMesh = ticketMesh;
            var receiptRenderer = curl.GetComponent<MeshRenderer>();
            receiptRenderer.sharedMaterial = paper;
            ApplyStock(receiptRenderer, grain);
            receiptText = Print(ticket, new Vector3(0f, .017f, .016f), .077f, .130f, 23);
            AddInteraction(ticket, new Vector3(.152f, .026f, .239f), game, LabOperationsPage.Store);
        }

        public void Refresh(ResearchObjective objective, IReadOnlyList<LabTradeReceipt> receipts)
        {
            clipboardText.text = LabLocalization.Text("HỒ SƠ NGHIÊN CỨU", "RESEARCH FILE") + "\n________________\n\n"
                + (objective == null ? LabLocalization.Text("Hợp đồng tự do", "Open contracts") : objective.Name + "\n" + objective.Formula);
            var latest = receipts.Count == 0 ? null : receipts[receipts.Count - 1];
            receiptText.text = LabLocalization.Text("PHIẾU GIAO DỊCH", "TRADE RECEIPT") + "\n____________\n\n"
                + (latest == null ? LabLocalization.Text("Chưa có giao dịch", "No trades filed")
                    : "#" + latest.Number + "\n" + latest.ItemName + "\n"
                      + (latest.Grams > 0d ? latest.Grams.ToString("0.###") + " g\n" : string.Empty)
                      + latest.CreditChange.ToString("+#;-#;0") + " CR");
        }

        private Transform Place(string label, Vector3 position, float yaw)
        {
            var prop = new GameObject(label).transform;
            prop.SetParent(transform, false);
            prop.localPosition = position;
            prop.localRotation = Quaternion.Euler(0f, yaw, 0f);
            return prop;
        }

        private Text Print(Transform parent, Vector3 at, float width, float length, int fontSize)
        {
            var canvasObject = new GameObject("Printed ink", typeof(RectTransform), typeof(Canvas));
            var canvas = canvasObject.GetComponent<Canvas>();
            canvas.renderMode = RenderMode.WorldSpace;
            var page = canvasObject.GetComponent<RectTransform>();
            page.SetParent(parent, false);
            page.localPosition = at;
            page.localRotation = Quaternion.Euler(90f, 0f, 0f);
            page.localScale = Vector3.one * .0005f;
            page.sizeDelta = new Vector2(width, length) * 2000f;
            var textObject = new GameObject("Record", typeof(RectTransform), typeof(Text));
            textObject.transform.SetParent(page, false);
            var text = textObject.GetComponent<Text>();
            text.font = printFont;
            text.fontSize = fontSize;
            text.fontStyle = FontStyle.Bold;
            text.color = LabTheme.Ink;
            text.alignment = TextAnchor.UpperLeft;
            text.supportRichText = false;
            text.raycastTarget = false;
            text.rectTransform.anchorMin = Vector2.zero;
            text.rectTransform.anchorMax = Vector2.one;
            text.rectTransform.offsetMin = text.rectTransform.offsetMax = Vector2.zero;
            return text;
        }

        private static Renderer Block(Transform parent, string label, Vector3 at, Vector3 size, Material material)
        {
            var block = GameObject.CreatePrimitive(PrimitiveType.Cube);
            block.name = label;
            block.transform.SetParent(parent, false);
            block.transform.localPosition = at;
            block.transform.localScale = size;
            var collider = block.GetComponent<Collider>();
            collider.enabled = false;
            Destroy(collider);
            var renderer = block.GetComponent<Renderer>();
            renderer.sharedMaterial = material;
            return renderer;
        }

        private static void ApplyStock(Renderer renderer, Texture texture)
        {
            if (texture == null) return;
            var properties = new MaterialPropertyBlock();
            properties.SetTexture("_MainTex", texture);
            properties.SetColor("_Color", Color.white);
            renderer.SetPropertyBlock(properties);
        }

        private static Mesh BuildTicket()
        {
            const int rows = 12;
            var vertices = new Vector3[(rows + 1) * 2];
            var uv = new Vector2[vertices.Length];
            var triangles = new int[rows * 6];
            for (var row = 0; row <= rows; row++)
            {
                var t = (float)row / rows;
                var turn = Mathf.Clamp01((.29f - t) / .29f);
                var height = turn * turn * .009f;
                var i = row * 2;
                var z = Mathf.Lerp(-.108f, .102f, t);
                vertices[i] = new Vector3(-.043f, height, z);
                vertices[i + 1] = new Vector3(.043f, height, z);
                uv[i] = new Vector2(0f, t);
                uv[i + 1] = new Vector2(1f, t);
                if (row == rows) continue;
                var triangle = row * 6;
                triangles[triangle] = i;
                triangles[triangle + 1] = i + 2;
                triangles[triangle + 2] = i + 3;
                triangles[triangle + 3] = i;
                triangles[triangle + 4] = i + 3;
                triangles[triangle + 5] = i + 1;
            }
            var mesh = new Mesh { name = "Curled receipt", vertices = vertices, uv = uv, triangles = triangles };
            mesh.RecalculateNormals();
            return mesh;
        }

        private static void AddInteraction(Transform prop, Vector3 size, DesktopLabGame game, LabOperationsPage page)
        {
            var box = prop.gameObject.AddComponent<BoxCollider>();
            box.size = size;
            box.center = Vector3.up * (size.y * .5f);
            var interaction = prop.gameObject.AddComponent<LabDeskPaperInteractable>();
            interaction.Page = page;
            interaction.Initialise(game);
        }

        private void OnDestroy()
        {
            if (ticketMesh != null) Destroy(ticketMesh);
        }
    }

    internal sealed class LabDeskPaperInteractable : LabInteractable
    {
        public LabOperationsPage Page { get; set; }

        public override string Prompt => Page == LabOperationsPage.Missions
            ? LabLocalization.Text("E · Xem hồ sơ nghiên cứu", "E · Read research file")
            : LabLocalization.Text("E · Xem phiếu giao dịch", "E · Read trade receipts");

        public override void Interact() => Game.OpenOperations(Page);
    }
}
