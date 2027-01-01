using System.Collections;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    /// <summary>
    /// Crisp, minimal startup loading overlay (Anti-AI-Slop).
    /// Fades out smoothly in unscaled time, or hides instantly when ReducedMotion is active.
    /// </summary>
    public sealed class LabLoadingScreen : MonoBehaviour
    {
        private static readonly (string vi, string en)[] Tips =
        {
            ("Luôn đặt mẫu hóa chất lên khay chuẩn bị trước khi nạp vào bình phản ứng.",
                "Always stage held chemicals on the preparation tray before loading a vessel."),
            ("Với phản ứng sinh khí độc hoặc dễ cháy, bật quạt tủ hút và kiểm tra bình rửa khí.",
                "For toxic or flammable gas reactions, enable the hood fan and gas wash train."),
            ("Nâng cấp thêm các module 3D trong Cửa hàng & Xây dựng (Tab / B) để giảm quá nhiệt và mở rộng kho lô.",
                "Build 3D lab modules in Shop & Builder (Tab / B) to cut thermal overload and expand storage."),
            ("Nhấn V khi cần xem thông số chi tiết; giữ màn hình thông thoáng khi quan sát phản ứng.",
                "Press V when you want full details; keep the flask clear while observing reactions."),
            ("Pha loãng bình bằng F8 trước khi thử nghiệm nhánh HNO₃ loãng với đồng.",
                "Dilute the vessel with F8 before testing the dilute HNO₃ pathway with copper.")
        };

        private CanvasGroup canvasGroup;
        private Image progressFill;
        private Text subtitleText;
        private Text phaseText;
        private Text percentText;
        private Text badgeText;
        private Text tipText;
        private int tipIndex;
        private Coroutine fadeRoutine;

        public bool Visible => gameObject.activeSelf;

        public static LabLoadingScreen Create(Transform parent = null)
        {
            var go = new GameObject("Lab Loading Screen", typeof(RectTransform), typeof(Canvas), typeof(CanvasScaler),
                typeof(GraphicRaycaster), typeof(CanvasGroup));
            if (parent != null) go.transform.SetParent(parent, false);

            var canvas = go.GetComponent<Canvas>();
            canvas.renderMode = RenderMode.ScreenSpaceOverlay;
            canvas.sortingOrder = 250;

            var scaler = go.GetComponent<CanvasScaler>();
            scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
            scaler.referenceResolution = new Vector2(LabTheme.ReferenceWidth, LabTheme.ReferenceHeight);
            scaler.matchWidthOrHeight = 1f;

            var screen = go.AddComponent<LabLoadingScreen>();
            screen.Build();
            return screen;
        }

        private void Build()
        {
            canvasGroup = GetComponent<CanvasGroup>();
            canvasGroup.alpha = 1f;
            canvasGroup.blocksRaycasts = true;
            canvasGroup.interactable = false;

            var bodyFont = LabTheme.CreateBodyFont(20);
            var monoFont = LabTheme.CreateMonoFont(18);
            tipIndex = (int)((uint)System.Environment.TickCount % (uint)Tips.Length);

            // Deep graphite backdrop (#0F1418)
            var bg = Box(transform, "Backdrop", LabTheme.UiBackground);
            bg.GetComponent<Image>().raycastTarget = true;
            Anchor(bg, 0f, 0f, 1f, 1f);

            // Centered content column (safe at 16:9, 16:10, and 21:9)
            var column = Rect(transform, "Loading Column");
            Anchor(column, .5f, .5f, .5f, .5f);
            column.sizeDelta = new Vector2(680f, 280f);

            // Thin split accent bar (teal + warm amber tip)
            var accentLeft = Box(column, "Accent Teal", LabTheme.UiCyan);
            Anchor(accentLeft, 0f, .96f, .16f, .978f);
            var accentRight = Box(column, "Accent Amber", LabTheme.UiAccent);
            Anchor(accentRight, .168f, .96f, .215f, .978f);

            // Wordmark
            var wordmark = MakeText(column, "Wordmark", "CHEMISTRY LAB 3D", bodyFont, 44, LabTheme.UiText, TextAnchor.MiddleLeft);
            wordmark.fontStyle = FontStyle.Bold;
            Anchor(wordmark.rectTransform, 0f, .70f, 1f, .94f);

            subtitleText = MakeText(column, "Subtitle",
                LabLocalization.Text("Mô phỏng hóa học desktop 3D", "Desktop 3D Chemistry Simulation"),
                bodyFont, 18, LabTheme.UiTextDim, TextAnchor.MiddleLeft);
            Anchor(subtitleText.rectTransform, 0f, .59f, .72f, .71f);

            // Hardware tier badge (top-right aligned with subtitle)
            badgeText = MakeText(column, "Hardware Badge", "", monoFont, 15, LabTheme.UiCyan, TextAnchor.MiddleRight);
            Anchor(badgeText.rectTransform, .68f, .59f, 1f, .71f);

            // Progress bar track + fill
            var track = Box(column, "Progress Track", LabTheme.GraphiteRaised);
            Anchor(track, 0f, .43f, 1f, .458f);
            var fillRect = Box(track, "Progress Fill", LabTheme.UiCyan);
            Anchor(fillRect, 0f, 0f, 0f, 1f);
            progressFill = fillRect.GetComponent<Image>();

            // Phase + percentage line
            phaseText = MakeText(column, "Phase Label",
                LabLocalization.Text("Đang khởi tạo phòng thí nghiệm…", "Initializing laboratory…"),
                bodyFont, 18, LabTheme.UiText, TextAnchor.MiddleLeft);
            phaseText.horizontalOverflow = HorizontalWrapMode.Wrap;
            phaseText.verticalOverflow = VerticalWrapMode.Truncate;
            phaseText.resizeTextForBestFit = true;
            phaseText.resizeTextMinSize = 13;
            phaseText.resizeTextMaxSize = 18;
            Anchor(phaseText.rectTransform, 0f, .29f, .82f, .41f);

            percentText = MakeText(column, "Percent Label", "0%", monoFont, 18, LabTheme.UiAccent, TextAnchor.MiddleRight);
            Anchor(percentText.rectTransform, .82f, .29f, 1f, .41f);

            // Subtle divider
            var divider = Box(column, "Tip Divider", new Color(LabTheme.UiTextMuted.r, LabTheme.UiTextMuted.g, LabTheme.UiTextMuted.b, .28f));
            Anchor(divider, 0f, .225f, 1f, .232f);

            // Single concise safety/gameplay tip
            var tip = Tips[tipIndex];
            tipText = MakeText(column, "Tip Label", LabLocalization.Text(tip.vi, tip.en), bodyFont, 16, LabTheme.UiTextDim, TextAnchor.UpperLeft);
            tipText.horizontalOverflow = HorizontalWrapMode.Wrap;
            tipText.verticalOverflow = VerticalWrapMode.Truncate;
            tipText.resizeTextForBestFit = true;
            tipText.resizeTextMinSize = 12;
            tipText.resizeTextMaxSize = 16;
            tipText.lineSpacing = 1.22f;
            Anchor(tipText.rectTransform, 0f, 0f, 1f, .19f);
        }

        public void ShowFatalError(string message)
        {
            if (fadeRoutine != null)
            {
                StopCoroutine(fadeRoutine);
                fadeRoutine = null;
            }
            gameObject.SetActive(true);
            // Boot can fail before the normal HUD creates the EventSystem.
            var events = FindAnyObjectByType<EventSystem>();
            if (events == null)
                events = new GameObject("Startup Error Input", typeof(EventSystem), typeof(StandaloneInputModule))
                    .GetComponent<EventSystem>();
            else if (events.GetComponent<BaseInputModule>() == null)
                events.gameObject.AddComponent<StandaloneInputModule>();
            if (canvasGroup != null)
            {
                canvasGroup.alpha = 1f;
                canvasGroup.blocksRaycasts = true;
                canvasGroup.interactable = true;
            }
            if (phaseText != null)
            {
                phaseText.color = LabTheme.UiHazard;
                phaseText.text = LabLocalization.Text("Khởi tạo thất bại", "Startup failed");
            }
            if (percentText != null)
            {
                percentText.color = LabTheme.UiHazard;
                percentText.text = "ERR";
            }
            if (progressFill != null)
            {
                progressFill.color = LabTheme.UiHazard;
                progressFill.rectTransform.anchorMax = new Vector2(1f, 1f);
            }
            if (tipText != null)
            {
                tipText.color = LabTheme.UiText;
                tipText.text = (string.IsNullOrWhiteSpace(message)
                    ? LabLocalization.Text("Đã xảy ra lỗi không xác định khi tải phòng thí nghiệm.",
                        "An unexpected error occurred while loading the laboratory.")
                    : message);
            }

            if (transform.Find("Loading Column/Quit Button") == null)
            {
                var column = transform.Find("Loading Column");
                if (column != null)
                {
                    var btnRect = Box(column, "Quit Button", LabTheme.UiButton);
                    Anchor(btnRect, .72f, -.22f, 1f, -.06f);
                    var btnImg = btnRect.GetComponent<Image>();
                    btnImg.raycastTarget = true;
                    var btn = btnRect.gameObject.AddComponent<Button>();
                    btn.targetGraphic = btnImg;
                    btn.navigation = new Navigation { mode = Navigation.Mode.None };
                    events.SetSelectedGameObject(btn.gameObject);
                    btn.onClick.AddListener(() =>
                    {
#if UNITY_EDITOR
                        UnityEditor.EditorApplication.isPlaying = false;
#else
                        Application.Quit(1);
#endif
                    });
                    var label = MakeText(btnRect, "Label", LabLocalization.Text("Thoát", "Quit"),
                        LabTheme.CreateBodyFont(16), 16, LabTheme.UiText, TextAnchor.MiddleCenter);
                    label.fontStyle = FontStyle.Bold;
                    Anchor(label.rectTransform, 0f, 0f, 1f, 1f);
                }
            }
        }

        public void SetProgress(float value01, string phaseVi, string phaseEn, string hardwareBadge = null)
        {
            if (fadeRoutine != null)
            {
                StopCoroutine(fadeRoutine);
                fadeRoutine = null;
            }
            if (!gameObject.activeSelf) gameObject.SetActive(true);
            if (canvasGroup != null)
            {
                canvasGroup.alpha = 1f;
                canvasGroup.blocksRaycasts = true;
            }

            var clamped = Mathf.Clamp01(value01);
            if (progressFill != null)
            {
                var rt = progressFill.rectTransform;
                rt.anchorMax = new Vector2(clamped, 1f);
            }
            if (percentText != null)
                percentText.text = Mathf.RoundToInt(clamped * 100f) + "%";
            if (phaseText != null)
                phaseText.text = LabLocalization.Text(phaseVi ?? "", phaseEn ?? "");
            if (subtitleText != null)
                subtitleText.text = LabLocalization.Text("Mô phỏng hóa học desktop 3D", "Desktop 3D Chemistry Simulation");
            if (badgeText != null && hardwareBadge != null)
                badgeText.text = hardwareBadge;
            if (tipText != null)
            {
                var tip = Tips[tipIndex];
                tipText.text = LabLocalization.Text(tip.vi, tip.en);
            }
        }

        public void Hide(bool instant = false)
        {
            if (fadeRoutine != null)
            {
                StopCoroutine(fadeRoutine);
                fadeRoutine = null;
            }
            if (instant || LabAccessibility.ReducedMotion || !gameObject.activeInHierarchy || canvasGroup == null)
            {
                if (canvasGroup != null)
                {
                    canvasGroup.alpha = 0f;
                    canvasGroup.blocksRaycasts = false;
                }
                gameObject.SetActive(false);
                return;
            }
            fadeRoutine = StartCoroutine(FadeOut());
        }

        private IEnumerator FadeOut()
        {
            const float duration = .25f;
            var elapsed = 0f;
            var startAlpha = canvasGroup.alpha;
            // Keep the lobby inert for both pointer and keyboard until it is visible.
            var events = EventSystem.current;
            var navigation = events != null && events.sendNavigationEvents;
            var selected = events != null ? events.currentSelectedGameObject : null;
            if (navigation) events.sendNavigationEvents = false;
            try
            {
                while (elapsed < duration)
                {
                    elapsed += Time.unscaledDeltaTime;
                    canvasGroup.alpha = Mathf.Lerp(startAlpha, 0f, Mathf.Clamp01(elapsed / duration));
                    yield return null;
                }
            }
            finally
            {
                if (events != null && navigation) events.sendNavigationEvents = true;
            }
            if (events != null && events.currentSelectedGameObject == null && selected != null && selected.activeInHierarchy)
                events.SetSelectedGameObject(selected);
            canvasGroup.alpha = 0f;
            canvasGroup.blocksRaycasts = false;
            fadeRoutine = null;
            gameObject.SetActive(false);
        }

        private static RectTransform Rect(Transform parent, string name)
        {
            var go = new GameObject(name, typeof(RectTransform));
            go.layer = parent.gameObject.layer;
            go.transform.SetParent(parent, false);
            return (RectTransform)go.transform;
        }

        private static RectTransform Box(Transform parent, string name, Color color)
        {
            var rect = Rect(parent, name);
            var img = rect.gameObject.AddComponent<Image>();
            img.color = color;
            img.raycastTarget = false;
            return rect;
        }

        private static Text MakeText(Transform parent, string name, string value, Font font, int size, Color color, TextAnchor align)
        {
            var rect = Rect(parent, name);
            var text = rect.gameObject.AddComponent<Text>();
            text.font = font;
            text.fontSize = size;
            text.color = color;
            text.alignment = align;
            text.supportRichText = false;
            text.raycastTarget = false;
            text.text = value;
            return text;
        }

        private static void Anchor(RectTransform rect, float x0, float y0, float x1, float y1)
        {
            rect.anchorMin = new Vector2(x0, y0);
            rect.anchorMax = new Vector2(x1, y1);
            rect.offsetMin = Vector2.zero;
            rect.offsetMax = Vector2.zero;
        }
    }
}
