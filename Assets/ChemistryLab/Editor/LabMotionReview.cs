using System;
using System.Collections;
using System.IO;
using System.Reflection;
using Unity.Collections;
using UnityEditor;
using UnityEditor.Media;
using UnityEngine;

namespace ChemistryLab.Desktop.Editor
{
    public static partial class LabVisualReview
    {
        private static MediaEncoder encoder;

        private static void FinishRecording()
        {
            if (encoder == null) return;
            AudioRenderer.Stop();
            encoder.Dispose();
            encoder = null;
        }

        // Exercise the actual controller and CharacterController collisions at a
        // repeatable cadence without sending simulated OS input to the desktop.
        private static IEnumerator VerifyMotion(DesktopLabGame game)
        {
            const float dt = 1f / 30f;
            var output = SessionState.GetString(OutputKey, "output/motion");
            var clip = Array.IndexOf(Environment.GetCommandLineArgs(), "-motionClip") >= 0;
            var player = game.Player;
            var camera = player.ViewCamera;
            var lens = camera.transform;
            var hands = lens.Find("POV Chemist Arms");
            var bench = LabStation.Workbench;
            var vessel = GameObject.Find("Workbench Vessel").transform;
            var tray = GameObject.Find("Workbench Sample Preparation Tray").transform;
            var stream = vessel.Find("Measured flow").GetComponent<Renderer>();
            var solution = vessel.Find("Vessel Contents").GetComponent<Renderer>();
            var motion = typeof(FirstPersonChemistController).GetMethod("StepMotion", BindingFlags.NonPublic | BindingFlags.Instance);
            var step = (Action<Vector2, Vector2, bool, bool, bool, float>)motion.CreateDelegate(
                typeof(Action<Vector2, Vector2, bool, bool, bool, float>), player);
            Time.captureDeltaTime = dt;
            LabAccessibility.ReducedMotion = false;
            if (LabLocalization.IsEnglish) game.ToggleLanguage();
            game.ResumeFromUi();
            player.enabled = false;
            yield return null;
            if (clip)
            {
                var video = new VideoTrackAttributes { width = 1280, height = 720,
                    frameRate = new MediaRational(30), bitRateMode = VideoBitrateMode.High };
                var audio = new AudioTrackAttributes { channelCount = 2, sampleRate = new MediaRational(AudioSettings.outputSampleRate) };
                encoder = new MediaEncoder(Path.GetFullPath(Path.Combine(output, "ChemistryLab3D-Motion.mp4")), video, audio);
                AudioRenderer.Start();
            }

            void Record(Texture2D pixels)
            {
                if (!encoder.AddFrame(pixels)) throw new InvalidOperationException("Could not encode gameplay frame.");
                var count = AudioRenderer.GetSampleCountForCaptureFrame();
                if (count <= 0) return;
                using var sound = new NativeArray<float>(count * 2, Allocator.Temp);
                if (!AudioRenderer.Render(sound) || !encoder.AddSamples(sound))
                    throw new InvalidOperationException("Could not encode game audio.");
            }

            IEnumerator Frames(int count, string name, Vector2 move = default, bool run = false,
                bool careful = false, Vector3? aim = null, bool zoom = false)
            {
                for (var i = 0; i < count; i++)
                {
                    var look = Vector2.zero;
                    if (aim.HasValue)
                    {
                        var target = Quaternion.LookRotation(aim.Value - lens.position).eulerAngles;
                        look.x = Mathf.DeltaAngle(player.transform.eulerAngles.y, target.y);
                        look.y = Mathf.DeltaAngle(target.x, lens.localEulerAngles.x);
                        look *= .22f;
                    }
                    step(move, look, run, careful, zoom, dt);
                    yield return null;
                    var still = i == count - 1 ? name : null;
                    if (encoder != null || still != null)
                        Save(game, output, still, 1280, 720, record: encoder != null ? Record : null);
                }
            }

            var trayAim = tray.position + Vector3.up * .06f;
            var vesselAim = vessel.position + Vector3.up * .10f;
            yield return Frames(21, "01-start");
            player.DispatchInteract();
            Require(game.SelectedChemical != null, "aimed starter bottle picked up");
            game.ToggleInspector(false);
            yield return Frames(7, "02-reach");
            yield return Frames(20, "02-grip");
            yield return Frames(12, "03-sprint", Vector2.right, run: true);
            Require(player.IsRunning && camera.fieldOfView > 67f, "sprint reaches running cadence and widens view");
            yield return Frames(14, "04-walk", Vector2.up, aim: trayAim);
            yield return Frames(15, "05-precision", Vector2.up, careful: true, aim: trayAim);
            Require(player.IsMoving && !player.IsRunning && lens.localPosition.y < 1.54f, "precision approach lowers view");
            yield return Frames(12, null, careful: true, aim: trayAim);
            Require(!player.IsMoving, "braking reaches rest");
            player.DispatchInteract();
            Require(game.HasStagedSample(bench), "centred ray places on tray");
            yield return Frames(5, "06-place", careful: true, aim: trayAim);
            yield return Frames(18, "07-staged", aim: vesselAim);
            player.DispatchInteract();
            Require(game.GetVesselAdditionCount(bench) == 1, "centred ray loads first sample");
            Require(!game.Hud.InspectorVisible, "loading leaves the inspector closed");
            yield return Frames(13, null, aim: vesselAim, zoom: true);
            Require(stream.enabled && !solution.enabled, "no visible solution before the leading grains arrive");
            yield return Frames(6, "08-grains", aim: vesselAim, zoom: true);
            Require(stream.enabled && solution.enabled, "grains reach the flask");
            var impactTime = solution.sharedMaterial.GetFloat("_VisualTime");
            Require(solution.sharedMaterial.GetFloat("_PourImpact") > 0f, "contact generates waves");
            game.SetPaused(true);
            yield return null;
            yield return null;
            Require(stream.enabled && solution.sharedMaterial.GetFloat("_VisualTime") == impactTime,
                "pause holds stream and surface clock");
            game.SetPaused(false);
            yield return Frames(21, "09-first", aim: vesselAim, zoom: true);
            Require(!stream.enabled, "first flow ends");
            game.SelectQuickChemical(2);
            yield return Frames(19, "10-second", aim: trayAim);
            player.DispatchInteract();
            yield return Frames(20, null, aim: vesselAim);
            player.DispatchInteract();
            Require(game.ReactionCameraActive && !hands.gameObject.activeSelf, "second load begins close-up");
            yield return Frames(10, "11-tip");
            yield return Frames(10, "12-pour");
            Require(stream.enabled, "second stream reaches flask");
            yield return Frames(15, "13-mix");
            yield return Frames(28, "14-precipitate");
            Require(solution.sharedMaterial.GetFloat("_PourImpact") == 0f, "waves subside");
            Save(game, output, "14-precipitate-wide", 1680, 720);
            Save(game, output, "14-precipitate-tall", 1440, 900);
            yield return Frames(70, "15-return");
            Require(!game.ReactionCameraActive && hands.gameObject.activeSelf && !stream.enabled,
                "hands return and dispenser clears");
            game.WashVessels();
            Require(!game.Hud.InspectorVisible, "washing leaves the inspector closed");
            yield return Frames(8, null);
            Load(game, bench, "calcium-carbonate", "hydrochloric-acid");
            yield return Frames(22, "16-gas-pour");
            yield return Frames(35, "17-bubbles");
            yield return Frames(31, null);
            game.SkipReactionCamera();
            for (var i = 0; i < 8 && game.ReactionCameraActive; i++) yield return null;
            player.transform.SetPositionAndRotation(new Vector3(4.81f, .02f, 1.56f), Quaternion.identity);
            Physics.SyncTransforms();
            game.ToggleInspector(false);
            var sink = new Vector3(5.25f, 1.04f, 3.57f);
            yield return Frames(10, null, aim: sink);
            player.DispatchInteract();
            yield return Frames(19, "18-wash", aim: sink, zoom: true);
            var tap = GameObject.Find("Tap water").GetComponent<Renderer>();
            Require(tap.enabled && !solution.enabled, "sink clears the flask and starts the tap");
            yield return Frames(24, null, aim: sink, zoom: true);
            Require(!tap.enabled, "tap shuts off");
            FinishRecording();
            player.transform.rotation = Quaternion.identity;
            yield return Frames(35, null, Vector2.up, run: true);
            Require(!player.IsMoving && !player.IsRunning, "counter stops gait and footsteps");
            game.ToggleReducedMotion();
            yield return Frames(8, null, Vector2.left, run: true);
            Require(player.IsRunning && camera.fieldOfView == 66f && lens.localPosition == Vector3.up * 1.63f,
                "reduced motion preserves movement without bob or sprint lens changes");
            game.WashVessels();
            Require(!tap.enabled, "reduced motion skips tap effects");
            game.ToggleReducedMotion();
            player.transform.position = new Vector3(0f, .02f, 2.1f);
            Physics.SyncTransforms();
            game.SelectQuickChemical(1);
            game.ToggleSampleOnPreparationSurface(bench);
            game.ToggleSampleOnPreparationSurface(bench);
            yield return Frames(3, null);
            game.ToggleSampleOnPreparationSurface(bench);
            game.AddSelectedToVessel(bench);
            Load(game, bench, "sodium-hydroxide");
            yield return Frames(13, null);
            game.ToggleReducedMotion();
            yield return Frames(8, null);
            Require(!game.ReactionCameraActive && !stream.enabled && solution.enabled
                && solution.sharedMaterial.GetFloat("_PourImpact") == 0f && game.GetVesselAdditionCount(bench) == 2,
                "rapid restaging and reduced motion during a pour preserve exactly two additions");
            // Reuse an unobstructed stretch of aisle and integrate equal input
            // durations, including a full stop, at three simulation frequencies.
            foreach (var frequency in new[] { 30, 60, 120 })
            {
                var origin = new Vector3(-1.2f, .08f, 3.5f);
                player.transform.SetPositionAndRotation(origin, Quaternion.identity);
                Physics.SyncTransforms();
                for (var i = 0; i < frequency; i++)
                    step(i < frequency / 2 ? Vector2.right : Vector2.zero, Vector2.zero, false, false, false, 1f / frequency);
                var distance = player.transform.position.x - origin.x;
                Require(Mathf.Abs(distance - 1.152f) < .01f && !player.IsMoving,
                    "half-second walk and braking at " + frequency + " Hz: " + distance + " m");
            }
            Debug.Log("MOTION_REVIEW_PASS");
        }
    }
}
