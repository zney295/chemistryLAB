using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    public sealed class ChemicalHazardAssessment
    {
        public HazardSeverity Severity;
        public string Message;
    }

    public static class ChemicalHazardClassifier
    {
        public static ChemicalHazardAssessment Classify(ChemicalDefinition chemical)
        {
            if (chemical == null || string.IsNullOrWhiteSpace(chemical.Hazards))
            {
                return new ChemicalHazardAssessment
                {
                    Severity = HazardSeverity.None,
                    Message = LabLocalization.Text("Chưa có dữ liệu nguy hại.", "No hazard data available.")
                };
            }

            var text = chemical.Hazards.ToLowerInvariant();
            var severity = text.Contains("cực độc")
                || text.Contains("nguy hại sinh sản")
                ? HazardSeverity.Critical
                : text.Contains("độc")
                  || text.Contains("ăn mòn mạnh")
                  || text.Contains("gây bỏng")
                  || text.Contains("chất oxi hóa")
                    ? HazardSeverity.Dangerous
                    : text.Contains("có hại")
                      || text.Contains("kích ứng")
                      || text.Contains("dễ cháy")
                        ? HazardSeverity.Caution
                        : HazardSeverity.None;
            return new ChemicalHazardAssessment
            {
                Severity = severity,
                Message = chemical.Formula + " · " + chemical.Hazards + " " + chemical.Handling
            };
        }
    }

    public enum HazardSeverity
    {
        None,
        Caution,
        Dangerous,
        Critical
    }

    public enum AirborneHazardKind
    {
        None,
        Asphyxiant,
        Flammable,
        Oxidising,
        Toxic,
        CorrosiveToxic
    }

    public sealed class AirborneHazard
    {
        private readonly string warningVi;
        private readonly string warningEn;

        public AirborneHazard(
            string formula,
            string name,
            AirborneHazardKind kind,
            HazardSeverity severity,
            float respiratorEfficiency,
            string warning,
            string warningEn = null)
        {
            Formula = formula;
            Name = name;
            Kind = kind;
            Severity = severity;
            RespiratorEfficiency = respiratorEfficiency;
            warningVi = warning;
            this.warningEn = string.IsNullOrEmpty(warningEn) ? warning : warningEn;
        }

        public string Formula { get; private set; }
        public string Name { get; private set; }
        public AirborneHazardKind Kind { get; private set; }
        public HazardSeverity Severity { get; private set; }
        public float RespiratorEfficiency { get; private set; }
        public string Warning => LabLocalization.IsEnglish ? warningEn : warningVi;

        public bool IsHazardous
        {
            get { return Severity != HazardSeverity.None; }
        }
    }

    public static class AirborneHazardCatalog
    {
        private static readonly Dictionary<string, AirborneHazard> ByFormula = Build();

        public static AirborneHazard Find(string formula)
        {
            if (string.IsNullOrWhiteSpace(formula))
            {
                return null;
            }

            AirborneHazard hazard;
            return ByFormula.TryGetValue(Normalise(formula), out hazard) ? hazard : null;
        }

        public static void ValidateOrThrow()
        {
            var required = new[] { "H2S", "NH3", "CO2", "H2", "O2", "CL2", "NO", "NO2", "SO2" };
            for (var index = 0; index < required.Length; index++)
            {
                if (!ByFormula.ContainsKey(required[index]))
                {
                    throw new InvalidOperationException(
                        "Missing airborne hazard profile: " + required[index]);
                }
            }
        }

        private static Dictionary<string, AirborneHazard> Build()
        {
            return new Dictionary<string, AirborneHazard>(StringComparer.Ordinal)
            {
                {
                    "CO2",
                    new AirborneHazard(
                        "CO₂", "Cacbon đioxit", AirborneHazardKind.Asphyxiant,
                        HazardSeverity.Caution, .20f,
                        "CO₂ có thể chiếm chỗ oxy trong không gian kín.",
                        "CO₂ can displace oxygen in enclosed spaces.")
                },
                {
                    "H2",
                    new AirborneHazard(
                        "H₂", "Hiđro", AirborneHazardKind.Flammable,
                        HazardSeverity.Dangerous, 0f,
                        "H₂ tạo hỗn hợp dễ cháy nổ với không khí; mặt nạ không ngăn nguy cơ bắt lửa.",
                        "H₂ forms explosive mixtures with air; a respirator does not stop ignition.")
                },
                {
                    "O2",
                    new AirborneHazard(
                        "O₂", "Oxi", AirborneHazardKind.Oxidising,
                        HazardSeverity.Caution, 0f,
                        "O₂ làm tăng tốc độ cháy; tránh dầu mỡ, tia lửa và chất dễ cháy.",
                        "O₂ accelerates combustion; keep away from oil, sparks and flammables.")
                },
                {
                    "NH3",
                    new AirborneHazard(
                        "NH₃", "Amoniac", AirborneHazardKind.CorrosiveToxic,
                        HazardSeverity.Dangerous, .82f,
                        "NH₃ gây bỏng mắt, da và đường hô hấp; không kiểm tra bằng cách ngửi.",
                        "NH₃ burns eyes, skin and airways; never identify it by smelling.")
                },
                {
                    "H2S",
                    new AirborneHazard(
                        "H₂S", "Hiđro sunfua", AirborneHazardKind.Toxic,
                        HazardSeverity.Critical, .88f,
                        "H₂S cực độc và có thể làm mất khả năng nhận biết mùi rất nhanh.",
                        "H₂S is extremely toxic and quickly numbs the sense of smell.")
                },
                {
                    "CL2",
                    new AirborneHazard(
                        "Cl₂", "Clo", AirborneHazardKind.CorrosiveToxic,
                        HazardSeverity.Critical, .90f,
                        "Cl₂ độc, ăn mòn và gây tổn thương phổi.",
                        "Cl₂ is toxic, corrosive and causes lung injury.")
                },
                {
                    "NO",
                    new AirborneHazard(
                        "NO", "Nitơ monoxit", AirborneHazardKind.Toxic,
                        HazardSeverity.Dangerous, .82f,
                        "NO độc và nhanh chóng tạo NO₂ độc màu nâu khi tiếp xúc với không khí.",
                        "NO is toxic and rapidly forms brown toxic NO₂ in air.")
                },
                {
                    "NO2",
                    new AirborneHazard(
                        "NO₂", "Nitơ đioxit", AirborneHazardKind.CorrosiveToxic,
                        HazardSeverity.Critical, .86f,
                        "NO₂ độc và có thể gây phù phổi muộn.",
                        "NO₂ is toxic and can cause delayed pulmonary edema.")
                },
                {
                    "SO2",
                    new AirborneHazard(
                        "SO₂", "Lưu huỳnh đioxit", AirborneHazardKind.CorrosiveToxic,
                        HazardSeverity.Dangerous, .84f,
                        "SO₂ kích ứng mạnh mắt và đường hô hấp.",
                        "SO₂ strongly irritates the eyes and respiratory tract.")
                }
            };
        }

        private static string Normalise(string formula)
        {
            return formula
                .Replace("₀", "0")
                .Replace("₁", "1")
                .Replace("₂", "2")
                .Replace("₃", "3")
                .Replace("₄", "4")
                .Replace("₅", "5")
                .Replace("₆", "6")
                .Replace("₇", "7")
                .Replace("₈", "8")
                .Replace("₉", "9")
                .Replace("↑", string.Empty)
                .Replace(" ", string.Empty)
                .Trim()
                .ToUpperInvariant();
        }
    }

    public sealed class SafetyIncident
    {
        public HazardSeverity Severity;
        public string Title;
        public string Message;
        public float ExposureFraction;
        public float HealthLost;
        public int CreditsLost;
        public bool EmergencyEvacuation;
        public bool Controlled;
    }

    /// <summary>
    /// Persistent run-state for the avatar's health, credits and protective equipment.
    /// Values are intentionally game-scale consequences, not medical dose guidance.
    /// </summary>
    public sealed class LabSafetySystem
    {
        public const int RespiratorPrice = 250;
        public const int StartingCredits = 1200;

        private readonly LabProfile profile;

        public LabSafetySystem(LabProfile profile = null)
        {
            this.profile = profile ?? new LabProfile();
            LastIncident = new SafetyIncident
            {
                Severity = HazardSeverity.None,
                Title = LabLocalization.Text("Ca trực an toàn", "Safe shift"),
                Message = LabLocalization.Text("Chưa ghi nhận phơi nhiễm.", "No exposure recorded."),
                Controlled = true
            };
        }

        public float Health { get => profile.Health; private set => profile.Health = value; }
        public int Credits => profile.Credits;
        public bool RespiratorOwned { get => profile.RespiratorOwned; private set => profile.RespiratorOwned = value; }
        public bool RespiratorEquipped { get => profile.RespiratorEquipped; private set => profile.RespiratorEquipped = value; }
        public bool GasTrapConnected { get => profile.GasTrapConnected; private set => profile.GasTrapConnected = value; }
        public bool FumeHoodFanOn { get => profile.FanOn; private set => profile.FanOn = value; }
        public int IncidentCount => profile.IncidentCount;
        public float TotalExposure => profile.TotalExposure;
        public SafetyIncident LastIncident { get; private set; }

        public bool TrySpend(int amount)
        {
            if (amount < 0 || amount > Credits) return false;
            profile.Credits -= amount;
            return true;
        }

        public void Credit(int amount)
        {
            if (amount > 0) profile.Credits = (int)Math.Min(int.MaxValue, (long)Credits + amount);
        }

        private int Charge(int amount)
        {
            var actual = Math.Min(Credits, amount);
            TrySpend(actual);
            return actual;
        }

        public bool BuyRespirator()
        {
            if (RespiratorOwned || !TrySpend(RespiratorPrice)) return false;
            RespiratorOwned = true;
            RespiratorEquipped = true;
            return true;
        }

        public string BuyOrToggleRespirator()
        {
            if (!RespiratorOwned)
            {
                return BuyRespirator()
                    ? LabLocalization.Text("Đã mua và đeo mặt nạ lọc độc.", "Respirator purchased and equipped.")
                    : LabLocalization.Text("Không đủ tín dụng để mua mặt nạ.", "Insufficient credits for a respirator.");
            }

            RespiratorEquipped = !RespiratorEquipped;
            return RespiratorEquipped
                ? LabLocalization.Text("Đã đeo mặt nạ lọc độc.", "Respirator equipped.")
                : LabLocalization.Text("Đã tháo mặt nạ lọc độc.", "Respirator removed.");
        }

        public string ToggleGasTrap()
        {
            GasTrapConnected = !GasTrapConnected;
            return GasTrapConnected
                ? LabLocalization.Text("Đã nối bình cách ly khí.", "Gas trap connected.")
                : LabLocalization.Text("Đã tháo bình cách ly khí.", "Gas trap disconnected.");
        }

        public bool TryHealAtMedStation(out int cost, out float restoredHp)
        {
            cost = 0;
            restoredHp = 0f;
            if (Health >= 95f)
            {
                // Avoid charging a full 40 credits for tiny scratch deltas (e.g. 99 -> 100 HP).
                if (Health >= 99.5f) return false;
                cost = 0;
            }
            else if (Health < 50f)
            {
                cost = 0;
            }
            else
            {
                cost = 40;
                if (!TrySpend(cost))
                {
                    cost = 0;
                    return false;
                }
            }

            restoredHp = 100f - Health;
            Health = 100f;
            return true;
        }

        public bool ToggleFumeHoodFan()
        {
            FumeHoodFanOn = !FumeHoodFanOn;
            return FumeHoodFanOn;
        }

        public SafetyIncident Apply(ReactionOutcome outcome, LabStation station)
        {
            if (outcome == null || outcome.Hazard == null || !outcome.Hazard.IsHazardous)
            {
                LastIncident = new SafetyIncident
                {
                    Severity = HazardSeverity.None,
                    Title = LabLocalization.Text("Không phát tán độc chất", "No toxic release"),
                    Message = LabLocalization.Text(
                        "Phản ứng không tạo nguy cơ khí đáng kể trong mô hình hiện tại.",
                        "This reaction poses no significant airborne hazard in the current model."),
                    Controlled = true
                };
                return LastIncident;
            }

            var hoodCapture = station == LabStation.FumeHood && FumeHoodFanOn ? .90f : 0f;
            if (station == LabStation.FumeHood && FumeHoodFanOn && GasTrapConnected)
            {
                hoodCapture = .995f;
            }

            var respiratorProtection = RespiratorEquipped
                ? outcome.Hazard.RespiratorEfficiency
                : 0f;
            var exposure = (1f - hoodCapture) * (1f - respiratorProtection);
            var quantityScale = Clamp(
                .55f + (float)Math.Log10(1d + Math.Max(.01d, outcome.ReleasedGasGrams) * 4d),
                .55f,
                1.6f);
            var baseDamage = BaseDamage(outcome.Hazard.Severity);
            var healthLost = baseDamage * exposure * quantityScale;
            var controlled = exposure <= .02f;
            var creditsLost = controlled
                ? 0
                : (int)Math.Ceiling(healthLost * 7f + (int)outcome.Hazard.Severity * 18f);

            Health = Clamp(Health - healthLost, 0f, 100f);
            creditsLost = Charge(creditsLost);
            profile.TotalExposure += exposure * quantityScale;
            if (!controlled)
            {
                profile.IncidentCount++;
            }

            var emergency = Health <= 0.01f;
            if (emergency)
            {
                creditsLost += Charge(300);
                Health = 35f;
            }

            LastIncident = new SafetyIncident
            {
                Severity = outcome.Hazard.Severity,
                Title = controlled
                    ? LabLocalization.Text("Khí đã được kiểm soát", "Gas contained")
                    : emergency ? LabLocalization.Text("Sơ tán khẩn cấp", "Emergency evacuation")
                        : LabLocalization.Text("Phơi nhiễm ", "Exposure ") + outcome.Hazard.Formula,
                Message = BuildIncidentMessage(
                    outcome,
                    station,
                    FumeHoodFanOn,
                    exposure,
                    healthLost,
                    creditsLost,
                    emergency,
                    controlled),
                ExposureFraction = exposure,
                HealthLost = healthLost,
                CreditsLost = creditsLost,
                EmergencyEvacuation = emergency,
                Controlled = controlled
            };
            Record(station, outcome.Hazard.Formula, CatastropheTrigger.None, LastIncident, controlled);
            return LastIncident;
        }

        public SafetyIncident ApplyCatastrophe(LabStation station, CatastropheTrigger trigger, bool shield)
        {
            var protectedStation = station == LabStation.FumeHood && shield && FumeHoodFanOn;
            var damage = protectedStation ? 20f : trigger == CatastropheTrigger.FlammableGasIgnition ? 68f : 55f;
            var healthLost = Math.Min(Health, damage);
            Health = Math.Max(0f, Health - damage);
            var evacuated = Health <= .01f;
            var charged = Charge(protectedStation ? 160 : 420);
            if (evacuated) Health = 35f;
            profile.IncidentCount++;
            LastIncident = new SafetyIncident
            {
                Severity = HazardSeverity.Critical,
                Title = LabLocalization.Text("Sự cố vỡ bình", "Vessel failure"),
                Message = LabCatastropheSystem.Lesson(trigger),
                HealthLost = healthLost, CreditsLost = charged, Controlled = false, EmergencyEvacuation = evacuated
            };
            Record(station, "", trigger, LastIncident, protectedStation);
            return LastIncident;
        }

        private void Record(LabStation station, string formula, CatastropheTrigger trigger, SafetyIncident incident, bool protection)
        {
            if (profile.Incidents.Count >= 120) profile.Incidents.RemoveAt(0);
            profile.Incidents.Add(new LabIncidentRecord
            {
                Utc = DateTime.UtcNow.ToString("o"), Formula = formula, Station = station, Catastrophe = trigger,
                HealthLost = incident.HealthLost, CreditsLost = incident.CreditsLost,
                Evacuated = incident.EmergencyEvacuation, Protected = protection
            });
        }

        public static void ValidateOrThrow()
        {
            var leadWarning = ChemicalHazardClassifier.Classify(
                DesktopChemistryDatabase.GetChemical("lead-nitrate"));
            if (leadWarning.Severity != HazardSeverity.Critical)
            {
                throw new InvalidOperationException("Toxic chemical warning validation failed.");
            }

            var unsafeSystem = new LabSafetySystem();
            var protectedSystem = new LabSafetySystem();
            var fanOffSystem = new LabSafetySystem();
            protectedSystem.ToggleGasTrap();
            fanOffSystem.ToggleGasTrap();
            fanOffSystem.ToggleFumeHoodFan();
            var outcome = new ReactionOutcome
            {
                Status = ReactionStatus.Reaction,
                Hazard = AirborneHazardCatalog.Find("H₂S"),
                ReleasedGasGrams = 2d
            };
            var unsafeIncident = unsafeSystem.Apply(outcome, LabStation.Workbench);
            var protectedIncident = protectedSystem.Apply(outcome, LabStation.FumeHood);
            var fanOffIncident = fanOffSystem.Apply(outcome, LabStation.FumeHood);
            if (unsafeIncident.HealthLost <= 20f
                || unsafeIncident.CreditsLost <= 0
                || protectedIncident.HealthLost >= unsafeIncident.HealthLost * .02f
                || !protectedIncident.Controlled
                || fanOffIncident.HealthLost < unsafeIncident.HealthLost * .95f
                || fanOffIncident.Controlled)
            {
                throw new InvalidOperationException("Lab safety consequence validation failed.");
            }
        }

        private static string BuildIncidentMessage(
            ReactionOutcome outcome,
            LabStation station,
            bool fanOn,
            float exposure,
            float healthLost,
            int creditsLost,
            bool emergency,
            bool controlled)
        {
            if (LabLocalization.IsEnglish)
            {
                if (controlled)
                {
                    return outcome.Hazard.Formula + " was contained by the gas isolation system; residual dose "
                        + (exposure * 100f).ToString("0.0") + "%.";
                }
                var enControlNote = station != LabStation.FumeHood
                    ? "Reaction ran outside the fume hood."
                    : fanOn
                        ? "Hood extraction reduced release, but protection was insufficient (connect trap F7 / equip PPE F6)."
                        : "Fume hood fan is OFF (press F to extract gas).";
                return enControlNote + " " + outcome.Hazard.Warning
                    + " Health −" + healthLost.ToString("0.0")
                    + ", credits −" + creditsLost
                    + (emergency ? ". Emergency evacuation." : ".");
            }
            if (controlled)
            {
                return outcome.Hazard.Formula + " đã được giữ trong hệ cách ly; liều tồn dư "
                    + (exposure * 100f).ToString("0.0") + "%.";
            }

            var controlNote = station != LabStation.FumeHood
                ? "Phản ứng diễn ra ngoài tủ hút."
                : fanOn
                    ? "Tủ hút đã giảm phát tán nhưng cấu hình bảo vệ chưa đủ."
                    : "Quạt tủ hút đang tắt nên không có khả năng hút khí.";
            return controlNote + " " + outcome.Hazard.Warning
                + " Nhân vật mất " + healthLost.ToString("0.0") + " sức khỏe"
                + " và trả " + creditsLost + " tín dụng"
                + (emergency ? " cho sơ tán, cấp cứu và khử nhiễm." : " cho điều trị/khử nhiễm.");
        }

        private static float BaseDamage(HazardSeverity severity)
        {
            switch (severity)
            {
                case HazardSeverity.Critical: return 55f;
                case HazardSeverity.Dangerous: return 25f;
                case HazardSeverity.Caution: return 8f;
                default: return 0f;
            }
        }

        private static float Clamp(float value, float min, float max)
        {
            return Math.Max(min, Math.Min(max, value));
        }
    }
}
