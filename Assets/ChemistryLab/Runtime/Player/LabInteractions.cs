using UnityEngine;

namespace ChemistryLab.Desktop
{
    public abstract class LabInteractable : MonoBehaviour
    {
        protected DesktopLabGame Game { get; private set; }
        private GameObject highlight;
        private GameObject focusOutline;
        private static Material outlineMaterial;

        public abstract string Prompt { get; }

        public void Initialise(DesktopLabGame game, GameObject highlightObject = null)
        {
            Game = game;
            highlight = highlightObject;
            SetFocused(false);
        }

        public virtual void SetFocused(bool focused)
        {
            if (highlight != null)
            {
                highlight.SetActive(focused);
            }
            if (focused && focusOutline == null)
            {
                CreateFocusOutline();
            }
            if (focusOutline != null)
            {
                focusOutline.SetActive(focused);
            }
        }

        private void CreateFocusOutline()
        {
            var renderers = GetComponentsInChildren<Renderer>(false);
            var found = false;
            var bounds = new Bounds();
            for (var i = 0; i < renderers.Length; i++)
            {
                if (!renderers[i].enabled || renderers[i] is ParticleSystemRenderer || (highlight != null
                    && renderers[i].transform.IsChildOf(highlight.transform))) continue;
                if (!found) { bounds = renderers[i].bounds; found = true; }
                else bounds.Encapsulate(renderers[i].bounds);
            }
            if (!found) return;

            if (outlineMaterial == null)
            {
                var shader = Shader.Find("Standard");
                if (shader == null) return;
                outlineMaterial = new Material(shader) { name = "Lab Interaction Outline" };
                outlineMaterial.color = LabTheme.UiEquation;
                outlineMaterial.EnableKeyword("_EMISSION");
                outlineMaterial.SetColor("_EmissionColor", LabTheme.UiEquation * .62f);
            }
            focusOutline = new GameObject("Hover Outline");
            focusOutline.transform.SetParent(transform, false);
            // Four open corners keep the label and contents visible. Build one mesh
            // in world units so scaled bottle and station parents get the same stroke.
            bounds.Expand(.045f);
            var vertices = new Vector3[32];
            var triangles = new int[48];
            var half = bounds.extents;
            var length = Mathf.Clamp(Mathf.Min(half.x, half.y) * .46f, .022f, .10f);
            var stroke = Mathf.Clamp(length * .16f, .005f, .012f);
            for (var corner = 0; corner < 4; corner++)
            {
                float x = (corner & 1) == 0 ? -1 : 1;
                float y = (corner & 2) == 0 ? -1 : 1;
                var origin = bounds.center + new Vector3(x * half.x, y * half.y, half.z);
                AddBar(corner * 2, origin, -x * length, -y * stroke);
                AddBar(corner * 2 + 1, origin, -x * stroke, -y * length);
            }

            var mesh = new Mesh { name = "Focus brackets", vertices = vertices, triangles = triangles };
            mesh.RecalculateNormals();
            focusOutline.AddComponent<MeshFilter>().sharedMesh = mesh;
            var renderer = focusOutline.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = outlineMaterial;
            renderer.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            renderer.receiveShadows = false;

            void AddBar(int bar, Vector3 start, float width, float height)
            {
                var v = bar * 4;
                var t = bar * 6;
                var right = Vector3.right * width;
                var up = Vector3.up * height;
                vertices[v] = transform.InverseTransformPoint(start);
                vertices[v + 1] = transform.InverseTransformPoint(start + right);
                vertices[v + 2] = transform.InverseTransformPoint(start + right + up);
                vertices[v + 3] = transform.InverseTransformPoint(start + up);
                triangles[t] = triangles[t + 3] = v;
                triangles[t + 1] = triangles[t + 5] = v + (width * height > 0 ? 1 : 3);
                triangles[t + 2] = triangles[t + 4] = v + 2;
            }
        }

        protected virtual void OnDestroy()
        {
            if (focusOutline != null) Destroy(focusOutline.GetComponent<MeshFilter>().sharedMesh);
        }

        public abstract void Interact();
    }

    public sealed class ChemicalBottleInteractable : LabInteractable
    {
        public string ChemicalId { get; set; }

