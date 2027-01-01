using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    public sealed class MedStationInteractable : LabInteractable
    {
        public override string Prompt
        {
            get
            {
                var health = Game.SafetySystem.Health;
                if (health >= 99.5f) return LabLocalization.Text("Sức khỏe đã đầy", "Full health");
                return health < 50f || health >= 95f
                    ? LabLocalization.Text("E · Hồi phục miễn phí", "E · Recover for free")
                    : LabLocalization.Text("E · Hồi phục · 40 tín dụng", "E · Recover · 40 credits");
            }
        }

        public override void Interact()
        {
            if (Game != null) Game.HealAtMedStation();
        }
    }

    /// <summary>
    /// Grounded, real-scale 3D laboratory modules unlocked through LabEconomySystem.Modules.
    /// Every anchor is positioned clear of the reaction flask, preparation tray, starter bottles, and corridors.
    /// </summary>
    public sealed class LabBuilderVisuals : IDisposable
    {
        private static readonly int ColorId = Shader.PropertyToID("_Color");
        private static readonly int EmissionColorId = Shader.PropertyToID("_EmissionColor");

        private readonly Transform root;
        private readonly Dictionary<LabModuleId, GameObject> moduleRoots = new Dictionary<LabModuleId, GameObject>();
        private readonly List<Material> ownedMaterials = new List<Material>();
        private readonly List<Renderer> benchBeacons = new List<Renderer>(2);
        private readonly List<Renderer> hoodBeacons = new List<Renderer>(2);
        private readonly MaterialPropertyBlock beaconProps = new MaterialPropertyBlock();

        private Material steel, darkSteel, chrome, glass, amber, teal, ceramic, ivory;
        private Material safetyGreen, safetyYellow, safetyRed, statusGlow, beaconGlow, heatGlow, analysisScreen, hotplateScreen, scrubberLiquid;

        public LabBuilderVisuals(Transform worldRoot, DesktopLabGame game)
        {
            root = new GameObject("Lab Builder Modules").transform;
            if (worldRoot != null) root.SetParent(worldRoot, false);

            LoadMaterials();

            moduleRoots[LabModuleId.PrecisionHotplate] = BuildPrecisionHotplate(game);
            moduleRoots[LabModuleId.AutoFumeScrubber] = BuildAutoFumeScrubber();
            moduleRoots[LabModuleId.QuickReagentCarousel] = BuildQuickReagentCarousel(game);
            moduleRoots[LabModuleId.SafetyAlarmBeacon] = BuildSafetyAlarmBeacon();
            moduleRoots[LabModuleId.EmergencyMedStation] = BuildEmergencyMedStation(game);
            moduleRoots[LabModuleId.AnalyticalMonitor] = BuildAnalyticalMonitor();
            moduleRoots[LabModuleId.OrganicDistillationRig] = BuildOrganicDistillationRig();
            moduleRoots[LabModuleId.ExpandedGlasswareWall] = BuildExpandedGlasswareWall();

            foreach (var pair in moduleRoots)
                pair.Value.SetActive(false);

            SetAlarmBeaconState(LabWarningStage.Clear, LabWarningStage.Clear, false, 0f);
        }

        public void SyncFromEconomy(LabEconomySystem economy, bool pulseBuilt = false)
        {
            if (economy == null) return;
            foreach (var pair in moduleRoots)
            {
                var shouldShow = economy.HasModule(pair.Key);
                if (pair.Value != null && pair.Value.activeSelf != shouldShow)
                {
                    pair.Value.SetActive(shouldShow);
                    if (pulseBuilt && shouldShow)
                        pair.Value.transform.localScale = Vector3.one;
                }
            }
        }

        public void SetAlarmBeaconState(LabWarningStage benchStage, LabWarningStage hoodStage, bool reduced, float clock)
        {
            if (!moduleRoots[LabModuleId.SafetyAlarmBeacon].activeSelf) return;
            ApplyBeaconGroup(benchBeacons, benchStage, reduced, clock);
            ApplyBeaconGroup(hoodBeacons, hoodStage, reduced, clock);
        }

        private void ApplyBeaconGroup(List<Renderer> renderers, LabWarningStage stage, bool reduced, float clock)
        {
            Color baseColor;
            float emissionScale;
            switch (stage)
            {
                case LabWarningStage.Warning:
                    baseColor = new Color(.94f, .64f, .16f);
                    emissionScale = reduced ? .95f : Mathf.Lerp(.35f, 1.35f, .5f + .5f * Mathf.Sin(clock * 5.2f));
                    break;
                case LabWarningStage.Critical:
                    baseColor = new Color(.96f, .27f, .27f);
                    emissionScale = reduced ? 1.25f : Mathf.Lerp(.25f, 1.95f, .5f + .5f * Mathf.Sin(clock * 11.5f));
                    break;
                case LabWarningStage.Damaged:
                    baseColor = new Color(.72f, .14f, .14f);
                    emissionScale = reduced ? .65f : Mathf.Lerp(.25f, .85f, .5f + .5f * Mathf.Sin(clock * 2.2f));
                    break;
                default:
                    baseColor = new Color(.18f, .72f, .55f);
                    emissionScale = .38f;
                    break;
            }

            beaconProps.Clear();
            beaconProps.SetColor(ColorId, baseColor);
            beaconProps.SetColor(EmissionColorId, baseColor * emissionScale);
            for (var i = 0; i < renderers.Count; i++)
            {
                var r = renderers[i];
                if (r != null) r.SetPropertyBlock(beaconProps);
            }
        }

        public void Dispose()
        {
            for (var i = 0; i < ownedMaterials.Count; i++)
            {
                if (ownedMaterials[i] != null) Object.Destroy(ownedMaterials[i]);
            }
            ownedMaterials.Clear();
            benchBeacons.Clear();
            hoodBeacons.Clear();
            moduleRoots.Clear();
            if (root != null) Object.Destroy(root.gameObject);
        }

        // 1. Central Workbench right-rear: (1.05, 1.01, -0.58)
        // Clear of flask (0,0), existing hotplate (1.45,0.18), tray (-0.82,-0.72), starter tray (z>=0.505).
        private GameObject BuildPrecisionHotplate(DesktopLabGame game)
        {
            var group = CreateGroup("Module_PrecisionHotplate", new Vector3(1.05f, 1.01f, -0.58f));
            Block(group, "Chassis", new Vector3(0f, .036f, 0f), new Vector3(.28f, .072f, .26f), darkSteel);
            Block(group, "Chassis Trim", new Vector3(0f, .074f, 0f), new Vector3(.29f, .006f, .27f), steel);
            Block(group, "Ceramic Plate", new Vector3(0f, .081f, -.025f), new Vector3(.20f, .012f, .18f), ceramic);
            Cylinder(group, "Thermal Ring", new Vector3(0f, .088f, -.025f), new Vector3(.13f, .003f, .13f), heatGlow);
            // Tilted front digital controller pad facing +Z (player side), angled upward toward eye height
            var controls = CreateGroup("Controls", new Vector3(0f, .052f, .112f), group);
            controls.localRotation = Quaternion.Euler(-28f, 0f, 0f);
            Block(controls, "Control Bezel", Vector3.zero, new Vector3(.22f, .048f, .036f), steel);
            Block(controls, "Digital Screen", new Vector3(0f, 0f, .019f), new Vector3(.13f, .026f, .004f), hotplateScreen);
            Cylinder(controls, "Dial Left", new Vector3(-.085f, 0f, .022f), new Vector3(.022f, .012f, .022f), chrome)
                .transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
            Cylinder(controls, "Dial Right", new Vector3(.085f, 0f, .022f), new Vector3(.022f, .012f, .022f), chrome)
                .transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
            Cylinder(group, "Status LED", new Vector3(.082f, .082f, .078f), new Vector3(.014f, .005f, .014f), statusGlow);
            var collider = group.gameObject.AddComponent<BoxCollider>();
            collider.center = new Vector3(0f, .048f, 0f);
            collider.size = new Vector3(.29f, .096f, .29f);
            var heater = group.gameObject.AddComponent<ThermalControlInteractable>();
            heater.Station = LabStation.Workbench;
            heater.Initialise(game);
            return group.gameObject;
        }

        // 2. Beside Fume Hood right pillar: (2.68, 1.55, -4.55)
        // Seated flush against Hood Right outer face (x = 2.1 + 0.11 = 2.21, local x = -0.47).
        private GameObject BuildAutoFumeScrubber()
        {
            var group = CreateGroup("Module_AutoFumeScrubber", new Vector3(2.68f, 1.55f, -4.55f));
            // Steel mounting frame bolted flush into hood side pillar (x = 2.21..2.25)
            Block(group, "Back Frame", new Vector3(-.45f, .52f, -.02f), new Vector3(.04f, 1.08f, .44f), darkSteel);
            Block(group, "Lower Bracket", new Vector3(-.22f, .08f, 0f), new Vector3(.50f, .045f, .38f), steel);
            Block(group, "Upper Bracket", new Vector3(-.22f, .92f, 0f), new Vector3(.50f, .045f, .38f), steel);

            // Twin vertical scrubber columns + elbow risers connecting cleanly into Header Pipe (y = 1.04)
            foreach (var x in new[] { -.09f, .13f })
            {
                Cylinder(group, "Base Flange", new Vector3(x, .11f, 0f), new Vector3(.18f, .025f, .18f), darkSteel);
                Cylinder(group, "Column Glass", new Vector3(x, .50f, 0f), new Vector3(.155f, .38f, .155f), glass);
                Cylinder(group, "Column Liquid", new Vector3(x, .36f, 0f), new Vector3(.135f, .22f, .135f), scrubberLiquid);
                Cylinder(group, "Mid Collar", new Vector3(x, .56f, 0f), new Vector3(.17f, .02f, .17f), chrome);
                Cylinder(group, "Top Cap", new Vector3(x, .89f, 0f), new Vector3(.18f, .03f, .18f), steel);
                Cylinder(group, "Elbow Riser", new Vector3(x, .98f, 0f), new Vector3(.062f, .065f, .062f), chrome);
            }

            // Manifold duct elbow connecting both risers back into hood pillar
            Cylinder(group, "Header Pipe", new Vector3(-.16f, 1.04f, 0f), new Vector3(.065f, .32f, .065f), chrome)
                .transform.localRotation = Quaternion.Euler(0f, 0f, 90f);
            Block(group, "Pressure Gauge", new Vector3(.13f, .56f, .105f), new Vector3(.065f, .065f, .025f), darkSteel);
            Cylinder(group, "Scrubber Status", new Vector3(.02f, .94f, .165f), new Vector3(.026f, .01f, .026f), statusGlow)
                .transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
            var scrubberCollider = group.gameObject.AddComponent<BoxCollider>();
            scrubberCollider.center = new Vector3(-.12f, .56f, 0f);
            scrubberCollider.size = new Vector3(.70f, 1.12f, .46f);
            return group.gameObject;
        }

        // 3. Central Workbench left-rear: (-2.12, 1.01, -0.50)
        // Clear of Test Tube Rack (-1.55, 0.2), Prep Tray (-0.82, -0.72), Starter Tray (z>=0.505).
        private GameObject BuildQuickReagentCarousel(DesktopLabGame game)
        {
            var group = CreateGroup("Module_QuickReagentCarousel", new Vector3(-2.12f, 1.01f, -0.50f));
            Cylinder(group, "Base Plate", new Vector3(0f, .014f, 0f), new Vector3(.30f, .014f, .30f), darkSteel);
            Cylinder(group, "Center Spindle", new Vector3(0f, .14f, 0f), new Vector3(.028f, .125f, .028f), chrome);
            Cylinder(group, "Top Handle", new Vector3(0f, .275f, 0f), new Vector3(.065f, .012f, .065f), steel);
            Cylinder(group, "Tier Lower", new Vector3(0f, .042f, 0f), new Vector3(.27f, .009f, .27f), steel);
            Cylinder(group, "Tier Ring", new Vector3(0f, .115f, 0f), new Vector3(.25f, .007f, .25f), chrome);

            Material[] vialCaps = { safetyRed, safetyYellow, teal, safetyGreen, amber, ceramic };
            var reagents = new[] { "sulfuric-acid", "barium-chloride", "silver-nitrate",
                "sodium-chloride", "calcium-carbonate", "zinc" };
            for (var i = 0; i < reagents.Length; i++)
            {
                var angle = i * Mathf.PI * 2f / 6f;
                var pos = new Vector3(Mathf.Cos(angle) * .092f, .088f, Mathf.Sin(angle) * .092f);
                var vial = CreateGroup("Carousel " + reagents[i], pos, group);
                Cylinder(vial, "Vial Body " + i, Vector3.zero, new Vector3(.048f, .046f, .048f), i % 2 == 0 ? glass : amber);
                Cylinder(vial, "Vial Cap " + i, Vector3.up * .054f, new Vector3(.036f, .014f, .036f), vialCaps[i]);
                var collider = vial.gameObject.AddComponent<BoxCollider>();
                collider.center = Vector3.up * .011f;
                collider.size = new Vector3(.062f, .114f, .062f);
                var bottle = vial.gameObject.AddComponent<ChemicalBottleInteractable>();
                bottle.ChemicalId = reagents[i];
                bottle.Initialise(game);
            }
            return group.gameObject;
        }

        // 4. Twin wall-mounted beacons on front faces of Fume Hood pillars: (±2.10, 2.86, -3.70)
        private GameObject BuildSafetyAlarmBeacon()
        {
            var group = CreateGroup("Module_SafetyAlarmBeacon", Vector3.zero);
            CreateBeaconUnit(group, "Beacon Left", new Vector3(-2.10f, 2.86f, -3.72f), benchBeacons);
            CreateBeaconUnit(group, "Beacon Right", new Vector3(2.10f, 2.86f, -3.72f), hoodBeacons);
            return group.gameObject;
        }

        private void CreateBeaconUnit(Transform parent, string name, Vector3 pos, List<Renderer> targetList)
        {
            var unit = CreateGroup(name, pos, parent);
            Block(unit, "Mount Plate", new Vector3(0f, 0f, -.045f), new Vector3(.18f, .24f, .035f), darkSteel);
            Block(unit, "Bracket Arm", new Vector3(0f, -.03f, .025f), new Vector3(.09f, .045f, .12f), steel);
            Cylinder(unit, "Lens Base", new Vector3(0f, .015f, .07f), new Vector3(.11f, .02f, .11f), darkSteel);
            var dome = Sphere(unit, "Beacon Dome", new Vector3(0f, .07f, .07f), new Vector3(.095f, .115f, .095f), beaconGlow);
            var renderer = dome.GetComponent<Renderer>();
            if (renderer != null) targetList.Add(renderer);
            Cylinder(unit, "Cap Ring", new Vector3(0f, .122f, .07f), new Vector3(.055f, .01f, .055f), chrome);
        }

        // 5. Safety zone corner facing -Z into the lab: (-6.28, 0.0, 5.62).
        // Clear of Periodic Table tiles (x >= -5.81), PPE Display ((-6.72, 4.65), z <= 5.24),
        // Emergency Shower (-5.25, 4.95), Left Wall (x = -6.88), and Front Collision (z = 5.90).
        private GameObject BuildEmergencyMedStation(DesktopLabGame game)
        {
            var group = CreateGroup("Module_EmergencyMedStation", new Vector3(-6.28f, 0f, 5.62f));
            // Solid floor-grounded pedestal
            Block(group, "Floor Base", new Vector3(0f, .03f, 0f), new Vector3(.56f, .06f, .40f), darkSteel);
            Block(group, "Pedestal Column", new Vector3(0f, .52f, .06f), new Vector3(.18f, .94f, .16f), steel);

            // White/green first-aid cabinet facing -Z
            Block(group, "Cabinet Body", new Vector3(0f, 1.30f, .05f), new Vector3(.56f, .64f, .24f), ivory);
            Block(group, "Cabinet Frame", new Vector3(0f, 1.30f, -.072f), new Vector3(.58f, .66f, .018f), safetyGreen);
            Block(group, "Cabinet Door", new Vector3(0f, 1.30f, -.082f), new Vector3(.50f, .58f, .014f), ceramic);
            // Crisp green cross emblem
            Block(group, "Cross Horizontal", new Vector3(0f, 1.34f, -.092f), new Vector3(.20f, .065f, .008f), safetyGreen);
            Block(group, "Cross Vertical", new Vector3(0f, 1.34f, -.092f), new Vector3(.065f, .20f, .008f), safetyGreen);

            // Eyewash basin + twin chrome nozzles jutting toward -Z
            Cylinder(group, "Eyewash Basin", new Vector3(0f, .92f, -.10f), new Vector3(.34f, .04f, .28f), safetyGreen);
            Cylinder(group, "Eyewash Bowl Inner", new Vector3(0f, .945f, -.10f), new Vector3(.28f, .022f, .22f), chrome);
            foreach (var x in new[] { -.06f, .06f })
                Cylinder(group, "Nozzle", new Vector3(x, .98f, -.10f), new Vector3(.028f, .045f, .028f), safetyYellow);

            // Green readiness LED & subtle hover highlight
            Cylinder(group, "Status Beacon", new Vector3(0f, 1.66f, .02f), new Vector3(.065f, .025f, .065f), statusGlow);
            var highlight = Block(group, "Med Station Focus", new Vector3(0f, .965f, -.255f), new Vector3(.52f, .022f, .035f), statusGlow);

            var collider = group.gameObject.AddComponent<BoxCollider>();
            collider.center = new Vector3(0f, 1.05f, -.02f);
            collider.size = new Vector3(.64f, 1.68f, .48f);
            var interactable = group.gameObject.AddComponent<MedStationInteractable>();
            interactable.Initialise(game, highlight);
            return group.gameObject;
        }

        // 6. Analysis Bench left-rear corner: (4.68, 1.03, -3.28) angled toward player (-X, +Z).
        // Clear of Analysis Interaction collider (z in [-1.90, -1.40]), Storage Right bottles (x = 5.64),
        // Microscope (5.1, -2.65), clipboard (4.43, -2.06), receipt tray (4.45, -2.44), rack (5.72, -3.42).
        private GameObject BuildAnalyticalMonitor()
        {
            var group = CreateGroup("Module_AnalyticalMonitor", new Vector3(4.68f, 1.03f, -3.28f));
            group.localRotation = Quaternion.Euler(0f, 32f, 0f);
            Block(group, "Monitor Base", new Vector3(0f, .016f, 0f), new Vector3(.22f, .032f, .28f), darkSteel);
            Cylinder(group, "Stand Mast", new Vector3(.05f, .26f, 0f), new Vector3(.042f, .24f, .042f), steel);
            Block(group, "Arm Joint", new Vector3(.01f, .42f, 0f), new Vector3(.12f, .06f, .06f), chrome);

            var head = CreateGroup("Monitor Head", new Vector3(-.04f, .47f, 0f), group);
            head.localRotation = Quaternion.Euler(0f, 0f, -10f);
            Block(head, "Display Bezel", new Vector3(0f, 0f, 0f), new Vector3(.038f, .40f, .64f), darkSteel);
            Block(head, "Spectrometer Screen", new Vector3(-.022f, 0f, 0f), new Vector3(.006f, .34f, .58f), analysisScreen);
            Cylinder(head, "Channel LED 1", new Vector3(-.021f, -.185f, -.22f), new Vector3(.014f, .005f, .014f), statusGlow)
                .transform.localRotation = Quaternion.Euler(0f, 0f, 90f);
            Cylinder(head, "Channel LED 2", new Vector3(-.021f, -.185f, -.18f), new Vector3(.014f, .005f, .014f), teal)
                .transform.localRotation = Quaternion.Euler(0f, 0f, 90f);
            return group.gameObject;
        }

        // 7. Central Workbench far-right rear: (2.18, 1.01, -0.52)
        // Clear of PrecisionHotplate (1.05, -0.58), existing Hotplate (1.45, 0.18), Starter Tray (x<=2.05, z>=0.505).
        private GameObject BuildOrganicDistillationRig()
        {
            var group = CreateGroup("Module_OrganicDistillationRig", new Vector3(2.18f, 1.01f, -0.52f));
            // Steel retort stand base & vertical rod
            Block(group, "Stand Base", new Vector3(.14f, .012f, 0f), new Vector3(.20f, .024f, .24f), darkSteel);
            Cylinder(group, "Retort Rod", new Vector3(.18f, .29f, -.04f), new Vector3(.018f, .28f, .018f), chrome);
            Block(group, "Clamp Arm", new Vector3(.10f, .36f, -.02f), new Vector3(.16f, .02f, .025f), steel);

            // Boiling flask + heating cradle on right side
            Cylinder(group, "Heating Mantle", new Vector3(.11f, .055f, .01f), new Vector3(.14f, .04f, .14f), darkSteel);
            Sphere(group, "Boiling Flask", new Vector3(.11f, .155f, .01f), new Vector3(.13f, .13f, .13f), glass);
            Sphere(group, "Organic Sample", new Vector3(.11f, .132f, .01f), new Vector3(.105f, .072f, .105f), amber);
            Cylinder(group, "Still Head", new Vector3(.11f, .29f, .01f), new Vector3(.036f, .095f, .036f), glass);
            Cylinder(group, "Thermometer Tip", new Vector3(.11f, .405f, .01f), new Vector3(.016f, .055f, .016f), safetyRed);

            // Angled Liebig condenser descending gently toward -X (right end meets Still Head, left end meets Receiving Neck)
            var condenser = CreateGroup("Liebig Condenser", new Vector3(-.05f, .27f, .01f), group);
            condenser.localRotation = Quaternion.Euler(0f, 0f, -72f);
            Cylinder(condenser, "Inner Tube", new Vector3(0f, 0f, 0f), new Vector3(.022f, .18f, .022f), glass);
            Cylinder(condenser, "Cooling Jacket", new Vector3(0f, 0f, 0f), new Vector3(.052f, .125f, .052f), scrubberLiquid);
            Cylinder(condenser, "Collar Top", new Vector3(0f, .125f, 0f), new Vector3(.056f, .012f, .056f), chrome);
            Cylinder(condenser, "Collar Bottom", new Vector3(0f, -.125f, 0f), new Vector3(.056f, .012f, .056f), chrome);

            // Receiving bulb on left side
            Sphere(group, "Receiving Flask", new Vector3(-.20f, .105f, .01f), new Vector3(.105f, .105f, .105f), glass);
            Cylinder(group, "Receiving Neck", new Vector3(-.20f, .178f, .01f), new Vector3(.028f, .038f, .028f), glass);
            Sphere(group, "Distillate", new Vector3(-.20f, .085f, .01f), new Vector3(.082f, .048f, .082f), teal);
            return group.gameObject;
        }

        // 8. Left cabinet open bay: (-6.04, 1.18, 2.22), z in [1.45, 3.05] clear of shelf reagent bottles (z <= 0.70).
        // Storage Left Shelf 2 slab sits at y in [1.82, 1.90], so rack height is capped at 0.60 m (world top y = 1.78).
        private GameObject BuildExpandedGlasswareWall()
        {
            var group = CreateGroup("Module_ExpandedGlasswareWall", new Vector3(-6.04f, 1.18f, 2.22f));
            // Compact 2-tier borosilicate display rack (no colliders) fitting strictly between Shelf 1 and Shelf 2
            Block(group, "Rack Spine", new Vector3(-.22f, .30f, 0f), new Vector3(.03f, .60f, 1.32f), darkSteel);
            Block(group, "Lower Shelf", new Vector3(0f, .015f, 0f), new Vector3(.44f, .025f, 1.34f), steel);
            Block(group, "Upper Shelf", new Vector3(0f, .30f, 0f), new Vector3(.44f, .022f, 1.34f), steel);
            foreach (var z in new[] { -.64f, .64f })
                Block(group, "Side Strut", new Vector3(0f, .30f, z), new Vector3(.44f, .60f, .03f), darkSteel);

            // Lower tier: compact volumetric & Erlenmeyer flasks (top <= 0.27 < Upper Shelf 0.289)
            for (var i = 0; i < 4; i++)
            {
                var z = -.45f + i * .30f;
                var body = i % 2 == 0 ? glass : amber;
                Sphere(group, "Flask Bulb " + i, new Vector3(.02f, .092f, z), new Vector3(.125f, .115f, .125f), body);
                Cylinder(group, "Flask Neck " + i, new Vector3(.02f, .195f, z), new Vector3(.036f, .062f, .036f), glass);
                Cylinder(group, "Flask Ring " + i, new Vector3(.02f, .258f, z), new Vector3(.046f, .008f, .046f), chrome);
            }

            // Upper tier: compact graduated cylinders & reserve beakers (top <= 0.585 -> world y <= 1.765 < Shelf 2 y = 1.82)
            for (var i = 0; i < 5; i++)
            {
                var z = -.50f + i * .25f;
                Cylinder(group, "Cylinder Base " + i, new Vector3(.02f, .317f, z), new Vector3(.095f, .010f, .095f), ceramic);
                var halfH = i % 2 == 0 ? .122f : .112f;
                Cylinder(group, "Graduated Cylinder " + i, new Vector3(.02f, .325f + halfH, z),
                    new Vector3(i % 2 == 0 ? .056f : .070f, halfH, i % 2 == 0 ? .056f : .070f), glass);
                if (i % 2 == 1)
                    Cylinder(group, "Calibration Band " + i, new Vector3(.02f, .515f, z), new Vector3(.074f, .009f, .074f), teal);
            }
            return group.gameObject;
        }

        private Transform CreateGroup(string name, Vector3 localPosition, Transform parent = null)
        {
            var go = new GameObject(name);
            go.transform.SetParent(parent == null ? root : parent, false);
            go.transform.localPosition = localPosition;
            return go.transform;
        }

        private GameObject Block(Transform parent, string name, Vector3 pos, Vector3 scale, Material mat) =>
            Primitive(PrimitiveType.Cube, parent, name, pos, scale, mat);

        private GameObject Cylinder(Transform parent, string name, Vector3 pos, Vector3 scale, Material mat) =>
            Primitive(PrimitiveType.Cylinder, parent, name, pos, scale, mat);

        private GameObject Sphere(Transform parent, string name, Vector3 pos, Vector3 scale, Material mat) =>
            Primitive(PrimitiveType.Sphere, parent, name, pos, scale, mat);

        private static GameObject Primitive(PrimitiveType type, Transform parent, string name, Vector3 pos, Vector3 scale, Material mat)
        {
            var go = GameObject.CreatePrimitive(type);
            go.name = name;
            go.transform.SetParent(parent, false);
            go.transform.localPosition = pos;
            go.transform.localScale = scale;
            var collider = go.GetComponent<Collider>();
            if (collider != null) Object.Destroy(collider);
            var renderer = go.GetComponent<Renderer>();
            if (renderer != null)
            {
                if (mat != null) renderer.sharedMaterial = mat;
                renderer.shadowCastingMode = ShadowCastingMode.On;
                renderer.receiveShadows = true;
            }
            return go;
        }

        private void LoadMaterials()
        {
            steel = LoadMat("Steel", new Color(.62f, .67f, .70f), .80f, .65f);
            darkSteel = LoadMat("DarkSteel", new Color(.22f, .25f, .28f), .72f, .45f);
            chrome = LoadMat("Chrome", new Color(.84f, .86f, .88f), .95f, .88f);
            glass = LoadMat("Glass", new Color(.72f, .88f, .90f, .34f), 0f, .90f, transparent: true);
            amber = LoadMat("Amber", new Color(.68f, .38f, .10f, .68f), 0f, .82f, transparent: true);
            teal = LoadMat("Teal", new Color(.18f, .68f, .62f), 0f, .65f);
            ceramic = LoadMat("Ceramic", new Color(.93f, .94f, .92f), 0f, .72f);
            ivory = LoadMat("Ivory", new Color(.88f, .89f, .87f), 0f, .35f);
            safetyGreen = LoadMat("SafetyGreen", new Color(.15f, .56f, .38f), .08f, .45f);
            safetyYellow = LoadMat("SafetyYellow", new Color(.90f, .70f, .14f), .05f, .50f);
            safetyRed = LoadMat("SafetyRed", new Color(.82f, .22f, .20f), .05f, .48f);
            statusGlow = LoadMat("StatusGlow", new Color(.24f, .82f, .62f), 0f, .60f, emissive: true);
            beaconGlow = new Material(statusGlow) { name = "BuilderBeaconEmissive" };
            beaconGlow.EnableKeyword("_EMISSION");
            beaconGlow.SetColor(EmissionColorId, new Color(.18f, .72f, .55f) * .38f);
            ownedMaterials.Add(beaconGlow);
            heatGlow = LoadMat("HeatGlow", new Color(.92f, .38f, .14f), 0f, .55f, emissive: true);
            analysisScreen = LoadMat("AnalysisScreen", new Color(.14f, .58f, .62f), 0f, .75f, emissive: true);
            hotplateScreen = LoadMat("HotplateScreen", new Color(.85f, .55f, .18f), 0f, .70f, emissive: true);
            scrubberLiquid = LoadMat("ScrubberLiquid", new Color(.22f, .72f, .65f, .72f), 0f, .72f, transparent: true);
        }

        private Material LoadMat(string name, Color fallbackColor, float metallic, float smoothness,
            bool transparent = false, bool emissive = false)
        {
            var existing = Resources.Load<Material>("Art/" + name);
            if (existing != null) return existing;

            var shader = Shader.Find("Standard") ?? Shader.Find("Diffuse");
            var mat = new Material(shader) { name = "BuilderFallback_" + name, color = fallbackColor };
            if (mat.HasProperty("_Metallic")) mat.SetFloat("_Metallic", metallic);
            if (mat.HasProperty("_Glossiness")) mat.SetFloat("_Glossiness", smoothness);
            if (transparent)
            {
                mat.SetFloat("_Mode", 3f);
                mat.SetInt("_SrcBlend", (int)BlendMode.SrcAlpha);
                mat.SetInt("_DstBlend", (int)BlendMode.OneMinusSrcAlpha);
                mat.SetInt("_ZWrite", 0);
                mat.EnableKeyword("_ALPHABLEND_ON");
                mat.renderQueue = 3000;
            }
            if (emissive)
            {
                mat.EnableKeyword("_EMISSION");
                mat.SetColor(EmissionColorId, fallbackColor * .8f);
            }
            ownedMaterials.Add(mat);
            return mat;
        }
    }
}
