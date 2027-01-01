using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

namespace ChemistryLab.Desktop
{
    internal sealed class ChemistGrip
    {
        internal static readonly Vector3 Anchor = new Vector3(-.061f, .216f, .090f);
        internal static readonly Vector3 BottleOffset = new Vector3(0f, -.12f, 0f);
        private const int Sides = 16;
        private readonly Mesh mesh;
        private readonly Vector3[] pose = new Vector3[(10 + 5 * 14) * Sides];
        private readonly Vector2[] circle = new Vector2[Sides];
        private readonly bool left;
        private int cursor;
        private float previous = -1f;

        public ChemistGrip(Transform wrist, MeshRenderer glove, bool left = false)
        {
            this.left = left;
            for (var i = 0; i < Sides; i++)
            {
                var angle = i * (2f * Mathf.PI / Sides);
                circle[i] = new Vector2(Mathf.Cos(angle), Mathf.Sin(angle));
            }
            var indices = new List<int>();
            Build(0f, indices);
            mesh = new Mesh { name = left ? "Left glove grip" : "Right glove grip" };
            mesh.MarkDynamic();
            mesh.vertices = pose;
            mesh.SetTriangles(indices, 0);
            var hand = new GameObject("Articulated glove", typeof(MeshFilter), typeof(MeshRenderer));
            hand.transform.SetParent(wrist, false);
            hand.GetComponent<MeshFilter>().sharedMesh = mesh;
            var renderer = hand.GetComponent<MeshRenderer>();
            renderer.sharedMaterial = glove.sharedMaterial;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            glove.enabled = false;
            mesh.RecalculateNormals();
            previous = 0f;
        }

        public void Set(float grip)
        {
            if (Mathf.Abs(previous - grip) < .001f) return;
            previous = grip;
            Build(grip, null);
            mesh.vertices = pose;
            mesh.RecalculateNormals();
        }

        public void Dispose() => Object.Destroy(mesh);

        private void Build(float grip, List<int> indices)
        {
            cursor = 0;
            // Roll the palm from the cuff towards the knuckles. Dimensions in mm.
            Palm(0, 91, 18, 45, 43, 0, true);
            Palm(0, 96, 18, 49, 46, 0);
            Palm(0, 103, 18, 44, 40, 0);
            Palm(0, 128, 24, 37, 35, 20);
            Palm(3, 156, 43, 28, 46, 48);
            Palm(6, 172, 68, 23, 51, 75);
            Palm(7, 178, 91, 18, 49, 86);
            Palm(4, 179, 108, 15, 47, 90);
            Palm(3, 179, 115, 9, 40, 90);
            Palm(3, 179, 116, 0, 0, 90);

            for (var finger = 0; finger < 4; finger++)
            {
                var y = 214f - 23f * finger;
                var length = finger == 3 ? 72f : finger == 1 ? 96f : 88f;
                var width = finger == 3 ? 10f : 11.8f;
                // Rotate each phalanx in its flexion plane. Keep bone lengths
                // fixed, with a little more resting flexion towards the pinky.
                var curl = Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(finger * .045f, .865f + finger * .045f, grip));
                var hinge = Quaternion.AngleAxis((finger - 1.5f) * 1.6f * (1f - curl), Vector3.right);
                // The shorter pinky meets the same radius earlier in its arc.
                var mcpLimit = finger == 3 ? 32f : finger == 1 ? 35f : 34f;
                var pipLimit = finger == 3 ? 30f : finger == 1 ? 35f : 33f;
                var dipLimit = finger == 3 ? 22f : finger == 1 ? 28f : 26f;
                var mcp = hinge * Quaternion.AngleAxis(Mathf.Lerp(10f + finger * 2f, mcpLimit, curl), Vector3.down);
                var pip = mcp * Quaternion.AngleAxis(Mathf.Lerp(13f + finger * 2f, pipLimit, curl), Vector3.down);
                var dip = pip * Quaternion.AngleAxis(Mathf.Lerp(7f, dipLimit, curl), Vector3.down);
                var a = new Vector3(5f, y, 101f);
                var b = a + mcp * Vector3.forward * (.45f * length);
                var c = b + pip * Vector3.forward * (.31f * length);
                Finger(a, b, c, c + dip * Vector3.forward * (.24f * length), width);
            }

            // Oppose the thumb across the near side of the cylinder.
            var oppose = Mathf.SmoothStep(0f, 1f, grip);
            var root = new Vector3(-17f, 147f, 33f);
            var baseRotation = Quaternion.AngleAxis(Mathf.Lerp(-32f, -22f, oppose), Vector3.up)
                * Quaternion.AngleAxis(-43f, Vector3.forward);
            var knuckle = root + baseRotation * Vector3.left * 34f;
            var proximal = baseRotation * Quaternion.AngleAxis(Mathf.Lerp(29f, 32f, oppose), Vector3.up)
                * Quaternion.AngleAxis(Mathf.Lerp(3f, 15f, oppose), Vector3.forward);
            var pad = knuckle + proximal * Vector3.left * 34f;
            var tip = Quaternion.AngleAxis(Mathf.Lerp(5f, 22f, oppose), Vector3.up) * proximal;
            Finger(root, knuckle, pad, pad + tip * Vector3.left * 27f, 15f);

            void Palm(float x, float y, float z, float rx, float rz, float angle, bool first = false)
            {
                Ring(new Vector3(x, y, z), Vector3.right * rx,
                    Quaternion.AngleAxis(angle, Vector3.right) * Vector3.forward * rz, first);
            }

            void Finger(Vector3 a, Vector3 b, Vector3 c, Vector3 d, float radius)
            {
                var axis = Vector3.up;
                var first = (b - a).normalized;
                var second = (c - b).normalized;
                var last = (d - c).normalized;
                Section(a, first, radius, true);
                Bend(b, first, second, radius * .94f);
                Bend(c, second, last, radius * .84f);
                var r = radius * .76f;
                Section(d, last, r);
                Section(d + last * (.7f * r), last, .71f * r);
                Section(d + last * r, last, 0f);

                // Round the hinge over a short arc, transporting the cross
                // section with its tangent so the glove pads keep their width.
                void Bend(Vector3 joint, Vector3 incoming, Vector3 outgoing, float width)
                {
                    var trim = Mathf.Min(width, (c - b).magnitude * .43f);
                    for (var i = 0; i <= 4; i++)
                    {
                        var t = i * .25f;
                        var s = 1f - t;
                        var centre = joint + trim * (outgoing * (t * t) - incoming * (s * s));
                        Section(centre, (incoming * s + outgoing * t).normalized, width * (1f + .12f * s * t));
                    }
                }

                void Section(Vector3 centre, Vector3 tangent, float width, bool start = false)
                {
                    var across = Vector3.Cross(axis, tangent).normalized;
                    axis = Vector3.Cross(tangent, across);
                    Ring(centre, axis * width, across * width, start);
                }
            }

            void Ring(Vector3 centre, Vector3 a, Vector3 b, bool first)
            {
                var start = cursor;
                for (var j = 0; j < Sides; j++)
                {
                    var p = centre + circle[j].x * a + circle[j].y * b;
                    if (left) p.x = -p.x;
                    pose[cursor++] = .001f * p;
                    if (first || indices == null) continue;
                    var k = start + j;
                    var next = start + (j + 1) % Sides;
                    if (left) (k, next) = (next, k);
                    indices.Add(k - Sides); indices.Add(k); indices.Add(next - Sides);
                    indices.Add(next - Sides); indices.Add(k); indices.Add(next);
                }
            }
        }
    }
}
