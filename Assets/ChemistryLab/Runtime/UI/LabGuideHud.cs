using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

namespace ChemistryLab.Desktop
{
    public sealed partial class DesktopLabHud
    {
        private static readonly string[] PhaseLabelsEn = { "1 Pick", "2 Tray", "3 Vessel", "4 Collect/Wash" };
        private static readonly string[] PhaseLabelsVi = { "1 Lấy", "2 Khay", "3 Bình", "4 Thu/Rửa" };

        private RectTransform objectiveRail, guideCard, guideSafetyPanel, guideInputs, guideAction, guideMarker;
        private RectTransform guidePhaseBar;
        private readonly Image[] guidePhaseBgs = new Image[4];
        private readonly Image[] guidePhaseLines = new Image[4];
        private readonly Text[] guidePhaseLabels = new Text[4];
        private int guidePhase = -1;
        private Text guideToggle, guideKey, guideStep, markerCaption, markerArrow;
        private readonly List<Text> inputLabels = new List<Text>();
        private int inputCount;
        private Vector3? guidePoint;
        private BoxCollider guideTray;
        private string markerName;
        private int markerDecimetres;

        private void CreateMissionGuide(Transform parent)
        {
            var top = new Vector2(0f, 1f);
            var card = CreatePanel("Mission", parent, top, top, top,
                new Vector2(16f, -186f), new Vector2(438f, -58f), Color.clear);
            guideCard = (RectTransform)card.transform;
            Hairline(guideCard, LabTheme.WithAlpha(LabTheme.UiTextDim, .35f));
            missionStatusText = CreateText("Mission Progress", guideCard, "", bodyFont, 16,
                FontStyle.Bold, LabTheme.UiCyan, TextAnchor.MiddleLeft, top, Vector2.one,
                new Vector2(15f, -27f), new Vector2(-115f, -2f));
            guideToggle = CreateText("Guide shortcut", guideCard, "", bodyFont, 15,
                FontStyle.Bold, LabTheme.UiText, TextAnchor.MiddleRight, Vector2.one, Vector2.one,
                new Vector2(-113f, -27f), new Vector2(-14f, -2f));
            missionText = CreateText("Mission Text", guideCard, "", bodyFont, 19, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleLeft, top, Vector2.one,
                new Vector2(15f, -57f), new Vector2(-14f, -26f));

            missionText.resizeTextMinSize = 11;
            guideInputs = (RectTransform)CreatePanel("Mission samples", guideCard, top, Vector2.one, top,
                new Vector2(15f, -86f), new Vector2(-14f, -58f), Color.clear).transform;
            var row = guideInputs.gameObject.AddComponent<HorizontalLayoutGroup>();
            row.spacing = 6f;
            row.childControlWidth = row.childControlHeight = true;
            row.childForceExpandWidth = row.childForceExpandHeight = true;

            guidePhaseBar = (RectTransform)CreatePanel("Guide phase strip", guideCard, top, Vector2.one, top,
                new Vector2(15f, -110f), new Vector2(-14f, -90f), Color.clear).transform;
            var phaseRow = guidePhaseBar.gameObject.AddComponent<HorizontalLayoutGroup>();
            phaseRow.spacing = 4f;
            phaseRow.childControlWidth = phaseRow.childControlHeight = true;
            phaseRow.childForceExpandWidth = phaseRow.childForceExpandHeight = true;
            for (var i = 0; i < 4; i++)
            {
                var stepChip = CreatePanel("Phase " + (i + 1), guidePhaseBar, Vector2.zero, Vector2.one,
                    Vector2.zero, Vector2.zero, Vector2.zero, LabTheme.WithAlpha(LabTheme.UiBackground, 0.45f));
                guidePhaseBgs[i] = stepChip.GetComponent<Image>();
                guidePhaseBgs[i].raycastTarget = false;
                var line = CreatePanel("Indicator", stepChip.transform, Vector2.zero, Vector2.right,
                    Vector2.zero, Vector2.zero, new Vector2(0f, 2f), Color.clear).GetComponent<Image>();
                line.raycastTarget = false;
                guidePhaseLines[i] = line;
                var lbl = CreateText("Phase label", stepChip.transform, "", bodyFont, 12, FontStyle.Bold,
                    LabTheme.UiTextDim, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                    new Vector2(2f, 2f), new Vector2(-2f, 0f));
                lbl.resizeTextForBestFit = true;
                lbl.resizeTextMinSize = 10;
                lbl.resizeTextMaxSize = 12;
                guidePhaseLabels[i] = lbl;
            }
            guidePhaseBar.gameObject.SetActive(false);

            guideAction = (RectTransform)CreatePanel("Next action", guideCard, Vector2.zero, Vector2.right,
                Vector2.zero, new Vector2(14f, 5f), new Vector2(-14f, 35f), Color.clear).transform;
            var cap = CreatePanel("Action keycap", guideAction, Vector2.zero, top, Vector2.zero,
                Vector2.zero, new Vector2(40f, 0f), LabTheme.UiAccent);
            guideKey = CreateText("Action key", cap.transform, "", bodyFont, 17, FontStyle.Bold,
                LabTheme.UiBackground, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one, Vector2.right * 4f, Vector2.left * 4f);
            guideStep = CreateText("Guide instruction", guideAction, "", bodyFont, 17, FontStyle.Bold,
                LabTheme.UiText, TextAnchor.MiddleLeft, Vector2.zero, Vector2.one, Vector2.right * 50f, Vector2.zero);

            var center = Vector2.one * .5f;
            var marker = CreatePanel("Mission waypoint", parent, center, center, center,
                new Vector2(-90f, -18f), new Vector2(90f, 18f), LabTheme.WithAlpha(LabTheme.UiCard, .90f));
            guideMarker = (RectTransform)marker.transform;
            markerCaption = CreateText("Waypoint label", guideMarker, "", bodyFont, 16, FontStyle.Bold,
                LabTheme.UiCyan, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one, Vector2.right * 8f, Vector2.left * 8f);
            markerArrow = CreateText("Waypoint arrow", guideMarker, "↑", bodyFont, 29, FontStyle.Bold,
                LabTheme.UiAccent, TextAnchor.MiddleCenter, center, center,
                new Vector2(-18f, -18f), new Vector2(18f, 18f));
            var outline = markerArrow.gameObject.AddComponent<Outline>();
            outline.effectColor = LabTheme.UiBackground;
            outline.effectDistance = new Vector2(1.5f, -1.5f);
            marker.SetActive(false);
        }

