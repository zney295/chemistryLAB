using System;

namespace ChemistryLab.Desktop
{
    public enum CatastropheTrigger { None, UnstableMatrixCombination, ViolentExothermicRunaway, FlammableGasIgnition }
    public enum LabWarningStage { Clear, Warning, Critical, Damaged }

    public readonly struct LabRiskInput
    {
        public readonly float Heat, Activity;
        public readonly bool IncompatibleClass, RapidHeating;

        public LabRiskInput(float heat, float activity, bool incompatibleClass, bool rapidHeating)
        {
            Heat = heat;
            Activity = activity;
            IncompatibleClass = incompatibleClass;
            RapidHeating = rapidHeating;
        }
    }

    /// <summary>Fictional, dimensionless station stress. Thresholds describe gameplay timing only.</summary>
    public sealed class LabCatastropheSystem
    {
        public const float WarningSeconds = 2.1f;
        public const float RepairSeconds = 8f;

        private sealed class StationState
        {
            public CatastropheTrigger Pending;
            public float WarningElapsed, LockRemaining, AirLoad;
            public bool Ignition;
            public LabRiskInput Risk;
        }

        private readonly LabProfile profile;
        private readonly StationState[] stations = { new StationState(), new StationState() };

        public LabCatastropheSystem(LabProfile profile)
        {
            this.profile = profile;
            for (var i = 0; i < stations.Length; i++)
                if ((profile.BrokenStations & (1 << i)) != 0) stations[i].LockRemaining = RepairSeconds;
        }

        public void Observe(LabStation station, LabRiskInput risk) => stations[Index(station)].Risk = risk;

        public void ObserveAirRelease(LabStation station, AirborneHazardKind kind, bool captured)
        {
            if (kind != AirborneHazardKind.Flammable || captured) return;
            var state = stations[Index(station)];
            state.AirLoad = Math.Min(1f, state.AirLoad + .64f);
        }

        public void RequestApplianceHeat(LabStation station) => stations[Index(station)].Ignition = true;

        public void StopApplianceHeat(LabStation station, float cooling)
        {
            var state = stations[Index(station)];
            state.Ignition = false;
            var risk = state.Risk;
            state.Risk = new LabRiskInput(Math.Max(0f, risk.Heat - cooling), risk.Activity,
                risk.IncompatibleClass, risk.RapidHeating);
        }
        public bool Broken(LabStation station) => (profile.BrokenStations & (1 << Index(station))) != 0;

        public LabWarningStage Stage(LabStation station)
        {
            if (Broken(station)) return LabWarningStage.Damaged;
            var state = stations[Index(station)];
            if (Classify(state) == CatastropheTrigger.None) return LabWarningStage.Clear;
            return state.WarningElapsed >= WarningSeconds * .53f ? LabWarningStage.Critical : LabWarningStage.Warning;
        }

        public CatastropheTrigger Cause(LabStation station) => Classify(stations[Index(station)]);
        public float TimeToRepair(LabStation station) => stations[Index(station)].LockRemaining;

        public CatastropheTrigger Tick(LabStation station, float dt, bool extraction)
        {
            if (dt <= 0f) return CatastropheTrigger.None;
            var index = Index(station);
            var state = stations[index];
            if (Broken(station))
            {
                state.LockRemaining = Math.Max(0f, state.LockRemaining - dt);
                return CatastropheTrigger.None;
            }
            state.AirLoad = Math.Max(0f, state.AirLoad - dt * (extraction ? .66f : .018f));
            if (extraction || state.AirLoad < .40f) state.Ignition = false;
            var trigger = Classify(state);
            if (trigger != state.Pending)
            {
                state.Pending = trigger;
                state.WarningElapsed = 0f;
            }
            if (trigger == CatastropheTrigger.None) return trigger;
            state.WarningElapsed += dt;
            if (state.WarningElapsed < WarningSeconds) return CatastropheTrigger.None;

            profile.BrokenStations |= 1 << index;
            stations[index].LockRemaining = RepairSeconds;
            ResetVessel(station, true);
            return trigger;
        }

        private static CatastropheTrigger Classify(StationState state)
        {
            if (state.Ignition && state.AirLoad >= .40f) return CatastropheTrigger.FlammableGasIgnition;
            if (state.Risk.IncompatibleClass && state.Risk.Heat * state.Risk.Activity >= .57f)
                return CatastropheTrigger.UnstableMatrixCombination;
            if (state.Risk.RapidHeating && state.Risk.Heat * state.Risk.Activity >= .72f)
                return CatastropheTrigger.ViolentExothermicRunaway;
            return CatastropheTrigger.None;
        }

        public void ResetVessel(LabStation station, bool clearAir = false)
        {
            var state = stations[Index(station)];
            state.Pending = CatastropheTrigger.None;
            state.WarningElapsed = 0f;
            state.Risk = default;
            if (!clearAir) return;
            state.Ignition = false;
            state.AirLoad = 0f;
        }

        public bool TryRepair(LabStation station)
        {
            if (!Broken(station)) return false;
            var index = Index(station);
            if (stations[index].LockRemaining > 0f)
            {
                if (profile.SpareVessels <= 0) return false;
                profile.SpareVessels--;
            }
            profile.BrokenStations &= ~(1 << index);
            stations[index].LockRemaining = 0f;
            ResetVessel(station, true);
            return true;
        }