        public override string Prompt
        {
            get
            {
                var chemical = DesktopChemistryDatabase.GetChemical(ChemicalId);
                return chemical == null
                    ? LabLocalization.Text("E · Kiểm tra chai", "E · Inspect bottle")
                    : LabLocalization.Text("E · Lấy " + chemical.Formula + " — " + chemical.Name,
                        "E · Pick up " + chemical.Formula);
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.SelectChemical(ChemicalId, transform);
            }
        }
    }

    public sealed class VesselInteractable : LabInteractable
    {
        public LabStation Station { get; set; }

        public override string Prompt
        {
            get
            {
                if (Game == null)
                {
                    return LabLocalization.Text(
                        "E · Kiểm tra bình phản ứng",
                        "E · Inspect reaction vessel");
                }

                if (Game.Catastrophes.Broken(Station))
                    return LabLocalization.Text("Cần dọn và thay bình tại bồn rửa.", "Clean up and replace the vessel at the sink.");

                if (Game.SelectedChemical != null)
                {
                    if (Game.HasStagedSample(Station))
                    {
                        return LabLocalization.Text(
                            "Backspace · Cất mẫu đang cầm trước khi nạp ",
                            "Backspace · Put away held sample before loading ")
                            + Game.GetStagedSampleLabel(Station);
                    }

                    return LabLocalization.Text("Cần đặt ", "Place ")
                        + Game.SelectedChemical.Formula
                        + LabLocalization.Text(
                            " xuống khay trước khi nạp bình",
                            " on the tray before loading the vessel");
                }

                if (Game.HasStagedSample(Station))
                {
                    return LabLocalization.Text("F / E · Nạp ", "F / E · Load ")
                        + Game.GetStagedSampleLabel(Station)
                        + LabLocalization.Text(" từ khay đặt mẫu", " from preparation tray")
                        + LabLocalization.Text(" · R / Shift+R chỉnh nhiệt", " · R / Shift+R temp");
                }

                if (Game.SelectedChemical == null)
                {
                    if (Game.CanCollectProduct(Station))
                    {
                        return LabLocalization.Text(
                            "E · Thu và lưu sản phẩm vào kho",
                            "E · Collect and store product")
                            + LabLocalization.Text(" · R / Shift+R chỉnh nhiệt", " · R / Shift+R temp");
                    }

                    var basePrompt = LabLocalization.Text(
                        "E · Bình phản ứng — cần mẫu trên khay",
                        "E · Reaction vessel — sample tray is empty");
                    return Game.GetVesselAdditionCount(Station) > 0
                        ? basePrompt + LabLocalization.Text(" · R / Shift+R chỉnh nhiệt", " · R / Shift+R temp")
                        : basePrompt;
                }

                return LabLocalization.Text(
                    "E · Kiểm tra bình phản ứng",
                    "E · Inspect reaction vessel");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                if (!Game.HasStagedSample(Station)
                    && Game.SelectedChemical == null
                    && Game.CanCollectProduct(Station))
                {
                    Game.CollectProduct(Station);
                }
                else
                {
                    Game.AddSelectedToVessel(Station);
                }
            }
        }
    }

    public sealed class SamplePreparationInteractable : LabInteractable
    {
        public LabStation Station { get; set; }

        public override string Prompt
        {
            get
            {
                if (Game == null)
                {
                    return LabLocalization.Text(
                        "E · Kiểm tra khay đặt mẫu",
                        "E · Inspect preparation tray");
                }

                if (Game.SelectedChemical != null)
                {
                    if (Game.HasStagedSample(Station))
                    {
                        return LabLocalization.Text("Khay đã có ", "Tray contains ")
                            + Game.GetStagedSampleLabel(Station)
                            + LabLocalization.Text(
                                " · Backspace để cất mẫu đang cầm",
                                " · Backspace to put away held sample");
                    }

                    return LabLocalization.Text("E · Đặt ", "E · Place ")
                        + Game.SelectedChemical.Formula
                        + LabLocalization.Text(" xuống khay · ", " on tray · ")
                        + Game.SelectedAmountGrams.ToString("0.#") + " g";
                }

                return Game.HasStagedSample(Station)
                    ? LabLocalization.Text("E · Cầm lại ", "E · Pick up ")
                      + Game.GetStagedSampleLabel(Station)
                      + LabLocalization.Text(" từ khay", " from tray")
                    : LabLocalization.Text(
                        "Khay đặt mẫu đang trống",
                        "Preparation tray is empty");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.ToggleSampleOnPreparationSurface(Station);
            }
        }
    }