        internal void ClearGuideInputs()
        {
            foreach (var label in inputLabels) label.transform.parent.gameObject.SetActive(false);
            inputCount = 0;
        }

        internal void AddGuideInput(string formula, bool loaded)
        {
            if (!game.MissionGuideEnabled) return;
            if (inputCount == inputLabels.Count)
            {
                var chip = CreatePanel("Sample status", guideInputs, Vector2.zero, Vector2.one, Vector2.zero,
                    Vector2.zero, Vector2.zero, LabTheme.UiButtonHover);
                inputLabels.Add(CreateText("Required sample", chip.transform, "", bodyFont, 16, FontStyle.Bold,
                    LabTheme.UiText, TextAnchor.MiddleCenter, Vector2.zero, Vector2.one,
                    Vector2.right * 3f, Vector2.left * 3f));
            }
            var label = inputLabels[inputCount++];
            var surface = label.transform.parent.GetComponent<Image>();
            surface.gameObject.SetActive(true);
            surface.color = Color.clear;
            label.color = loaded ? LabTheme.UiSuccess : LabTheme.UiTextDim;
            formula = ChemicalFormulaFormatter.FormatFormula(formula);
            label.text = loaded ? formula + LabLocalization.Text(" · Đã nạp", " · Loaded") : formula;
        }

        internal void SetGuidePhase(int phase)
        {
            guidePhase = phase < 0 ? -1 : Mathf.Clamp(phase, 0, 3);
            if (guidePhaseBar == null) return;
            var show = game.MissionGuideEnabled && guidePhase >= 0;
            guidePhaseBar.gameObject.SetActive(show);
            if (!show) return;

            var labels = LabLocalization.IsEnglish ? PhaseLabelsEn : PhaseLabelsVi;

            for (var i = 0; i < 4; i++)
            {
                guidePhaseLabels[i].text = labels[i];
                if (i == guidePhase)
                {
                    guidePhaseBgs[i].color = LabTheme.WithAlpha(LabTheme.UiAccent, 0.16f);
                    guidePhaseLines[i].color = LabTheme.UiAccent;
                    guidePhaseLabels[i].color = LabTheme.UiText;
                }
                else if (i < guidePhase)
                {
                    guidePhaseBgs[i].color = LabTheme.WithAlpha(LabTheme.UiSuccess, 0.10f);
                    guidePhaseLines[i].color = LabTheme.WithAlpha(LabTheme.UiSuccess, 0.65f);
                    guidePhaseLabels[i].color = LabTheme.WithAlpha(LabTheme.UiSuccess, 0.90f);
                }
                else
                {
                    guidePhaseBgs[i].color = LabTheme.WithAlpha(LabTheme.UiBackground, 0.32f);
                    guidePhaseLines[i].color = LabTheme.WithAlpha(LabTheme.UiTextDim, 0.20f);
                    guidePhaseLabels[i].color = LabTheme.UiTextDim;
                }
            }
        }

