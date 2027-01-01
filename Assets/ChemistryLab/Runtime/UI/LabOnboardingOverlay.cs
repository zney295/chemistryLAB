using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    /// <summary>
    /// Compact, bilingual quick-start introduction modal shown on first play or via H.
    /// Designed with calm laboratory typography and clear staged-interaction steps.
    /// </summary>
    public sealed class LabOnboardingOverlay
    {
        private const string OnboardingSeenKey = "chemistryLab.desktop.onboardingSeen";
        private const int OverlaySortingOrder = 180;

        private readonly Font bodyFont;
        private readonly Font displayFont;
        private readonly Font monoFont;
        private readonly Action onClose;
        private readonly Action onOpenPause;

        private readonly GameObject root;
        private readonly GameObject workflowTab;
        private readonly GameObject controlsTab;

        private Text titleText;
        private Text subtitleText;
        private Text tabWorkflowText;
        private Text tabControlsText;
        private Image tabWorkflowBar;
        private Image tabControlsBar;

        private readonly Text[] stepBadges = new Text[4];
        private readonly Text[] stepTitles = new Text[4];
        private readonly Text[] stepKeys = new Text[4];
        private readonly Text[] stepBodies = new Text[4];
        private Text safetyStripLabel;
        private Text safetyStripBody;

        private readonly List<ControlGroupWidgets> controlGroups = new List<ControlGroupWidgets>();

        private Text firstLaunchLabel;
        private Image firstLaunchCheckBox;
        private Text firstLaunchCheckMark;
        private Text pauseButtonText;
        private Text startButtonText;

        private Button startButton;
        private readonly Button controlsButton;
        private int activeTabIndex;
        private bool showOnNextLaunch;
        private bool returnToLobby;

        private sealed class ControlRowWidgets
        {
            public Text Key;
            public Text Label;
        }

        private sealed class ControlGroupWidgets
        {
            public Text Header;
            public readonly List<ControlRowWidgets> Rows = new List<ControlRowWidgets>();
        }

        public static bool ShouldShowOnFirstPlay
        {
            get { return PlayerPrefs.GetInt(OnboardingSeenKey, 0) == 0; }
        }

        public static void MarkSeen()
        {
            PlayerPrefs.SetInt(OnboardingSeenKey, 1);
            PlayerPrefs.Save();
        }

        public bool Visible
        {
            get { return root != null && root.activeSelf; }
        }

        public LabOnboardingOverlay(
            Transform parent,
            Font bodyFont,
            Font displayFont,
            Font monoFont,
            Action onClose,
            Action onOpenPause = null)
        {
            this.bodyFont = bodyFont;
            this.displayFont = displayFont;
            this.monoFont = monoFont;
            this.onClose = onClose;
            this.onOpenPause = onOpenPause;

            root = new GameObject("Lab Onboarding Overlay", typeof(RectTransform), typeof(Canvas), typeof(GraphicRaycaster));
            root.transform.SetParent(parent, false);
            var rootRect = (RectTransform)root.transform;
            rootRect.anchorMin = Vector2.zero;
            rootRect.anchorMax = Vector2.one;
            rootRect.offsetMin = Vector2.zero;
            rootRect.offsetMax = Vector2.zero;

            var canvas = root.GetComponent<Canvas>();
            canvas.overrideSorting = true;
            canvas.sortingOrder = OverlaySortingOrder;

            // Calm backdrop scrim (single flat layer, no flashy glow).
            var scrim = MakePanel("Scrim", root.transform, Vector2.zero, Vector2.one,
                Vector2.zero, Vector2.zero, LabTheme.WithAlpha(LabTheme.UiBackground, 0.78f));
            scrim.GetComponent<Image>().raycastTarget = true;

            // Centered modal card sized safely for 16:10 (1440x900), 16:9 (1920x1080), and 21:9 (2560x1080).
            var card = MakePanel("Card", root.transform, new Vector2(0.5f, 0.5f), new Vector2(0.5f, 0.5f),
                new Vector2(-580f, -310f), new Vector2(580f, 310f), LabTheme.WithAlpha(LabTheme.UiPanel, 0.985f));
            AddHairlineBorder(card.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, 0.28f));

            // Subtle top accent hairline.
            MakePanel("Top Accent", card.transform, new Vector2(0f, 1f), new Vector2(1f, 1f),
                new Vector2(0f, -2f), Vector2.zero, LabTheme.UiCyan);

            // Header section.
            titleText = MakeText("Title", card.transform, "", this.displayFont, 28, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleLeft,
                new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(36f, -56f), new Vector2(-36f, -18f));
            subtitleText = MakeText("Subtitle", card.transform, "", this.bodyFont, 15, FontStyle.Normal,
                LabTheme.UiTextDim, TextAnchor.MiddleLeft,
                new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(36f, -80f), new Vector2(-36f, -54f));

            // Tab switcher row.
            var tabRow = MakePanel("Tabs", card.transform, new Vector2(0f, 1f), new Vector2(1f, 1f),
                new Vector2(36f, -126f), new Vector2(-36f, -88f), Color.clear);
            MakePanel("Tab Divider", tabRow.transform, Vector2.zero, new Vector2(1f, 0f),
                Vector2.zero, new Vector2(0f, 1f), LabTheme.WithAlpha(LabTheme.UiTextDim, 0.22f));

            CreateTabButton("Tab Workflow", tabRow.transform, 0f, 224f, () => SelectTab(0),
                out tabWorkflowText, out tabWorkflowBar);
            controlsButton = CreateTabButton("Tab Controls", tabRow.transform, 240f, 224f, () => SelectTab(1),
                out tabControlsText, out tabControlsBar);

            // Body container.
            var body = MakePanel("Body", card.transform, Vector2.zero, Vector2.one,
                new Vector2(36f, 84f), new Vector2(-36f, -142f), Color.clear);

            workflowTab = BuildWorkflowTab(body.transform);
            controlsTab = BuildControlsTab(body.transform);

            // Footer divider + controls.
            MakePanel("Footer Divider", card.transform, Vector2.zero, new Vector2(1f, 0f),
                new Vector2(36f, 76f), new Vector2(-36f, 77f), LabTheme.WithAlpha(LabTheme.UiTextDim, 0.22f));

            BuildFooter(card.transform);

            SelectTab(0);
            RefreshLanguage();
            root.SetActive(false);
        }

        public void Show(int tabIndex = 0, bool fromLobby = false)
        {
            returnToLobby = fromLobby;
            // An absent key means first play. A stored zero is an explicit request to show again.
            showOnNextLaunch = PlayerPrefs.HasKey(OnboardingSeenKey) && ShouldShowOnFirstPlay;
            SelectTab(Mathf.Clamp(tabIndex, 0, 1));
            RefreshLanguage();
            UpdateToggleVisual();
            root.SetActive(true);
            if (startButton != null && UnityEngine.EventSystems.EventSystem.current != null)
            {
                UnityEngine.EventSystems.EventSystem.current.SetSelectedGameObject(startButton.gameObject);
            }
        }

        public void Hide()
        {
            if (root != null)
            {
                root.SetActive(false);
            }
        }

        // The smoke test must hit the visible topmost control, including through nested canvases.
        internal bool VerifyLobbyPointerRouting()
        {
            if (!returnToLobby || !Visible || EventSystem.current == null) return false;
            return Click(controlsButton) && controlsTab.activeInHierarchy
                && Click(startButton) && !Visible;

            bool Click(Button button)
            {
                Canvas.ForceUpdateCanvases();
                var rect = (RectTransform)button.transform;
                var pointer = new PointerEventData(EventSystem.current)
                {
                    button = PointerEventData.InputButton.Left,
                    position = RectTransformUtility.WorldToScreenPoint(null, rect.TransformPoint(rect.rect.center))
                };
                var hits = new List<RaycastResult>();
                EventSystem.current.RaycastAll(pointer, hits);
                return hits.Count != 0 && ExecuteEvents.GetEventHandler<IPointerClickHandler>(hits[0].gameObject) == button.gameObject
                    && ExecuteEvents.Execute(button.gameObject, pointer, ExecuteEvents.pointerClickHandler);
            }
        }

        public bool HandleKeyDown()
        {
            if (!Visible) return false;
            if (Input.GetKeyDown(KeyCode.Escape) || Input.GetKeyDown(KeyCode.H))
            {
                CloseAndNotify();
                return true;
            }
            // Arrow keys belong to the EventSystem for button focus.
            if (Input.GetKeyDown(KeyCode.Tab))
            {
                SelectTab(activeTabIndex == 0 ? 1 : 0);
                return true;
            }
            return false;
        }

        public void RefreshLanguage()
        {
            if (titleText == null) return;

            titleText.text = LabLocalization.Text(
                "Chào mừng đến Chemistry Lab 3D",
                "Welcome to Chemistry Lab 3D");
            subtitleText.text = LabLocalization.Text(
                "Tab đổi trang hướng dẫn · H mở lại khi thực hành · Esc đóng",
                "Tab switches pages · H reopens this guide during play · Esc closes it");

            tabWorkflowText.text = LabLocalization.Text("Quy trình 4 bước", "4-Step Workflow");
            tabControlsText.text = LabLocalization.Text("Phím tắt nhanh", "Quick Controls");

            var titles = new[]
            {
                LabLocalization.Text("Lấy mẫu", "Pick Sample"),
                LabLocalization.Text("Đặt lên khay", "Stage on Tray"),
                LabLocalization.Text("Nạp & quan sát", "Load & Observe"),
                LabLocalization.Text("Thu hồi & dọn rửa", "Collect & Wash")
            };
            var keys = new[]
            {
                LabLocalization.Text("E hoặc 1–9", "E or 1–9"),
                LabLocalization.Text("E tại khay", "E at tray"),
                LabLocalization.Text("E / F tại bình", "E / F at vessel"),
                LabLocalization.Text("C · E bồn rửa", "C · E at sink")
            };
            var bodies = new[]
            {
                LabLocalization.Text(
                    "Nhắm vào chai hóa chất trên kệ hoặc dùng phím số nhanh để cầm mẫu trên tay.",
                    "Aim at a shelf bottle or use number keys to hold a sample in your hand."),
                LabLocalization.Text(
                    "Đặt mẫu lên khay chuẩn bị trước khi nạp. Không nạp phản ứng trực tiếp từ tay.",
                    "Place the held sample onto the preparation tray first. No direct loading from hand."),
                LabLocalization.Text(
                    "Ngắm vào bình để nạp mẫu từ khay. Lặp lại với mẫu thứ hai rồi quan sát hiện tượng.",
                    "Aim at the vessel and load the staged sample. Repeat with the second sample and observe the result."),
                LabLocalization.Text(
                    "Thu sản phẩm vào kho bằng C, rửa bình tại bồn rửa (E). Mở Tab / B để nhận nhiệm vụ & xây lab.",
                    "Collect products with C, wash vessels at the sink (E). Open Tab / B for missions & lab upgrades.")
            };

            for (var i = 0; i < 4; i++)
            {
                stepBadges[i].text = "0" + (i + 1);
                stepTitles[i].text = titles[i];
                stepKeys[i].text = keys[i];
                stepBodies[i].text = bodies[i];
            }

            safetyStripLabel.text = LabLocalization.Text("An toàn", "Safety");
            safetyStripBody.text = LabLocalization.Text(
                "Với khí độc hoặc ăn mòn, luôn thực hiện trong Tủ hút, bật Quạt (F), nối Hệ rửa khí (F7) và đeo Mặt nạ lọc độc (F6).",
                "For toxic or corrosive gases, always work in the Fume Hood, switch on the Fan (F), connect the Gas Trap (F7), and wear a Respirator (F6).");

            ApplyControlLegendText();

            firstLaunchLabel.text = LabLocalization.Text(
                "Hiện lại khi khởi động game",
                "Show again on startup");
            if (pauseButtonText != null)
            {
                pauseButtonText.transform.parent.gameObject.SetActive(!returnToLobby);
                pauseButtonText.text = LabLocalization.Text("Bảng tạm dừng", "Pause Menu");
            }
            startButtonText.text = returnToLobby
                ? LabLocalization.Text("Về sảnh", "Back to lobby")
                : LabLocalization.Text("Vào phòng lab", "Enter lab");
            UpdateToggleVisual();
        }

        private GameObject BuildWorkflowTab(Transform parent)
        {
            var container = MakePanel("Workflow Tab", parent, Vector2.zero, Vector2.one,
                Vector2.zero, Vector2.zero, Color.clear);

            var cardsArea = MakePanel("Cards", container.transform, new Vector2(0f, 0.24f), Vector2.one,
                Vector2.zero, Vector2.zero, Color.clear);

            for (var i = 0; i < 4; i++)
            {
                var xMin = i * 0.25f;
                var xMax = (i + 1) * 0.25f;
                var leftPad = i == 0 ? 0f : 8f;
                var rightPad = i == 3 ? 0f : -8f;

                var card = MakePanel("Step 0" + (i + 1), cardsArea.transform,
                    new Vector2(xMin, 0f), new Vector2(xMax, 1f),
                    new Vector2(leftPad, 0f), new Vector2(rightPad, 0f),
                    LabTheme.WithAlpha(LabTheme.UiCardHeader, 0.65f));
                AddHairlineBorder(card.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, 0.20f));

                var accentColor = i == 1 ? LabTheme.UiAccent : i == 2 ? LabTheme.UiCyan : LabTheme.WithAlpha(LabTheme.UiTextDim, 0.65f);
                MakePanel("Accent Bar", card.transform, new Vector2(0f, 1f), Vector2.one,
                    new Vector2(0f, -3f), Vector2.zero, accentColor);

                stepBadges[i] = MakeText("Badge", card.transform, "0" + (i + 1), monoFont, 22, FontStyle.Bold,
                    i == 1 ? LabTheme.UiAccent : LabTheme.UiCyan, TextAnchor.MiddleLeft,
                    new Vector2(0f, 1f), new Vector2(0.5f, 1f), new Vector2(18f, -46f), new Vector2(0f, -14f));

                stepTitles[i] = MakeText("Title", card.transform, "", displayFont, 18, FontStyle.Bold,
                    LabTheme.UiText, TextAnchor.UpperLeft,
                    new Vector2(0f, 1f), Vector2.one, new Vector2(18f, -82f), new Vector2(-18f, -48f));
                stepTitles[i].verticalOverflow = VerticalWrapMode.Truncate;
                stepTitles[i].resizeTextForBestFit = true;
                stepTitles[i].resizeTextMinSize = 13;
                stepTitles[i].resizeTextMaxSize = 18;

                var keyPill = MakePanel("Key Pill", card.transform, new Vector2(0f, 1f), Vector2.one,
                    new Vector2(18f, -118f), new Vector2(-18f, -88f), LabTheme.WithAlpha(LabTheme.UiBackground, 0.72f));
                AddHairlineBorder(keyPill.transform, LabTheme.WithAlpha(LabTheme.UiAccent, 0.45f));
                stepKeys[i] = MakeText("Key", keyPill.transform, "", monoFont, 14, FontStyle.Bold,
                    LabTheme.UiAccent, TextAnchor.MiddleCenter,
                    Vector2.zero, Vector2.one, new Vector2(8f, 0f), new Vector2(-8f, 0f));
                stepKeys[i].resizeTextForBestFit = true;
                stepKeys[i].resizeTextMinSize = 11;
                stepKeys[i].resizeTextMaxSize = 14;

                stepBodies[i] = MakeText("Body", card.transform, "", bodyFont, 14, FontStyle.Normal,
                    LabTheme.UiTextDim, TextAnchor.UpperLeft,
                    Vector2.zero, Vector2.one, new Vector2(18f, 16f), new Vector2(-18f, -134f));
                stepBodies[i].lineSpacing = 1.18f;
                stepBodies[i].verticalOverflow = VerticalWrapMode.Truncate;
                stepBodies[i].resizeTextForBestFit = true;
                stepBodies[i].resizeTextMinSize = 11;
                stepBodies[i].resizeTextMaxSize = 14;
            }

            // Concise safety reminder strip underneath the 4 cards.
            var safetyStrip = MakePanel("Safety Strip", container.transform, Vector2.zero, new Vector2(1f, 0.19f),
                new Vector2(0f, 2f), new Vector2(0f, -2f), LabTheme.WithAlpha(LabTheme.UiBackground, 0.65f));
            AddHairlineBorder(safetyStrip.transform, LabTheme.WithAlpha(LabTheme.UiWarningAmber, 0.35f));
            MakePanel("Safety Accent", safetyStrip.transform, Vector2.zero, new Vector2(0f, 1f),
                Vector2.zero, new Vector2(4f, 0f), LabTheme.UiWarningAmber);

            safetyStripLabel = MakeText("Safety Label", safetyStrip.transform, "", monoFont, 13, FontStyle.Bold,
                LabTheme.UiWarningAmber, TextAnchor.MiddleLeft,
                Vector2.zero, new Vector2(0f, 1f), new Vector2(18f, 0f), new Vector2(104f, 0f));
            safetyStripBody = MakeText("Safety Body", safetyStrip.transform, "", bodyFont, 14, FontStyle.Normal,
                LabTheme.UiText, TextAnchor.MiddleLeft,
                Vector2.zero, Vector2.one, new Vector2(114f, 6f), new Vector2(-18f, -6f));
            safetyStripBody.lineSpacing = 1.15f;
            safetyStripBody.verticalOverflow = VerticalWrapMode.Truncate;
            safetyStripBody.resizeTextForBestFit = true;
            safetyStripBody.resizeTextMinSize = 11;
            safetyStripBody.resizeTextMaxSize = 14;

            return container;
        }

        private GameObject BuildControlsTab(Transform parent)
        {
            var container = MakePanel("Controls Tab", parent, Vector2.zero, Vector2.one,
                Vector2.zero, Vector2.zero, Color.clear);

            // 2 balanced columns, 2 concise groups per column.
            var leftCol = MakePanel("Left Column", container.transform, Vector2.zero, new Vector2(0.5f, 1f),
                Vector2.zero, new Vector2(-16f, 0f), Color.clear);
            var rightCol = MakePanel("Right Column", container.transform, new Vector2(0.5f, 0f), Vector2.one,
                new Vector2(16f, 0f), Vector2.zero, Color.clear);

            controlGroups.Add(BuildControlGroup(leftCol.transform, 0.50f, 1.00f, 5)); // Movement / Zoom
            controlGroups.Add(BuildControlGroup(leftCol.transform, 0.00f, 0.46f, 5)); // Samples / Tray
            controlGroups.Add(BuildControlGroup(rightCol.transform, 0.50f, 1.00f, 5)); // Vessel / Temp
            controlGroups.Add(BuildControlGroup(rightCol.transform, 0.00f, 0.46f, 6)); // Safety / UI

            return container;
        }

        private ControlGroupWidgets BuildControlGroup(Transform parent, float yMin, float yMax, int rowCount)
        {
            var groupBox = MakePanel("Control Group", parent, new Vector2(0f, yMin), new Vector2(1f, yMax),
                Vector2.zero, Vector2.zero, LabTheme.WithAlpha(LabTheme.UiCardHeader, 0.48f));
            AddHairlineBorder(groupBox.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, 0.18f));

            var group = new ControlGroupWidgets();
            group.Header = MakeText("Header", groupBox.transform, "", monoFont, 13, FontStyle.Bold,
                LabTheme.UiCyan, TextAnchor.MiddleLeft,
                new Vector2(0f, 1f), Vector2.one, new Vector2(16f, -30f), new Vector2(-16f, -6f));

            var rowsRoot = MakePanel("Rows", groupBox.transform, Vector2.zero, Vector2.one,
                new Vector2(16f, 6f), new Vector2(-16f, -28f), Color.clear);
            var layout = rowsRoot.AddComponent<VerticalLayoutGroup>();
            layout.spacing = 1f;
            layout.childControlWidth = true;
            layout.childControlHeight = true;
            layout.childForceExpandWidth = true;
            layout.childForceExpandHeight = true;

            for (var i = 0; i < rowCount; i++)
            {
                var row = MakePanel("Row " + i, rowsRoot.transform, Vector2.zero, Vector2.one,
                    Vector2.zero, Vector2.zero, Color.clear);
                var keyText = MakeText("Key", row.transform, "", monoFont, 12, FontStyle.Bold,
                    LabTheme.UiAccent, TextAnchor.MiddleLeft,
                    Vector2.zero, new Vector2(0f, 1f), Vector2.zero, new Vector2(148f, 0f));
                keyText.verticalOverflow = VerticalWrapMode.Truncate;
                var descText = MakeText("Label", row.transform, "", bodyFont, 13, FontStyle.Normal,
                    LabTheme.UiText, TextAnchor.MiddleLeft,
                    Vector2.zero, Vector2.one, new Vector2(154f, 0f), Vector2.zero);
                descText.verticalOverflow = VerticalWrapMode.Truncate;
                descText.resizeTextForBestFit = true;
                descText.resizeTextMinSize = 10;
                descText.resizeTextMaxSize = 13;
                group.Rows.Add(new ControlRowWidgets { Key = keyText, Label = descText });
            }

            return group;
        }

        private void ApplyControlLegendText()
        {
            if (controlGroups.Count < 4) return;

            SetGroup(0, LabLocalization.Text("DI CHUYỂN & QUAN SÁT", "MOVEMENT & VIEW"),
                ("WASD", LabLocalization.Text("Di chuyển trong phòng", "Walk around the lab")),
                ("Shift / Ctrl", LabLocalization.Text("Chạy nhanh / Cúi thấp", "Sprint / Crouch")),
                ("Z / RMB", LabLocalization.Text("Phóng to (lăn chuột chỉnh tiêu cự)", "Zoom (scroll adjusts lens)")),
                ("Alt", LabLocalization.Text("Khóa / thả con trỏ chuột", "Lock / release mouse cursor")),
                ("Esc", LabLocalization.Text("Tạm dừng / Đóng bảng", "Pause / Close overlay")));

            SetGroup(1, LabLocalization.Text("MẪU HÓA CHẤT & KHAY", "SAMPLES & TRAY"),
                ("E", LabLocalization.Text("Lấy mẫu · Đặt/lấy trên khay · Rửa bình", "Pick up · Stage on tray · Wash")),
                ("1 – 9", LabLocalization.Text("Chọn nhanh hóa chất phổ biến", "Quick-select common reagents")),
                ("Backspace / X", LabLocalization.Text("Cất mẫu đang cầm trên tay", "Put away the held sample")),
                ("[ / ]", LabLocalization.Text("Giảm / tăng lượng mẫu (g)", "Decrease / increase sample (g)")),
                ("I", LabLocalization.Text("Đổi lô sản phẩm đã tổng hợp", "Cycle synthesized batches")));

            SetGroup(2, LabLocalization.Text("BÌNH PHẢN ỨNG & NHIỆT", "VESSEL & TEMPERATURE"),
                ("F / E", LabLocalization.Text("Nạp từ khay · Bật quạt · Nối rửa khí", "Load from tray · Fan · Gas trap")),
                ("R / Shift+R", LabLocalization.Text("Tăng / giảm nhiệt bình ±25 °C", "Heat / cool vessel ±25 °C")),
                ("PgUp / PgDn", LabLocalization.Text("Điều chỉnh nhiệt bình đang chọn", "Adjust active vessel temperature")),
                ("F8", LabLocalization.Text("Pha loãng dung dịch trong bình", "Dilute solution in vessel")),
                ("C", LabLocalization.Text("Thu hồi sản phẩm vào kho", "Collect product into storage")));

            SetGroup(3, LabLocalization.Text("AN TOÀN & HỆ THỐNG", "SAFETY & INTERFACE"),
                ("F6 / F7", LabLocalization.Text("Mặt nạ lọc độc / Hệ rửa khí", "Respirator / Gas trap")),
                ("Tab / Q · B", LabLocalization.Text("Nhiệm vụ & nâng cấp / Cửa hàng", "Missions & build / Store")),
                ("O", LabLocalization.Text("Mở phòng thí nghiệm hữu cơ", "Open organic chemistry lab")),
                ("V · G", LabLocalization.Text("Chi tiết mẫu / Bật-tắt gợi ý", "Inspector details / Mission guide")),
                ("H · M / F9", LabLocalization.Text("Hướng dẫn này / Bật-tắt âm thanh", "This guide / Mute audio")),
                ("F10", LabLocalization.Text("Chế độ giảm chuyển động", "Reduced motion mode")));
        }

        private void SetGroup(int index, string header, params (string key, string label)[] items)
        {
            var group = controlGroups[index];
            group.Header.text = header;
            for (var i = 0; i < group.Rows.Count; i++)
            {
                if (i < items.Length)
                {
                    group.Rows[i].Key.text = items[i].key;
                    group.Rows[i].Label.text = items[i].label;
                }
            }
        }

        private void BuildFooter(Transform card)
        {
            // Make the whole label clickable, not only the small checkbox.
            var toggleGo = MakePanel("First Launch Toggle", card, Vector2.zero, Vector2.zero,
                new Vector2(36f, 20f), new Vector2(340f, 58f), Color.white);
            var toggleBtn = MakeQuietButton(toggleGo);
            toggleBtn.onClick.AddListener(ToggleFirstLaunchPreference);

            firstLaunchCheckBox = MakePanel("Check Box", toggleGo.transform, new Vector2(0f, 0.5f), new Vector2(0f, 0.5f),
                new Vector2(0f, -11f), new Vector2(22f, 11f), LabTheme.UiBackground).GetComponent<Image>();
            AddHairlineBorder(firstLaunchCheckBox.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, 0.55f));
            firstLaunchCheckMark = MakeText("Check Mark", firstLaunchCheckBox.transform, "✓", bodyFont, 15, FontStyle.Bold,
                LabTheme.UiBackground, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one, Vector2.zero, Vector2.zero);

            firstLaunchLabel = MakeText("Label", toggleGo.transform, "", bodyFont, 14, FontStyle.Normal,
                LabTheme.UiTextDim, TextAnchor.MiddleLeft,
                Vector2.zero, Vector2.one, new Vector2(34f, 0f), Vector2.zero);

            // Right: Pause Menu (secondary) & Start Experimenting (primary).
            if (onOpenPause != null)
            {
                var pauseBtn = MakeButton("Pause Menu Button", card,
                    new Vector2(1f, 0f), new Vector2(1f, 0f),
                    new Vector2(-476f, 18f), new Vector2(-286f, 60f),
                    LabTheme.UiButton, LabTheme.UiButtonHover, () =>
                    {
                        CommitSeenIfNeeded();
                        onOpenPause.Invoke();
                    }, out pauseButtonText, LabTheme.UiText);
                AddHairlineBorder(pauseBtn.transform, LabTheme.WithAlpha(LabTheme.UiTextDim, 0.25f));
            }

            var startBtnGo = MakeButton("Start Button", card,
                new Vector2(1f, 0f), new Vector2(1f, 0f),
                new Vector2(-268f, 18f), new Vector2(-36f, 60f),
                LabTheme.UiButtonPrimary, LabTheme.UiButtonPrimaryHover,
                CloseAndNotify, out startButtonText, LabTheme.UiBackground);
            startButton = startBtnGo.GetComponent<Button>();
        }

        private void ToggleFirstLaunchPreference()
        {
            showOnNextLaunch = !showOnNextLaunch;
            PlayerPrefs.SetInt(OnboardingSeenKey, showOnNextLaunch ? 0 : 1);
            PlayerPrefs.Save();
            UpdateToggleVisual();
        }

        private void UpdateToggleVisual()
        {
            if (firstLaunchCheckBox == null || firstLaunchCheckMark == null) return;
            firstLaunchCheckBox.color = showOnNextLaunch ? LabTheme.UiCyan : LabTheme.UiBackground;
            firstLaunchCheckMark.gameObject.SetActive(showOnNextLaunch);
        }

        private void CommitSeenIfNeeded()
        {
            if (!returnToLobby && !showOnNextLaunch && ShouldShowOnFirstPlay) MarkSeen();
        }

        private void CloseAndNotify()
        {
            CommitSeenIfNeeded();
            // ToggleOnboarding needs to see the open modal to restore its parent.
            if (onClose != null) onClose.Invoke();
            else Hide();
        }

        private static Button MakeQuietButton(GameObject go)
        {
            var btn = go.AddComponent<Button>();
            btn.targetGraphic = go.GetComponent<Image>();
            var colors = btn.colors;
            colors.normalColor = Color.clear;
            colors.highlightedColor = colors.selectedColor = LabTheme.UiButtonHover;
            colors.pressedColor = LabTheme.UiButtonPressed;
            colors.fadeDuration = 0f;
            btn.colors = colors;
            return btn;
        }

        private Button CreateTabButton(
            string name,
            Transform parent,
            float left,
            float width,
            Action onClick,
            out Text label,
            out Image underline)
        {
            var go = MakePanel(name, parent, Vector2.zero, new Vector2(0f, 1f),
                new Vector2(left, 0f), new Vector2(left + width, 0f), Color.white);
            var btn = MakeQuietButton(go);
            btn.onClick.AddListener(() => onClick());

            label = MakeText("Label", go.transform, "", bodyFont, 15, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                new Vector2(8f, 3f), new Vector2(-8f, 0f));
            underline = MakePanel("Active Bar", go.transform, Vector2.zero, new Vector2(1f, 0f),
                Vector2.zero, new Vector2(0f, 2f), LabTheme.UiCyan).GetComponent<Image>();
            return btn;
        }

        private void SelectTab(int index)
        {
            activeTabIndex = index;
            workflowTab.SetActive(index == 0);
            controlsTab.SetActive(index == 1);

            tabWorkflowBar.gameObject.SetActive(index == 0);
            tabControlsBar.gameObject.SetActive(index == 1);
            tabWorkflowText.color = index == 0 ? LabTheme.UiText : LabTheme.UiTextDim;
            tabControlsText.color = index == 1 ? LabTheme.UiText : LabTheme.UiTextDim;
        }

        private static GameObject MakePanel(
            string name,
            Transform parent,
            Vector2 anchorMin,
            Vector2 anchorMax,
            Vector2 offsetMin,
            Vector2 offsetMax,
            Color color)
        {
            var go = new GameObject(name, typeof(RectTransform), typeof(Image));
            go.transform.SetParent(parent, false);
            var rect = (RectTransform)go.transform;
            rect.anchorMin = anchorMin;
            rect.anchorMax = anchorMax;
            rect.offsetMin = offsetMin;
            rect.offsetMax = offsetMax;
            var image = go.GetComponent<Image>();
            image.color = color;
            image.raycastTarget = color.a > 0.001f;
            return go;
        }

        private static Text MakeText(
            string name,
            Transform parent,
            string content,
            Font font,
            int size,
            FontStyle style,
            Color color,
            TextAnchor alignment,
            Vector2 anchorMin,
            Vector2 anchorMax,
            Vector2 offsetMin,
            Vector2 offsetMax)
        {
            var go = new GameObject(name, typeof(RectTransform), typeof(Text));
            go.transform.SetParent(parent, false);
            var rect = (RectTransform)go.transform;
            rect.anchorMin = anchorMin;
            rect.anchorMax = anchorMax;
            rect.offsetMin = offsetMin;
            rect.offsetMax = offsetMax;
            var text = go.GetComponent<Text>();
            text.text = content;
            text.font = font;
            text.fontSize = size;
            text.fontStyle = style;
            text.color = color;
            text.alignment = alignment;
            text.horizontalOverflow = HorizontalWrapMode.Wrap;
            text.verticalOverflow = VerticalWrapMode.Overflow;
            text.raycastTarget = false;
            return text;
        }

        private GameObject MakeButton(
            string name,
            Transform parent,
            Vector2 anchorMin,
            Vector2 anchorMax,
            Vector2 offsetMin,
            Vector2 offsetMax,
            Color normalColor,
            Color hoverColor,
            Action onClick,
            out Text label,
            Color textColor)
        {
            var go = MakePanel(name, parent, anchorMin, anchorMax, offsetMin, offsetMax, Color.white);
            var image = go.GetComponent<Image>();
            image.raycastTarget = true;
            var btn = go.AddComponent<Button>();
            btn.targetGraphic = image;
            var colors = btn.colors;
            colors.normalColor = normalColor;
            colors.highlightedColor = hoverColor;
            colors.pressedColor = Color.Lerp(normalColor, Color.black, 0.2f);
            colors.selectedColor = hoverColor;
            colors.fadeDuration = 0.08f;
            btn.colors = colors;
            btn.onClick.AddListener(() => onClick());

            label = MakeText("Label", go.transform, "", bodyFont, 15, FontStyle.Bold,
                textColor, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                new Vector2(10f, 0f), new Vector2(-10f, 0f));
            return go;
        }

        private static void AddHairlineBorder(Transform parent, Color color)
        {
            MakePanel("Border Top", parent, new Vector2(0f, 1f), Vector2.one, new Vector2(0f, -1f), Vector2.zero, color)
                .GetComponent<Image>().raycastTarget = false;
            MakePanel("Border Bottom", parent, Vector2.zero, new Vector2(1f, 0f), Vector2.zero, new Vector2(0f, 1f), color)
                .GetComponent<Image>().raycastTarget = false;
            MakePanel("Border Left", parent, Vector2.zero, new Vector2(0f, 1f), Vector2.zero, new Vector2(1f, 0f), color)
                .GetComponent<Image>().raycastTarget = false;
            MakePanel("Border Right", parent, new Vector2(1f, 0f), Vector2.one, new Vector2(-1f, 0f), Vector2.zero, color)
                .GetComponent<Image>().raycastTarget = false;
        }
    }
}