    public sealed class ThermalControlInteractable : LabInteractable
    {
        public LabStation Station { get; set; }

        public override string Prompt
        {
            get
            {
                return LabLocalization.Text(
                    "R / E · Gia nhiệt bình thêm 25 °C",
                    "R / E · Heat vessel by 25 °C");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.OperateThermalAppliance(Station);
            }
        }
    }

    public sealed class SinkInteractable : LabInteractable
    {
        public override string Prompt
        {
            get
            {
                if (Game != null && (Game.Catastrophes.Broken(LabStation.Workbench) || Game.Catastrophes.Broken(LabStation.FumeHood)))
                    return LabLocalization.Text("E · Dọn dẹp và thay thiết bị", "E · Clean up and replace equipment");
                return LabLocalization.Text(
                    "E · Rửa sạch toàn bộ cốc phản ứng",
                    "E · Wash all reaction vessels");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.WashVessels();
            }
        }
    }

    public sealed class AnalysisInteractable : LabInteractable
    {
        public override string Prompt
        {
            get
            {
                return LabLocalization.Text(
                    "E / B · Mở bàn đặt hàng và giao dịch",
                    "E / B · Open supply and brokerage");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.OpenOperations(LabOperationsPage.Store);
            }
        }
    }

    public sealed class ElementTileInteractable : LabInteractable
    {
        public int AtomicNumber { get; set; }

        public override string Prompt
        {
            get
            {
                var element = HighSchoolPeriodicTable.Get(AtomicNumber);
                return element == null
                    ? LabLocalization.Text(
                        "E · Kiểm tra ô nguyên tố",
                        "E · Inspect element tile")
                    : LabLocalization.Text("E · Phân tích ", "E · Analyse ")
                      + element.Symbol + " — " + element.Name;
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.InspectElement(AtomicNumber);
            }
        }
    }

    public sealed class RespiratorStationInteractable : LabInteractable
    {
        public override string Prompt
        {
            get
            {
                var safety = Game == null ? null : Game.SafetySystem;
                if (safety == null)
                {
                    return LabLocalization.Text(
                        "E · Kiểm tra tủ PPE",
                        "E · Inspect PPE cabinet");
                }

                if (!safety.RespiratorOwned)
                {
                    return LabLocalization.Text(
                        "E · Mua và đeo mặt nạ lọc độc · ",
                        "E · Buy and wear respirator · ")
                        + LabSafetySystem.RespiratorPrice
                        + LabLocalization.Text(" tín dụng", " credits");
                }

                return safety.RespiratorEquipped
                    ? LabLocalization.Text(
                        "E · Tháo mặt nạ lọc độc",
                        "E · Remove respirator")
                    : LabLocalization.Text(
                        "E · Đeo mặt nạ lọc độc",
                        "E · Wear respirator");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.ToggleRespirator();
            }
        }
    }

    public sealed class GasTrapInteractable : LabInteractable
    {
        public override string Prompt
        {
            get
            {
                var safety = Game == null ? null : Game.SafetySystem;
                return safety != null && safety.GasTrapConnected
                    ? LabLocalization.Text(
                        "F / E · Tháo bình cách ly khỏi hệ rửa khí",
                        "F / E · Disconnect isolation trap")
                    : LabLocalization.Text(
                        "F / E · Nối bình cách ly vào hệ rửa khí",
                        "F / E · Connect isolation trap");
            }
        }

        public override void Interact()
        {
            if (Game != null)
            {
                Game.ToggleGasTrap();
            }
        }
    }

    public sealed class HoodVentilationInteractable : LabInteractable
    {
        public override string Prompt
        {
            get
            {
                var safety = Game == null ? null : Game.SafetySystem;
                return safety != null && safety.FumeHoodFanOn
                    ? LabLocalization.Text("F / E · Tắt quạt tủ hút", "F / E · Turn off hood fan")
                    : LabLocalization.Text("F / E · Bật quạt tủ hút", "F / E · Turn on hood fan");
            }
        }

