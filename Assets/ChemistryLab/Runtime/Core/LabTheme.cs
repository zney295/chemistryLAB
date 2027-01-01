using UnityEngine;

namespace ChemistryLab.Desktop
{
    /// <summary>
    /// Named presentation tokens for the native desktop laboratory.
    /// UI colours live here; scientific sample colours remain chemistry data.
    /// </summary>
    public static class LabTheme
    {
        public static readonly Color Paper = FromHex("#F4F1EC");
        public static readonly Color PaperRaised = FromHex("#FBF9F5");
        public static readonly Color PaperDeep = FromHex("#E8E3DC");
        public static readonly Color Ink = FromHex("#1C2227");
        public static readonly Color InkSoft = FromHex("#465058");
        public static readonly Color Muted = FromHex("#6B747A");
        public static readonly Color Rule = FromHex("#C9C5BE");
        public static readonly Color RuleStrong = FromHex("#97948E");
        public static readonly Color Accent = FromHex("#D8573E");
        public static readonly Color AccentDeep = FromHex("#A63F2C");
        public static readonly Color AccentInk = FromHex("#FFF8F1");
        public static readonly Color Graphite = FromHex("#151C22");
        public static readonly Color GraphiteRaised = FromHex("#202A31");
        public static readonly Color GraphiteInk = FromHex("#EDF2F2");
        public static readonly Color Safe = FromHex("#3DA77D");
        public static readonly Color Warning = FromHex("#B54E39");
        public static readonly Color Focus = FromHex("#F17A59");
        public static readonly Color Glass = FromHex("#B8DDE1");
        public static readonly Color Steel = FromHex("#82939A");
        public static readonly Color SteelDark = FromHex("#45565E");
        public static readonly Color Bench = FromHex("#D8E1E1");
        public static readonly Color BenchTop = FromHex("#EFF2EF");
        public static readonly Color Wall = FromHex("#C8D5D7");
        public static readonly Color WallSecondary = FromHex("#AFBFC2");
        public static readonly Color Floor = FromHex("#87989E");
        public static readonly Color FloorRule = FromHex("#677A82");
        public static readonly Color Coat = FromHex("#E7EEEC");
        public static readonly Color Glove = FromHex("#476D95");

        // Cool work surfaces with warm markers for formulas and current actions.
        public static readonly Color UiBackground = FromHex("#0F1418");
        public static readonly Color UiPanel = FromHex("#171D20");
        public static readonly Color UiCard = WithAlpha(UiBackground, .72f);
        public static readonly Color UiCardHeader = FromHex("#20292B");
        public static readonly Color UiBorder = FromHex("#232B36");
        public static readonly Color UiBorderSubtle = FromHex("#19202A");
        public static readonly Color UiBorderGlow = FromHex("#DF9E42");
        public static readonly Color UiAccent = FromHex("#E5A23C");
        public static readonly Color UiAccentMuted = FromHex("#A87A28");
        public static readonly Color UiCyan = FromHex("#52C7B8");
        public static readonly Color UiCyanDim = FromHex("#477F79");
        public static readonly Color UiText = FromHex("#F2F0EA");
        public static readonly Color UiTextDim = FromHex("#A9B4BC");
        public static readonly Color UiTextMuted = FromHex("#64748B");
        public static readonly Color UiButton = FromHex("#293337");
        public static readonly Color UiButtonHover = FromHex("#3B494C");
        public static readonly Color UiButtonPressed = FromHex("#1C2529");
        public static readonly Color UiButtonPrimary = FromHex("#35A89C");
        public static readonly Color UiButtonPrimaryHover = FromHex("#4FC2B5");
        public static readonly Color UiButtonPrimaryPressed = FromHex("#28857B");
        public static readonly Color UiSuccess = FromHex("#34C77B");
        public static readonly Color UiHazard = FromHex("#F06A72");
        public static readonly Color UiWarningAmber = FromHex("#E88D2A");
        public static readonly Color UiFormula = FromHex("#F0C36D");
        public static readonly Color UiEquation = FromHex("#F2F0EA");

        public const int ReferenceWidth = 1920;
        public const int ReferenceHeight = 1080;

        public const float Space2Xs = 4f;
        public const float SpaceXs = 8f;
        public const float SpaceSm = 12f;
        public const float SpaceMd = 16f;
        public const float SpaceLg = 24f;
        public const float SpaceXl = 40f;

        public const float DurationMicro = 0.12f;
        public const float DurationShort = 0.22f;
        public const float DurationLong = 0.42f;

        public static Font CreateBodyFont(int size = 16)
        {
            return CreateFont(
                new[] { "Segoe UI", "Segoe UI Symbol", "Cambria Math", "Arial" },
                size);
        }

        public static Font CreateDisplayFont(int size = 20)
        {
            return CreateBodyFont(size);
        }

        public static Font CreateDocumentFont(int size = 24)
        {
            return CreateFont(new[] { "Georgia", "Cambria", "Times New Roman" }, size);
        }

        public static Font CreateMonoFont(int size = 14)
        {
            return CreateFont(
                new[] { "Cascadia Mono", "JetBrains Mono", "Consolas", "Segoe UI Symbol", "Cambria Math", "Segoe UI", "Courier New" },
                size);
        }

        public static Color WithAlpha(Color colour, float alpha)
        {
            colour.a = alpha;
            return colour;
        }

        private static Font CreateFont(string[] names, int size)
        {
            var font = Font.CreateDynamicFontFromOSFont(names, size);
            if (font != null)
            {
                return font;
            }

            return Resources.GetBuiltinResource<Font>("LegacyRuntime.ttf");
        }

        private static Color FromHex(string value)
        {
            Color colour;
            return ColorUtility.TryParseHtmlString(value, out colour) ? colour : Color.magenta;
        }
    }

    public static class LabAccessibility
    {
        private const string ReducedMotionKey = "chemistryLab.desktop.reducedMotion";

        public static bool ReducedMotion
        {
            get { return PlayerPrefs.GetInt(ReducedMotionKey, 0) == 1; }
            set
            {
                PlayerPrefs.SetInt(ReducedMotionKey, value ? 1 : 0);
                PlayerPrefs.Save();
            }
        }
    }
}