        internal void SetGuideStep(string key, string instruction, Vector3? point = null,
            string label = null, BoxCollider tray = null)
        {
            var enabled = game.MissionGuideEnabled;
            guideToggle.text = enabled ? LabLocalization.Text("G · Ẩn gợi ý", "G · Hide tips")
                : LabLocalization.Text("G · Gợi ý", "G · Show tips");
            guideAction.gameObject.SetActive(enabled);
            var showPhase = enabled && guidePhase >= 0 && guidePhaseBar != null;
            if (guidePhaseBar != null)
            {
                guidePhaseBar.gameObject.SetActive(showPhase);
                if (showPhase)
                {
                    SetGuidePhase(guidePhase);
                    var topY = inputCount == 0 ? -61f : -90f;
                    guidePhaseBar.offsetMax = new Vector2(-14f, topY);
                    guidePhaseBar.offsetMin = new Vector2(15f, topY - 20f);
                }
            }
            var extraPhaseHeight = showPhase ? 24f : 0f;
            var height = !enabled ? 60f : (inputCount == 0 ? 97f : 128f) + extraPhaseHeight;
            guideCard.SetSizeWithCurrentAnchors(RectTransform.Axis.Vertical, height);
            objectiveRail.SetSizeWithCurrentAnchors(RectTransform.Axis.Vertical, ReactionPresentationVisible ? 42 : 114 + height);
            guideSafetyPanel.anchoredPosition = new Vector2(16f, -58f - height);
            guidePoint = enabled ? point : null;
            guideTray = tray;
            markerName = label;
            markerDecimetres = -1;
            if (!enabled) return;
            var width = key.Length > 3 ? 105f : 43f;
            ((RectTransform)guideKey.transform.parent).SetSizeWithCurrentAnchors(RectTransform.Axis.Horizontal, width);
            guideKey.text = key;
            guideStep.rectTransform.offsetMin = Vector2.right * (width + 10f);
            guideStep.resizeTextMinSize = 11;
            guideStep.lineSpacing = 1f;
            guideStep.text = instruction;
        }

        // At the starting view a bottle can occlude the centre of the tray. Prefer
        // a visible part of the same collider without changing interaction reach.
        private Vector3 TrayAim(Vector3 origin, Vector3 center)
        {
            bool Direct(Vector3 point)
            {
                var delta = point - origin;
                return Physics.Raycast(origin, delta, out var hit, delta.magnitude,
                    Physics.DefaultRaycastLayers, QueryTriggerInteraction.Ignore) && hit.collider == guideTray;
            }
            if (Direct(center)) return center;
            var offset = Vector3.right * (guideTray.bounds.extents.x * .7f);
            if (Direct(center - offset)) return center - offset;
            return Direct(center + offset) ? center + offset : center;
        }

        // Project into the safe HUD after camera movement. Only the marker moves;
        // mission text and sample states update when the corresponding gameplay state changes.
        public void PositionGuideMarker(Camera camera)
        {
            var show = guidePoint.HasValue && camera != null && Time.timeScale > 0f
                && !OperationsVisible && !ReactionPresentationVisible && !game.ReactionCameraActive;
            if (guideMarker.gameObject.activeSelf != show) guideMarker.gameObject.SetActive(show);
            if (!show) return;

            var world = guidePoint.Value;
            if (guideTray != null) world = TrayAim(camera.transform.position, world);
            var viewport = camera.WorldToViewportPoint(world);
            var rect = ((RectTransform)gameplayHud.transform).rect;
            var target = new Vector2((viewport.x - .5f) * rect.width, (viewport.y - .5f) * rect.height);
            if (viewport.z <= 0f)
            {
                var side = Vector3.Dot(camera.transform.right, world - camera.transform.position);
                target = Vector2.right * (side < 0f ? -rect.width : rect.width);
            }
            var dm = Mathf.RoundToInt(Vector3.Distance(camera.transform.position, world) * 10f);
            if (markerDecimetres != dm)
            {
                markerDecimetres = dm;
                markerCaption.text = markerName + "  ·  " + (dm * .1f).ToString("0.0") + " m";
            }

            var half = rect.size * .5f;
            var position = target + Vector2.up * (guideTray != null ? 64f : 95f);
            var rightLimit = half.x - (InspectorVisible ? 555f : 128f);
            position.x = Mathf.Clamp(position.x, -half.x + 128f, rightLimit);
            position.y = Mathf.Clamp(position.y, -half.y + 205f, half.y - 160f);
            // Keep clear of the objective, vitals, reticle and interaction prompt.
            if (position.y > half.y - 334f && position.x < -half.x + 540f)
            {
                if (target.x < -half.x) position.y = Mathf.Min(0f, half.y - 334f);
                else position.x = -half.x + 540f;
            }
            if (Mathf.Abs(position.x) < 455f && position.y > -210f && position.y < 60f)
                position.y = position.y < -75f ? -210f : 60f;
            guideMarker.anchoredPosition = position;
            var direction = (target - position).normalized;
            if (direction == Vector2.zero) direction = Vector2.down;
            var arrow = markerArrow.rectTransform;
            arrow.anchoredPosition = direction * (25f + 1f / Mathf.Max(Mathf.Abs(direction.x) / 90f,
                Mathf.Abs(direction.y) / 18f));
            arrow.localRotation = Quaternion.Euler(0f, 0f, Vector2.SignedAngle(Vector2.up, direction));
        }
    }
}