        public override void Interact()
        {
            if (Game != null) Game.ToggleFumeHoodFan();
        }
    }

    public sealed class TestTubeRackInteractable : LabInteractable
    {
        public override string Prompt
        {
            get { return LabLocalization.Text("E · Kiểm tra giá ống nghiệm", "E · Inspect test tube rack"); }
        }

        public override void Interact()
        {
            if (Game != null && Game.Hud != null)
                Game.Hud.ShowTransient(LabLocalization.Text(
                    "Ống nghiệm dùng để quan sát. Đặt mẫu trên khay trước khi nạp bình.",
                    "Test tubes are for observation. Stage samples on the tray before loading a vessel."));
        }
    }

    [RequireComponent(typeof(CharacterController))]
    public sealed partial class FirstPersonChemistController : MonoBehaviour
    {
        private const float WalkSpeed = 2.45f;
        private const float RunSpeed = 4.65f;
        private const float Gravity = -22f;
        private const string MouseSensitivityKey = "chemistryLab.desktop.mouseSensitivity";
        private const float DefaultMouseSensitivity = 2.1f;
        public const float MinMouseSensitivity = 0.6f;
        public const float MaxMouseSensitivity = 4.5f;
        private const float InteractionDistance = 3.35f;
        private const float AimAssistRadius = 0.055f;
        private const float NormalFieldOfView = 66f;
        private const float MinimumFieldOfView = 34f;

        public static float MouseSensitivity
        {
            get
            {
                return Mathf.Clamp(
                    PlayerPrefs.GetFloat(MouseSensitivityKey, DefaultMouseSensitivity),
                    MinMouseSensitivity,
                    MaxMouseSensitivity);
            }
            set
            {
                var clamped = Mathf.Clamp(value, MinMouseSensitivity, MaxMouseSensitivity);
                PlayerPrefs.SetFloat(MouseSensitivityKey, clamped);
                PlayerPrefs.Save();
            }
        }

        private CharacterController controller;
        private Camera viewCamera;
        private DesktopLabGame game;
        private Transform handsRoot;
        private Vector3 handsBasePosition;
        private Vector3 cameraBasePosition;
        private LabInteractable focusedInteractable;
        private LabTouchZone moveTouchZone;
        private LabTouchZone lookTouchZone;
        private float verticalVelocity;
        private float pitch;
        private float accidentTrauma, accidentPhase;
        private bool paused;
        private bool cinematic;
        private bool moving;
        private bool running;
        private bool sprintRequested;
        private bool titleView;
        private Pose savedView;
        private float savedFov;
        private float zoomFieldOfView = NormalFieldOfView;

        public bool IsPaused
        {
            get { return paused; }
        }

        public Camera ViewCamera
        {
            get { return viewCamera; }
        }

        public string FocusedPrompt
        {
            get { return focusedInteractable == null ? "—" : focusedInteractable.Prompt; }
        }

        public bool IsMoving
        {
            get { return moving; }
        }

        public bool IsRunning
        {
            get { return running; }
        }

        public void SetTouchZones(LabTouchZone moveZone, LabTouchZone lookZone)
        {
            moveTouchZone = moveZone;
            lookTouchZone = lookZone;
        }

        public void SetSprintRequested(bool requested)
        {
            sprintRequested = requested;
        }

        public bool CanUseGameplayActions
        {
            get { return game != null && !paused && !cinematic && !game.ReactionCameraActive
                && (game.Hud == null || (!game.Hud.MainMenuVisible && !game.Hud.PauseMenuVisible && !game.Hud.SettingsVisible)); }
        }