        public static string Lesson(CatastropheTrigger trigger)
        {
            switch (trigger)
            {
                case CatastropheTrigger.UnstableMatrixCombination:
                    return LabLocalization.Text("Tổ hợp thuộc nhóm không tương thích trong mô phỏng. Kiểm tra nhãn nguy cơ trước khi phối trộn.",
                        "The simulated hazard classes were incompatible. Review the hazard labels before mixing samples.");
                case CatastropheTrigger.ViolentExothermicRunaway:
                    return LabLocalization.Text("Tải nhiệt mô phỏng vượt khả năng kiểm soát. Dừng gia nhiệt và dùng trạm bảo vệ khi cảnh báo xuất hiện.",
                        "The simulated heat load exceeded the equipment rating. Stop heating and use a protected station when warned.");
                case CatastropheTrigger.FlammableGasIgnition:
                    return LabLocalization.Text("Cảnh báo khí dễ cháy trùng với yêu cầu gia nhiệt. Ưu tiên thông gió và cách ly khí trong mô phỏng.",
                        "A flammable-air warning coincided with a heat request. Prioritize extraction and gas isolation in the simulation.");
                default:
                    return LabLocalization.Text("Ưu tiên tủ hút, quạt và bình rửa khí.", "Prioritize the hood, extraction and gas trap.");
            }
        }

        public static string TriggerName(CatastropheTrigger trigger)
        {
            switch (trigger)
            {
                case CatastropheTrigger.UnstableMatrixCombination: return LabLocalization.Text("Mất ổn định", "Instability");
                case CatastropheTrigger.ViolentExothermicRunaway: return LabLocalization.Text("Quá tải nhiệt", "Thermal overload");
                case CatastropheTrigger.FlammableGasIgnition: return LabLocalization.Text("Khí dễ cháy", "Flammable atmosphere");
                default: return LabLocalization.Text("Phơi nhiễm", "Exposure");
            }
        }

        private static int Index(LabStation station) => station == LabStation.FumeHood ? 1 : 0;

        public static void ValidateOrThrow()
        {
            foreach (var expected in new[] { CatastropheTrigger.UnstableMatrixCombination,
                CatastropheTrigger.ViolentExothermicRunaway, CatastropheTrigger.FlammableGasIgnition })
            {
                var profile = new LabProfile();
                var system = new LabCatastropheSystem(profile);
                const LabStation station = LabStation.Workbench;
                if (expected == CatastropheTrigger.FlammableGasIgnition)
                {
                    system.ObserveAirRelease(station, AirborneHazardKind.Flammable, false);
                    system.RequestApplianceHeat(station);
                }
                else system.Observe(station, new LabRiskInput(.99f, .99f, expected == CatastropheTrigger.UnstableMatrixCombination, true));
                if (system.Tick(station, .5f, false) != CatastropheTrigger.None || system.Stage(station) != LabWarningStage.Warning
                    || system.Tick(station, 0f, false) != CatastropheTrigger.None
                    || system.Tick(station, .8f, false) != CatastropheTrigger.None || system.Stage(station) != LabWarningStage.Critical
                    || system.Tick(station, 1f, false) != expected || system.Broken(LabStation.FumeHood) || system.TryRepair(station))
                    throw new InvalidOperationException("Catastrophe warning or station isolation");
                var safety = new LabSafetySystem(profile);
                var incident = safety.ApplyCatastrophe(station, expected, false);
                if (incident.HealthLost < 45f || profile.Incidents.Count != 1 || safety.Credits >= LabSafetySystem.StartingCredits)
                    throw new InvalidOperationException("Catastrophe consequences");
                system.Tick(station, RepairSeconds, false);
                if (!system.TryRepair(station) || system.Broken(station))
                    throw new InvalidOperationException("Free station recovery");
            }
            var protectedProfile = new LabProfile { SpareVessels = 1 };
            var protectedSafety = new LabSafetySystem(protectedProfile);
            var hood = LabStation.FumeHood;
            var protectedSystem = new LabCatastropheSystem(protectedProfile);
            protectedSystem.Observe(hood, new LabRiskInput(.99f, .99f, true, false));
            protectedSystem.Tick(hood, .7f, true);
            protectedSystem.StopApplianceHeat(hood, .7f);
            if (protectedSystem.Tick(hood, 2f, true) != CatastropheTrigger.None || protectedSystem.Broken(hood))
                throw new InvalidOperationException("Cooling aborts a pending catastrophe");
            protectedSystem.Observe(hood, new LabRiskInput(.99f, .99f, true, false));
            var trigger = protectedSystem.Tick(hood, 2.2f, true);
            var protectedIncident = protectedSafety.ApplyCatastrophe(hood, trigger, true);
            if (trigger == CatastropheTrigger.None || protectedIncident.HealthLost != 20f || protectedIncident.CreditsLost != 160
                || !protectedSystem.TryRepair(hood) || protectedProfile.SpareVessels != 0)
                throw new InvalidOperationException("Protected hood damage and spare vessel recovery");
        }
    }
}
