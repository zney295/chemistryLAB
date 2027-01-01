using System;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    // The game has already accepted the action. Only presentation lives here.
    // Interruptions resolve to the accepted pose and never write inventory or chemistry.
    internal sealed class SampleTransferVisual : IDisposable
    {
        private enum Motion { Idle, Placing, Pouring }
        private const float HandTime = .32f, TipTime = .38f, FeedTime = .46f, ReturnTime = .46f;
        public bool IsPouring => motion == Motion.Pouring;
        private static readonly Quaternion OnTray = Quaternion.Euler(0f, 180f, 0f);
        private static readonly Vector3 Outlet = new Vector3(-.009f, VesselContentsGeometry.Mouth + .063f, 0f);
        private readonly Transform tray;
        private readonly Transform pivot, mast, boom, clamp;
        private readonly LabFlowVisual flow;
        private readonly VesselReactionVisual vessel;
        private readonly DesktopLabAudio audio;
        private readonly Action<LabStation, ReactionOutcome> reactionSound;
        private readonly LabStation station;
        private Motion motion;
        private Transform bottle, contents, lid, ribs;
        private Pose from, lidPose, ribsPose;
        private float viscosity, feedDuration;
        private readonly BottleFill fill = new BottleFill();
        private bool liquidMesh;
        private float initialScale, elapsed;
        private bool dry, pouringSound, committed;
        private ReactionOutcome pending;
        private int additionCount;

        public SampleTransferVisual(LabStation station, Transform tray, VesselReactionVisual vessel,
            DesktopLabAudio audio, Action<LabStation, ReactionOutcome> reactionSound, Material steel, Material teal)
        {
            this.station = station;
            this.tray = tray;
            this.vessel = vessel;
            this.audio = audio;
            this.reactionSound = reactionSound;
            flow = new LabFlowVisual(vessel.Root, Outlet, false);
            // A compact telescoping dispenser supports the bottle across the gap
            // between the labelled tray and the flask. All parts are visual only.
            pivot = Part("Dosing stand", tray.parent, PrimitiveType.Cylinder, teal, new Vector3(.105f, .014f, .105f));
            pivot.localPosition = new Vector3(.31f, .046f, -.17f);
            mast = Part("Lift", tray.parent, PrimitiveType.Cylinder, steel, Vector3.one);
            boom = Part("Extension", tray.parent, PrimitiveType.Cube, steel, Vector3.one);
            clamp = new GameObject("Bottle cradle").transform;
            clamp.SetParent(tray.parent, false);
            Part("Bridge", clamp, PrimitiveType.Cube, teal, new Vector3(.124f, .028f, .025f));
            foreach (var side in new[] { -1f, 1f })
                Part("Grip", clamp, PrimitiveType.Cube, teal, new Vector3(.016f, .032f, .094f))
                    .localPosition = new Vector3(.052f * side, 0f, .039f);
            MoveStand(tray.position, Quaternion.identity);
        }

        private static Transform Part(string name, Transform parent, PrimitiveType kind, Material material, Vector3 size)
        {
            var item = GameObject.CreatePrimitive(kind);
            item.name = name;
            var collider = item.GetComponent<Collider>();
            collider.enabled = false;
            Object.Destroy(collider);
            var renderer = item.GetComponent<Renderer>();
            renderer.sharedMaterial = material;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            item.transform.SetParent(parent, false);
            item.transform.localScale = size;
            return item.transform;
        }

        private void MoveStand(Vector3 basePoint, Quaternion tilt, float follow = 0f)
        {
            var joint = basePoint + tilt * new Vector3(0f, .068f, -.063f);
            clamp.SetPositionAndRotation(joint, tilt);
            var anchor = pivot.position;
            var elbow = new Vector3(anchor.x, joint.y + follow, anchor.z);
            mast.position = (anchor + elbow) * .5f;
            mast.localScale = new Vector3(.036f, Mathf.Abs(elbow.y - anchor.y) * .5f, .036f);
            boom.SetPositionAndRotation((elbow + joint) * .5f, Quaternion.LookRotation(joint - elbow));
            boom.localScale = new Vector3(.025f, .022f, Vector3.Distance(elbow, joint));
        }

        public void Place(Transform model)
        {
            Finish();
            bottle = model;
            if (bottle == null) return;
            tray.gameObject.SetActive(true);
            from = new Pose(bottle.position, bottle.rotation);
            initialScale = bottle.lossyScale.x;
            bottle.SetParent(tray, true);
            motion = Motion.Placing;
            elapsed = 0f;
            if (LabAccessibility.ReducedMotion) Finish();
        }

        public Transform Take()
        {
            Finish();
            var sample = bottle;
            bottle = null;
            tray.gameObject.SetActive(false);
            return sample;
        }

        public void Load(ChemicalDefinition chemical, Material material, ReactionOutcome result, int count, bool reacted)
        {
            Finish();
            motion = Motion.Pouring;
            elapsed = 0f;
            pending = result;
            additionCount = count;
            committed = reacted;
            pouringSound = false;
            dry = chemical.Phase == ChemicalPhase.Solid;
            if (bottle != null) bottle.SetParent(vessel.Root, true);
            tray.gameObject.SetActive(false);
            if (bottle == null || LabAccessibility.ReducedMotion || chemical.Phase == ChemicalPhase.Gas)
            {
                if (chemical.Phase != ChemicalPhase.Gas) audio.PlayPour(vessel.Root.position, dry);
                Finish();
                return;
            }
            lid = bottle.Find("Blender visual/ReagentBottle_DarkSteel");
            ribs = bottle.Find("Blender visual/ReagentBottle_Rubber");
            contents = bottle.Find("Measured contents");
            lidPose = CapPose(lid);
            ribsPose = CapPose(ribs);
            viscosity = dry ? 0f : Mathf.InverseLerp(1f, 18f, ChemicalOpticalCatalog.Resolve(chemical).RelativeViscosity);
            feedDuration = FeedTime + .12f * viscosity;
            liquidMesh = !dry && contents != null && chemical.ModelKind == ChemicalModelKind.Liquid && fill.Bind(contents);
            flow.SetProperties(viscosity, chemical.ModelKind);
            flow.Begin(material, dry, VesselContentsGeometry.SurfaceForVolume((float)result.VolumeLitres), feedDuration);
        }

        public void Tick(float dt, bool reduced)
        {
            if (motion == Motion.Idle) return;
            if (reduced) { Finish(); return; }
            if (dt <= 0f) return;
            elapsed += dt;
            if (motion == Motion.Pouring) { TickPour(); return; }
            if (elapsed >= HandTime) { Finish(); return; }
            var progress = Mathf.SmoothStep(0f, 1f, elapsed / HandTime);
            // Ease away from the near-field grip before travelling to the tray.
            var perspective = 1f + Vector3.Distance(from.position, tray.position) * 2.2f;
            var t = progress / Mathf.Lerp(perspective, 1f, progress);
            var arc = Vector3.up * (t * (1f - t) * .44f);
            bottle.SetPositionAndRotation(Vector3.Lerp(from.position, tray.position, t) + arc,
                Quaternion.Slerp(from.rotation, OnTray, t));
            bottle.localScale = Vector3.one * Mathf.Lerp(initialScale, 1f, t);
        }

        private Pose CapPose(Transform part) => part == null ? default :
            new Pose(bottle.InverseTransformPoint(part.position), Quaternion.Inverse(bottle.rotation) * part.rotation);

        private static float Ease(float start, float end, float time) =>
            Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(start, end, time));

        private void TickPour()
        {
            var feed = elapsed - TipTime;
            var returning = feed - feedDuration;
            if (returning >= ReturnTime) { Finish(); return; }
            var t = Mathf.Clamp01(Mathf.Min(elapsed / TipTime, 1f - returning / (ReturnTime - .04f)));
            var lift = Ease(.06f, .87f, t);
            var travel = Ease(.25f, 1f, t);
            var lean = Ease(.36f, 1f, t);
            var dose = Mathf.Clamp01(feed / feedDuration);
            var drain = Mathf.Lerp(dose, dose * dose, .36f * viscosity);
            var shake = Ease(.84f, .99f, dose) * (1f - Ease(0f, .115f, returning))
                * Mathf.Sin((returning + .065f) * 53f);
            var angle = lean * (-(dry ? 116f : 107f + 6f * viscosity)
                - 24f * Ease(0f, 1f, drain) - (dry ? 5f : 2.8f) * shake);
            var tilt = Quaternion.AngleAxis(angle, Vector3.forward);
            // Carry the mouth along an arc, then hold its low lip at the outlet.
            var lip = new Vector3(.019f, .283f, 0f);
            var destination = vessel.Root.TransformPoint(Outlet);
            var start = tray.position + lip;
            var mouth = Vector3.Lerp(start, destination, travel);
            mouth.y = Mathf.Lerp(start.y, destination.y, travel) + .13f * lift * (1f - travel)
                + .052f * Mathf.Sin(Mathf.PI * travel);
            mouth.z += .028f * Mathf.Sin(Mathf.PI * travel) - .004f * Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / .22f));
            var point = mouth - tilt * lip;
            bottle.SetPositionAndRotation(point, tilt * OnTray);
            MoveStand(point, tilt, .028f * Mathf.Sin(Mathf.PI * travel) * (returning > 0f ? 1f : -1f));

            // The imported cap and knurl meshes share the bottle's base pivot.
            // Lift off the threads before moving sideways. Both pieces stay
            // parented to the bottle so interruptions cannot orphan either one.
            var park = Ease(.18f, .42f, t);
            var unscrew = Ease(0f, .22f, t);
            var capBase = Vector3.Lerp(point + Vector3.up * (.057f * unscrew),
                tray.position + new Vector3(-.071f, .055f, -.11f), park);
            var capRotation = OnTray * Quaternion.Euler(0f, 155f * unscrew, 0f);
            PositionCap(lid, lidPose, capBase, capRotation);
            PositionCap(ribs, ribsPose, capBase, capRotation);
            if (contents != null)
            {
                if (drain >= 1f)
                {
                    contents.gameObject.SetActive(false);
                    contents = null;
                }
                else if (liquidMesh) fill.Update(-angle, 1f - drain);
                else
                {
                    var slide = Ease(58f, 119f, -angle);
                    var scale = Mathf.Pow(1f - drain, 1f / 3f);
                    contents.localScale = Vector3.one * scale;
                    contents.localPosition = new Vector3(-.006f * slide, .046f * (1f - scale)
                        + slide * (.131f + .08f * drain), 0f);
                }
            }
            if (feed >= 0f && !pouringSound)
            {
                audio.PlayPour(vessel.Root.position, dry);
                pouringSound = true;
            }
            flow.Show(feed);
            if (feed >= flow.TravelTime) Contact();
        }

        private static void PositionCap(Transform part, Pose pose, Vector3 point, Quaternion rotation)
        {
            if (part != null) part.SetPositionAndRotation(point + rotation * pose.position, rotation * pose.rotation);
        }

        private void Contact()
        {
            if (pending == null) return;
            vessel.SetOutcome(pending, additionCount, pouringSound ? (dry ? .72f : 1f) : 0f);
            if (committed) reactionSound(station, pending);
            pending = null;
        }

        public void EndPour(bool discard = false)
        {
            if (motion != Motion.Pouring) return;
            if (discard) pending = null;
            Finish();
        }

        public void Finish()
        {
            switch (motion)
            {
                case Motion.Placing:
                    bottle.SetLocalPositionAndRotation(Vector3.zero, OnTray);
                    bottle.localScale = Vector3.one;
                    audio.PlayTrayContact(tray.position);
                    break;
                case Motion.Pouring:
                    Contact();
                    flow.Hide();
                    MoveStand(tray.position, Quaternion.identity);
                    if (bottle != null)
                    {
                        bottle.gameObject.SetActive(false);
                        Object.Destroy(bottle.gameObject);
                    }
                    bottle = null;
                    break;
            }
            motion = Motion.Idle;
        }

        public void Dispose()
        {
            flow.Dispose();
            fill.Dispose();
        }

        // Slice the measured cylinder with a gravity-aligned plane. Integrate
        // circular segments to keep the volume constant during the initial tip.
        private sealed class BottleFill
        {
            private const int Rings = 41, Sides = 25, NeckSlices = 12;
            private const float Radius = .0374f, Floor = .0118f, Shoulder = .203f, Lip = .283f;
            private readonly Vector3[] points = new Vector3[Rings * Sides];
            private Mesh mesh;

            public bool Bind(Transform parent)
            {
                var filter = parent.GetComponentInChildren<MeshFilter>();
                if (filter == null) return false;
                if (mesh == null)
                {
                    mesh = new Mesh { name = "Tilted sample fill" };
                    mesh.MarkDynamic();
                    var indices = new int[((Rings - 1) * Sides + Sides - 2) * 6];
                    var n = 0;
                    for (var i = 0; i < Rings - 1; i++)
                    for (var j = 0; j < Sides; j++)
                    {
                        var a = i * Sides + j;
                        var b = i * Sides + (j + 1) % Sides;
                        indices[n++] = a; indices[n++] = b; indices[n++] = a + Sides;
                        indices[n++] = b; indices[n++] = b + Sides; indices[n++] = a + Sides;
                    }
                    var top = (Rings - 1) * Sides;
                    for (var j = 1; j < Sides - 1; j++)
                    {
                        indices[n++] = 0; indices[n++] = j + 1; indices[n++] = j;
                        indices[n++] = top; indices[n++] = top + j; indices[n++] = top + j + 1;
                    }
                    mesh.vertices = points;
                    mesh.triangles = indices;
                }
                filter.transform.SetLocalPositionAndRotation(Vector3.zero, Quaternion.identity);
                filter.transform.localScale = Vector3.one;
                filter.sharedMesh = mesh;
                Update(0f, 1f);
                return true;
            }

            public void Update(float degrees, float remaining)
            {
                var axial = Mathf.Cos(degrees * Mathf.Deg2Rad);
                var radial = Mathf.Max(.00001f, Radius * Mathf.Sin(degrees * Mathf.Deg2Rad));
                var low = Mathf.Min(Floor * axial, Lip * axial) - radial;
                var high = Mathf.Max(Floor * axial, Lip * axial) + radial;
                var target = .0924f * remaining * Mathf.PI / (Shoulder - Floor);
                // Integrate along the bottle using the exact antiderivative of
                // the circular segment area, including the upright limit.
                for (var step = 0; step < 16; step++)
                {
                    var level = (low + high) * .5f;
                    var bottom = (Floor * axial - level) / radial;
                    var top = (Shoulder * axial - level) / radial;
                    var area = Mathf.Abs(top - bottom) < .001f ? Segment(bottom) :
                        (Integral(top) - Integral(bottom)) / (top - bottom);
                    // Integrate the narrowing shoulder and neck separately.
                    const float dy = (Lip - Shoulder) / NeckSlices;
                    for (var i = 0; i < NeckSlices; i++)
                    {
                        var y = Shoulder + dy * (i + .5f);
                        var ratio = RadiusAt(y) / Radius;
                        area += ratio * ratio * Segment((y * axial - level) / (radial * ratio))
                            * (dy / (Shoulder - Floor));
                    }
                    if (area < target) low = level;
                    else high = level;
                }
                var plane = (low + high) * .5f;
                var min = Floor;
                var max = Lip;
                if (axial > .00001f) max = Mathf.Clamp((plane + radial) / axial, min, max);
                if (axial < -.00001f) min = Mathf.Clamp((plane + radial) / axial, min, max);
                for (var i = 0; i < Rings; i++)
                {
                    var t = (float)i / (Rings - 1);
                    var y = Mathf.Lerp(min, max, .5f - .5f * Mathf.Cos(Mathf.PI * t));
                    var radius = RadiusAt(y);
                    var arc = Mathf.Acos(Mathf.Clamp((y * axial - plane) * Radius / (radial * radius), -1f, 1f));
                    for (var j = 0; j < Sides; j++)
                    {
                        var a = arc * (2f * j / (Sides - 1) - 1f);
                        points[i * Sides + j] = new Vector3(-radius * Mathf.Cos(a), y, radius * Mathf.Sin(a));
                    }
                }
                mesh.vertices = points;
                mesh.RecalculateNormals();
                mesh.RecalculateBounds();
            }

            private static float RadiusAt(float y) =>
                Mathf.Lerp(Radius, .019f, Ease(Shoulder, .242f, y));

            private static float Segment(float x)
            {
                x = Mathf.Clamp(x, -1f, 1f);
                return Mathf.Acos(x) - x * Mathf.Sqrt(1f - x * x);
            }

            private static float Integral(float x)
            {
                if (x <= -1f) return Mathf.PI * x;
                if (x >= 1f) return 0f;
                return x * Segment(x) - (2f / 3f) * Mathf.Pow(1f - x * x, 1.5f);
            }

            public void Dispose()
            {
                if (mesh != null) Object.Destroy(mesh);
            }
        }
    }
}