        private bool RaycastInteractable(out LabInteractable hitTarget)
        {
            hitTarget = null;
            if (viewCamera == null) return false;

            var origin = viewCamera.transform.position;
            var forward = viewCamera.transform.forward;
            RaycastHit rayHit;
            var hasRayHit = Physics.Raycast(
                origin,
                forward,
                out rayHit,
                InteractionDistance,
                Physics.DefaultRaycastLayers,
                QueryTriggerInteraction.Ignore);

            if (hasRayHit)
            {
                var direct = rayHit.collider.GetComponentInParent<LabInteractable>();
                if (direct != null)
                {
                    hitTarget = direct;
                    return true;
                }
            }

            // Forgiving aim-assist fallback for thin bottles/tubes/handles without snapping through solid walls.
            var maxDist = hasRayHit ? rayHit.distance : InteractionDistance;
            RaycastHit sphereHit;
            if (Physics.SphereCast(
                origin,
                AimAssistRadius,
                forward,
                out sphereHit,
                InteractionDistance,
                Physics.DefaultRaycastLayers,
                QueryTriggerInteraction.Ignore))
            {
                var candidate = sphereHit.collider.GetComponentInParent<LabInteractable>();
                if (candidate != null && sphereHit.distance > 0.001f && sphereHit.distance <= maxDist + 0.01f)
                {
                    var toTarget = sphereHit.point - origin;
                    var len = toTarget.magnitude;
                    RaycastHit losHit;
                    if (len > 0.001f
                        && (!Physics.Raycast(origin, toTarget / len, out losHit, len,
                            Physics.DefaultRaycastLayers, QueryTriggerInteraction.Ignore)
                            || losHit.collider == sphereHit.collider
                            || losHit.collider.GetComponentInParent<LabInteractable>() == candidate))
                    {
                        hitTarget = candidate;
                        return true;
                    }
                }
            }

            return false;
        }

        public void DispatchInteract()
        {
            if (!CanUseGameplayActions) return;
            LabInteractable target;
            if (RaycastInteractable(out target))
            {
                target.Interact();
            }
        }

