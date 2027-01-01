using System;
using UnityEngine;
using UnityEngine.Rendering;

namespace ChemistryLab.Desktop
{
    // One local dynamic mesh per outlet, including all grains or splash droplets.
    // The leading and trailing edges follow the same ballistic path as the stream.
    internal sealed class LabFlowVisual : IDisposable
    {
        private const int Sides = 12, Rings = 22, Drops = 112;
        private const float Gravity = 9.81f;
        private readonly Vector3[] vertices = new Vector3[Rings * Sides + Drops * 60];
        private readonly int[] indices = new int[(Rings - 1) * Sides * 6 + Drops * 60];
        private readonly Vector3[] shape = new Vector3[12];
        private readonly Mesh mesh;
        private readonly MeshRenderer renderer;
        private readonly Vector3 origin;
        private readonly bool faucet;
        private int count, triangles;
        private float speed, travelTime, duration, radius;
        private bool grains;
        private float viscosity;
        private ChemicalModelKind kind;
        public float TravelTime => travelTime;

        public LabFlowVisual(Transform parent, Vector3 source, bool faucet)
        {
            this.faucet = faucet;
            origin = source;
            var root = new GameObject(faucet ? "Tap water" : "Measured flow", typeof(MeshFilter), typeof(MeshRenderer));
            root.transform.SetParent(parent, false);
            mesh = new Mesh { name = root.name };
            mesh.MarkDynamic();
            root.GetComponent<MeshFilter>().sharedMesh = mesh;
            renderer = root.GetComponent<MeshRenderer>();
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;
            renderer.enabled = false;
        }

        internal void SetProperties(float thickness, ChemicalModelKind model)
        {
            viscosity = Mathf.Clamp01(thickness);
            kind = model;
        }

        public void Begin(Material material, bool dry, float surface, float seconds)
        {
            renderer.sharedMaterial = material;
            grains = dry;
            duration = seconds;
            radius = faucet ? .011f : dry ? .0034f : .0042f;
            speed = faucet ? .76f : .35f - .09f * viscosity;
            var height = Mathf.Max(.01f, origin.y - surface);
            travelTime = (Mathf.Sqrt(speed * speed + 2f * Gravity * height) - speed) / Gravity;
        }

        public void Hide() => renderer.enabled = false;
        public void Dispose() => UnityEngine.Object.Destroy(mesh);

        private Vector3 Path(float age)
        {
            var p = origin;
            p.y -= age * (speed + .5f * Gravity * age);
            if (!faucet) p.x *= 1f - age / travelTime;
            return p;
        }

        public bool Show(float time)
        {
            count = triangles = 0;
            if (time >= 0f && time <= duration + travelTime + .24f)
            {
                if (grains) Scatter(time);
                else
                {
                    var first = Mathf.Max(0f, time - duration);
                    var last = Mathf.Min(time, travelTime);
                    if (last > first) Stream(time, first, last);
                    if (time >= travelTime) Splash(time - travelTime);
                }
            }
            renderer.enabled = count > 0;
            if (count == 0) return false;
            mesh.Clear();
            mesh.SetVertices(vertices, 0, count);
            mesh.SetTriangles(indices, 0, triangles, 0);
            mesh.RecalculateNormals();
            return true;
        }

        private void Scatter(float time)
        {
            var powder = kind == ChemicalModelKind.Powder;
            var amount = powder ? Drops : kind == ChemicalModelKind.Metal ? 36 : 72;
            for (var i = 0; i < amount; i++)
            {
                var age = time - duration * i / (amount - 1);
                if (age < 0f) break;
                var seed = Mathf.Sin(i * 17.53f);
                var flight = travelTime * (1f + .036f * (1f - Mathf.Cos(i * 8.3f)));
                var after = age - flight;
                var hop = .054f + .012f * seed;
                if (after > 1.5f * hop) continue;
                var fraction = Mathf.Min(1f, age / flight);
                var p = Path(fraction * travelTime);
                var r = radius * (powder ? .44f : .85f) * (1f + .32f * seed);
                var spread = (.0048f + .0024f * Mathf.Sin(3.7f * i)) * fraction;
                if (after >= 0f)
                {
                    var second = after > hop;
                    var t = second ? after - hop : after;
                    p.y += .5f * Gravity * t * ((second ? .5f : 1f) * hop - t);
                    spread += .054f * after;
                    r *= 1f - Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(hop, 1.5f * hop, after));
                }
                p += Direction(i * 2.4f) * spread;
                p.y += r * fraction;
                var spin = Quaternion.Euler(i * 47f + age * (510f + 190f * seed), i * 17f, age * 680f);
                Particle(p, r, 1f + .42f * seed, spin);
            }
        }

        private static Vector3 Direction(float angle) => new Vector3(Mathf.Cos(angle), 0f, Mathf.Sin(angle));