        public void DispatchInspect()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.ToggleInspector();
            }
        }

        public void DispatchPutAway()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.ClearSelectedChemical();
            }
        }

        public void DispatchAmount(float delta)
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.AdjustSelectedAmount(delta);
            }
        }

        public void DispatchTemperature(float deltaC)
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.AdjustVesselTemperature(deltaC);
            }
        }

        public void DispatchDilute()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.DiluteCurrentVessel();
            }
        }

        public void DispatchCollect()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.CollectProduct(game.CurrentVesselStation);
            }
        }

        public void DispatchInventory()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.CycleSynthesizedBatch();
            }
        }

        public void DispatchRespirator()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.ToggleRespirator();
            }
        }

        public void DispatchGasTrap()
        {
            if (!CanUseGameplayActions) return;
            if (game != null)
            {
                game.ToggleGasTrap();
            }
        }

        private void DispatchContextAction()
        {
            if (!CanUseGameplayActions || viewCamera == null) return;
            LabInteractable target;
            if (!RaycastInteractable(out target)) return;
            if (target is VesselInteractable || target is GasTrapInteractable
                || target is HoodVentilationInteractable) target.Interact();
        }

        private void DispatchHeatAction(bool heating = true)
        {
            if (!CanUseGameplayActions || viewCamera == null) return;
            LabInteractable target;
            if (RaycastInteractable(out target))
            {
                var vessel = target as VesselInteractable;
                if (vessel != null)
                {
                    game.AdjustVesselTemperature(vessel.Station, heating ? 25f : -25f);
                    return;
                }

                var heater = target as ThermalControlInteractable;
                if (heater != null)
                {
                    if (heating) heater.Interact();
                    else game.AdjustVesselTemperature(heater.Station, -25f);
                    return;
                }
            }

            game.AdjustVesselTemperature(heating ? 25f : -25f);
        }

        public void DispatchPause()
        {
            if (game != null)
            {
                game.HandleEscape();
            }
        }

        public void SetCursorLocked(bool locked)
        {
            if (paused)
            {
                Cursor.lockState = CursorLockMode.None;
                Cursor.visible = true;
                return;
            }

            Cursor.lockState = locked ? CursorLockMode.Locked : CursorLockMode.None;
            Cursor.visible = !locked;
        }

        public void ToggleCursorLock()
        {
            if (paused)
            {
                return;
            }

            SetCursorLocked(Cursor.lockState != CursorLockMode.Locked);
        }

        private int titleViewPreset;

        // The title uses the same HDR camera. Preserve even a zoomed or bobbed pose.
        internal void SetTitleView(bool visible)
        {
            if (titleView == visible) return;
            titleView = visible;
            var lens = viewCamera.transform;
            if (visible)
            {
                savedView = new Pose(lens.localPosition, lens.localRotation);
                savedFov = viewCamera.fieldOfView;
                ApplyTitleViewPose(titleViewPreset);
            }
            else
            {
                lens.SetLocalPositionAndRotation(savedView.position, savedView.rotation);
                viewCamera.fieldOfView = savedFov;
            }
            if (handsRoot != null) handsRoot.gameObject.SetActive(!visible && !cinematic);
        }

        internal void SetTitleViewPreset(int preset)
        {
            titleViewPreset = Mathf.Clamp(preset, 0, 2);
            if (titleView) ApplyTitleViewPose(titleViewPreset);
        }

        private void ApplyTitleViewPose(int preset)
        {
            var lens = viewCamera.transform;
            switch (preset)
            {
                case 1: // Fume hood
                    lens.position = new Vector3(1.95f, 1.58f, -2.05f);
                    lens.LookAt(new Vector3(0f, 1.48f, -4.55f));
                    viewCamera.fieldOfView = 52f;
                    break;
                case 2: // Full lab overview
                    lens.position = new Vector3(4.55f, 1.72f, 4.75f);
                    lens.LookAt(new Vector3(-0.75f, 1.12f, -1.65f));
                    viewCamera.fieldOfView = 62f;
                    break;
                default: // Workbench hero
                    lens.position = new Vector3(1.38f, 1.49f, 1.76f);
                    lens.LookAt(new Vector3(.35f, 1.23f, .08f));
                    viewCamera.fieldOfView = 41f;
                    break;
            }
        }

        public void SetCinematicMode(bool value)
        {
            cinematic = value;
            StopLocomotion();
            if (value)
            {
                FinishPickup();
                releasing = null;
                reachDuration = 0f;
            }
            if (moveTouchZone != null) moveTouchZone.ResetPointer();
            if (lookTouchZone != null) lookTouchZone.ResetPointer();

            if (handsRoot != null)
            {
                handsRoot.gameObject.SetActive(!value);
            }

            if (value)
            {
                if (focusedInteractable != null)
                {
                    focusedInteractable.SetFocused(false);
                    focusedInteractable = null;
                }

                if (game != null && game.Hud != null)
                {
                    game.Hud.SetInteractionPrompt(string.Empty);
                }
            }
        }

        public void Initialise(DesktopLabGame owner, Camera camera, Transform handRig)
        {
            game = owner;
            viewCamera = camera;
            handsRoot = handRig;
            handsBasePosition = handRig == null ? Vector3.zero : handRig.localPosition;
            cameraBasePosition = camera.transform.localPosition;
            pitch = Mathf.DeltaAngle(0f, camera.transform.localEulerAngles.x);
            controller = GetComponent<CharacterController>();
            controller.minMoveDistance = 0f;
            BindHands();
            SetPaused(false);
        }

        private void Update()
        {
            if (game == null || game.IsLoading || viewCamera == null)
            {
                return;
            }

            if (moveTouchZone == null && game.Hud != null)
            {
                moveTouchZone = game.Hud.MoveTouchZone;
                lookTouchZone = game.Hud.LookTouchZone;
            }

            if (cinematic || game.ReactionCameraActive)
            {
                if (moveTouchZone != null) moveTouchZone.ResetPointer();
                if (lookTouchZone != null) lookTouchZone.ResetPointer();

                if (Input.GetKeyDown(KeyCode.Space)
                    || Input.GetKeyDown(KeyCode.E)
                    || Input.GetKeyDown(KeyCode.Escape))
                {
                    game.SkipReactionCamera();
                }

                if (Input.GetKeyDown(KeyCode.F10)) game.ToggleReducedMotion();
                return;
            }

            if (game.Hud != null && game.Hud.HandleOnboardingKeyDown())
            {
                return;
            }

            if (Input.GetKeyDown(KeyCode.Escape))
            {
                if (game.Hud != null && game.Hud.OperationsVisible && game.Hud.DefocusOperationsSearch())
                {
                    return;
                }
                if (moveTouchZone != null) moveTouchZone.ResetPointer();
                if (lookTouchZone != null) lookTouchZone.ResetPointer();
                game.HandleEscape();
                return;
            }

            var operationsShortcut = Input.GetKeyDown(KeyCode.Tab) || Input.GetKeyDown(KeyCode.Q);
            var storeShortcut = Input.GetKeyDown(KeyCode.B);
            var organicShortcut = Input.GetKeyDown(KeyCode.O);
            if (game.Hud.OperationsVisible)
            {
                if (game.Hud.OperationsEditingText) return;
                if (organicShortcut) game.OpenOperations(LabOperationsPage.OrganicLab);
                else if (storeShortcut) game.OpenOperations(LabOperationsPage.Store);
                else if (operationsShortcut) game.CloseOperations();
                return;
            }

            // Gated strictly when paused or when menus are active!
            if (paused || (game.Hud != null && (game.Hud.MainMenuVisible || game.Hud.SettingsVisible || game.Hud.PauseMenuVisible)))
            {
                if (moveTouchZone != null) moveTouchZone.ResetPointer();
                if (lookTouchZone != null) lookTouchZone.ResetPointer();
                return;
            }

            // Contextual desktop mouse cursor release without stranding pointer lock
            if (Input.GetKeyDown(KeyCode.LeftAlt) || Input.GetKeyDown(KeyCode.RightAlt))
            {
                ToggleCursorLock();
            }

            if (Cursor.lockState != CursorLockMode.Locked && !paused && !game.Hud.TouchControlsEnabled)
            {
                if (Input.GetMouseButtonDown(0))
                {
                    var eventSystem = UnityEngine.EventSystems.EventSystem.current;
                    var isPointerOverUi = eventSystem != null && eventSystem.IsPointerOverGameObject();
                    if (!isPointerOverUi)
                    {
                        SetCursorLocked(true);
                    }
                }
            }

            // Active gameplay hotkeys - using shared dispatch
            if (Input.GetKeyDown(KeyCode.H))
            {
                game.ToggleOnboarding();
                return;
            }
            if (Input.GetKeyDown(KeyCode.F))
            {
                DispatchContextAction();
            }

            if (Input.GetKeyDown(KeyCode.V)) DispatchInspect();
            if (Input.GetKeyDown(KeyCode.G)) game.SetMissionGuide(!game.MissionGuideEnabled);
            if (Input.GetKeyDown(KeyCode.R))
            {
                var cooling = Input.GetKey(KeyCode.LeftShift) || Input.GetKey(KeyCode.RightShift);
                DispatchHeatAction(!cooling);
            }
            if (organicShortcut || operationsShortcut || storeShortcut)
            {
                game.OpenOperations(organicShortcut ? LabOperationsPage.OrganicLab
                    : storeShortcut ? LabOperationsPage.Store : LabOperationsPage.Missions);
                return;
            }
            if (Input.GetKeyDown(KeyCode.Backspace) || Input.GetKeyDown(KeyCode.X)) DispatchPutAway();
            for (var slot = 0; slot < 9; slot++)
            {
                if (Input.GetKeyDown((KeyCode)((int)KeyCode.Alpha1 + slot)))
                {
                    game.SelectQuickChemical(slot);
                    break;
                }
            }

            if (Input.GetKeyDown(KeyCode.F10))
            {
                game.ToggleReducedMotion();
                game.AudioSystem.PlayUiClick();
            }

            if (Input.GetKeyDown(KeyCode.F9) || Input.GetKeyDown(KeyCode.M))
            {
                game.ToggleAudio();
            }

            if (Input.GetKeyDown(KeyCode.F3))
            {
                game.ToggleDiagnostics();
            }

            if (Input.GetKeyDown(KeyCode.F6))
            {
                DispatchRespirator();
            }

            if (Input.GetKeyDown(KeyCode.F7))
            {
                DispatchGasTrap();
            }

            if (Input.GetKeyDown(KeyCode.LeftBracket))
            {
                DispatchAmount(-1f);
            }

            if (Input.GetKeyDown(KeyCode.RightBracket))
            {
                DispatchAmount(1f);
            }

            if (Input.GetKeyDown(KeyCode.PageUp))
            {
                DispatchTemperature(25f);
            }

            if (Input.GetKeyDown(KeyCode.PageDown))
            {
                DispatchTemperature(-25f);
            }

            if (Input.GetKeyDown(KeyCode.F8))
            {
                DispatchDilute();
            }

            if (Input.GetKeyDown(KeyCode.C))
            {
                DispatchCollect();
            }

            if (Input.GetKeyDown(KeyCode.I))
            {
                DispatchInventory();
            }

            if (!CanUseGameplayActions) return;
            UpdateZoom();
            var look = lookTouchZone != null ? lookTouchZone.ConsumeLookDelta() : Vector2.zero;
            var locked = Cursor.lockState == CursorLockMode.Locked && !game.Hud.TouchControlsEnabled;
            if (locked)
                look += new Vector2(Input.GetAxisRaw("Mouse X"), Input.GetAxisRaw("Mouse Y")) * MouseSensitivity;
            var input = new Vector2(Input.GetAxisRaw("Horizontal"), Input.GetAxisRaw("Vertical"));
            if (moveTouchZone != null) input += moveTouchZone.InputVector;
            var zoom = !game.Hud.TouchControlsEnabled && (Input.GetKey(KeyCode.Z) || (locked && Input.GetMouseButton(1)));
            StepMotion(input, look, Input.GetKey(KeyCode.LeftShift) || sprintRequested,
                Input.GetKey(KeyCode.LeftControl) || Input.GetKey(KeyCode.RightControl), zoom, Time.deltaTime);
            UpdateInteraction();
            game.UpdatePlayerZone(transform.position);
        }

        private void UpdateInteraction()
        {
            LabInteractable next;
            RaycastInteractable(out next);

            if (next != focusedInteractable)
            {
                if (focusedInteractable != null)
                {
                    focusedInteractable.SetFocused(false);
                }

                focusedInteractable = next;
                if (focusedInteractable != null)
                {
                    focusedInteractable.SetFocused(true);
                }
            }

            game.Hud.SetInteractionPrompt(
                focusedInteractable == null ? string.Empty : focusedInteractable.Prompt);

            if (focusedInteractable != null && Input.GetKeyDown(KeyCode.E))
            {
                DispatchInteract();
            }
        }

        private void UpdateZoom()
        {
            if (!game.Hud.TouchControlsEnabled && Cursor.lockState == CursorLockMode.Locked)
            {
                var scroll = Input.GetAxis("Mouse ScrollWheel");
                if (Mathf.Abs(scroll) > 0.001f)
                    zoomFieldOfView = Mathf.Clamp(zoomFieldOfView - Mathf.Sign(scroll) * 4f,
                        MinimumFieldOfView, NormalFieldOfView);
            }
        }

        public void AddAccidentTrauma(float amount)
        {
            if (!LabAccessibility.ReducedMotion) accidentTrauma = Mathf.Clamp01(accidentTrauma + amount);
        }

        public void ClearAccidentTrauma() => accidentTrauma = 0f;

        public void SetPausedFromUi(bool value)
        {
            SetPaused(value);
        }

        private void SetPaused(bool value)
        {
            paused = value;
            if (value) StopLocomotion();
            if (value && focusedInteractable != null)
            {
                focusedInteractable.SetFocused(false);
                focusedInteractable = null;
                if (game != null && game.Hud != null)
                    game.Hud.SetInteractionPrompt(string.Empty);
            }
            if (moveTouchZone != null) moveTouchZone.ResetPointer();
            if (lookTouchZone != null) lookTouchZone.ResetPointer();
            var touch = game != null && game.Hud != null && game.Hud.TouchControlsEnabled;
            Cursor.lockState = value || touch ? CursorLockMode.None : CursorLockMode.Locked;
            Cursor.visible = value || touch;
            if (game != null)
            {
                game.SetPaused(value);
            }
        }

        private void OnApplicationFocus(bool hasFocus)
        {
            if (!hasFocus && !paused)
            {
                SetPaused(true);
            }
        }
    }
}