        private void Splash(float contact)
        {
            var centre = Path(travelTime);
            var spokes = faucet ? 22 : 12;
            // A tight, short-lived crown, a wider skirt and fine spray.
            for (var ring = 0; ring < 3; ring++)
            for (var i = 0; i < spokes; i++)
            {
                var seed = Mathf.Sin(i * 13f + ring * 4f);
                var launch = (faucet ? .85f : .38f) * (1f + .16f * seed - .11f * ring)
                    * (1f - .32f * viscosity);
                var cycle = faucet ? .21f : .104f;
                var phase = cycle * (ring == 0 ? .065f * (seed + 1f) : (float)i / spokes);
                var age = Mathf.Repeat(contact - phase, cycle);
                if (age > contact || contact - age > duration || age * Gravity >= 2f * launch) continue;
                var angle = i * (2f * Mathf.PI / spokes) + ring * 2.4f + .32f * (contact - age);
                var radial = (faucet ? .32f : .076f) * (1f + .57f * ring + .2f * seed);
                var p = centre + Direction(angle) * (radius * .58f + radial * age);
                p.y += age * (launch - .5f * Gravity * age);
                var r = radius * (.29f - .074f * ring) * (1f + .21f * seed);
                Particle(p, r, 1f + Mathf.Abs(launch - Gravity * age) * 1.7f, Quaternion.identity);
            }
        }

        private void Stream(float time, float first, float last)
        {
            var horizontal = faucet ? 0f : -origin.x / travelTime;
            var initial = Mathf.Sqrt(speed * speed + horizontal * horizontal);
            for (var i = 0; i < Rings; i++)
            {
                var age = Mathf.Lerp(first, last, (float)i / (Rings - 1));
                var centre = Path(age);
                var down = speed + Gravity * age;
                var velocity = Mathf.Sqrt(down * down + horizontal * horizontal);
                var across = new Vector3(down, horizontal, 0f) / velocity;
                // A*v is constant along a parcel's trajectory. Advect the
                // surface ripples with emission time, anchored at the lip.
                var emitted = time - age;
                var phase = emitted * (faucet ? 113f : 72f - 25f * viscosity);
                var ripple = (faucet ? .17f : .078f - .047f * viscosity) * age / travelTime;
                var width = radius * Mathf.Sqrt(initial / velocity) * (1f + ripple * Mathf.Sin(phase));
                width *= .24f + .76f * Mathf.SmoothStep(0f, 1f, Mathf.Min(emitted, duration - emitted) / .043f);
                centre += Direction(phase) * (radius * ripple);
                for (var j = 0; j < Sides; j++)
                {
                    var angle = j * (2f * Mathf.PI / Sides);
                    var k = count;
                    var normal = across * Mathf.Cos(angle) + Vector3.forward * Mathf.Sin(angle);
                    vertices[count++] = centre + normal * (width * (1f + ripple * Mathf.Cos(3f * angle + phase)));
                    if (i == 0) continue;
                    var next = j == Sides - 1 ? k - Sides + 1 : k + 1;
                    Triangle(k - Sides, next - Sides, k);
                    Triangle(k, next - Sides, next);
                }
            }
            if (!faucet) return;
            // Append beads only after the contiguous stream rings.
            for (var i = 2; i < Rings; i += 2)
            {
                var age = Mathf.Lerp(first, last, (float)i / (Rings - 1));
                var angle = (time - age) * 76f;
                var width = radius * Mathf.Sqrt(speed / (speed + Gravity * age));
                Particle(Path(age) + Direction(angle) * width, .0014f, 1.65f, Quaternion.identity);
            }
        }

        // Staggered pentagonal rings. Split the grain faces for flat crystal
        // highlights, while droplets share vertices for smooth normals.
        private void Particle(Vector3 p, float r, float stretch, Quaternion rotation)
        {
            shape[0] = p + rotation * Vector3.up * (r * stretch);
            shape[1] = p - rotation * Vector3.up * (r * stretch);
            for (var i = 0; i < 10; i++)
            {
                var a = i * (Mathf.PI * .4f) + (i < 5 ? 0f : Mathf.PI * .2f);
                var w = grains ? .85f + .16f * Mathf.Sin(i * 7f) : .87f;
                var local = Direction(a) * w + Vector3.up * ((i < 5 ? .43f : -.43f) * stretch);
                shape[i + 2] = p + rotation * local * r;
            }
            var start = count;
            if (!grains)
            {
                for (var i = 0; i < shape.Length; i++) vertices[count++] = shape[i];
            }
            for (var i = 0; i < 5; i++)
            {
                var a = 2 + i;
                var b = 2 + (i + 1) % 5;
                Face(start, 0, b, a);
                Face(start, 1, a + 5, b + 5);
                Face(start, a, b, a + 5);
                Face(start, a + 5, b, b + 5);
            }
        }

        private void Face(int start, int a, int b, int c)
        {
            if (!grains) Triangle(start + a, start + b, start + c);
            else
            {
                Triangle(count, count + 1, count + 2);
                vertices[count++] = shape[a];
                vertices[count++] = shape[b];
                vertices[count++] = shape[c];
            }
        }

        private void Triangle(int a, int b, int c)
        {
            indices[triangles++] = a;
            indices[triangles++] = b;
            indices[triangles++] = c;
        }
    }
}
