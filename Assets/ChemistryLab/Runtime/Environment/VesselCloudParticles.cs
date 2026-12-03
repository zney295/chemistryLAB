using System;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    /// <summary>Preallocated headspace puffs, composited by a single camera-facing draw.</summary>
    internal sealed class VesselCloudParticles : IDisposable
    {
        private const int GasCapacity = 9;
        private const int Capacity = 12;
        private static readonly int Centers = Shader.PropertyToID("_CloudCenters");
        private static readonly int Weights = Shader.PropertyToID("_CloudWeights");
        private static readonly int CountId = Shader.PropertyToID("_CloudCount");
        private static readonly int CloudRect = Shader.PropertyToID("_CloudRect");
        private static readonly int VesselSurface = Shader.PropertyToID("_VesselSurface");
        private static readonly int ColorId = Shader.PropertyToID("_Color");
        private static readonly Vector3 ExtractionSlot = new Vector3(0f, .14f, -.708f);

        private struct Puff
        {
            public Vector3 Position;
            public float Age, Life, Radius, Opacity, Seed;
            public bool Released;
        }

        private readonly Puff[] puffs = new Puff[Capacity];
        private readonly Vector4[] centers = new Vector4[Capacity];
        private readonly Vector4[] weights = new Vector4[Capacity];
        private readonly MaterialPropertyBlock properties = new MaterialPropertyBlock();
        private readonly MeshRenderer renderer;
        private readonly Mesh quad;
        private float gasBudget, hazeBudget;
        private int gasCursor, hazeCursor, sequence;
        public int Count { get; private set; }

        public VesselCloudParticles(Transform root, string objectName = "GasPlume")
        {
            var child = new GameObject(objectName);
            child.transform.SetParent(root, false);
            quad = new Mesh
            {
                name = "Single vessel headspace and plume draw",
                vertices = new[] { new Vector3(-1, -1), new Vector3(-1, 1), new Vector3(1, 1), new Vector3(1, -1) },
                triangles = new[] { 0, 1, 2, 0, 2, 3 },
                bounds = new Bounds(Vector3.up * .2f, new Vector3(.94f, .70f, 1.62f))
            };
            child.AddComponent<MeshFilter>().sharedMesh = quad;
            renderer = child.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = Resources.Load<Material>("Art/GasPlume");
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;
            renderer.enabled = false;
        }

        public void Clear()
        {
            Array.Clear(puffs, 0, puffs.Length);
            gasBudget = hazeBudget = 0f;
            gasCursor = hazeCursor = sequence = Count = 0;
            renderer.enabled = false;
        }

        public void SeedDebris(bool reduced)
        {
            Clear();
            var count = reduced ? 4 : 8;
            for (var i = 0; i < count; i++)
            {
                var seed = i * 2.3999632f;
                var puff = Spawn(.027f + i * .012f, reduced ? .24f : .65f, false);
                puff.Position.x = Mathf.Cos(seed) * .038f;
                puff.Position.z = Mathf.Sin(seed) * .038f;
                puff.Position.y += Mathf.Abs(Mathf.Sin(seed)) * .065f;
                puff.Radius *= 2.8f;
                puff.Released = true;
                puff.Seed = seed;
                puffs[i] = puff;
            }
        }

        public void Tick(GasVisualState gas, float thermal, float surface,
            float activity, float elapsed, float dt, bool reduced, bool extraction)
        {
            if (dt <= 0f) return;
            var motion = reduced ? .38f : 1f;
            // Arriving steam is a separate and deliberately faint white channel.
            gasBudget += gas.GasVisiblePlume ? activity * 5.0f * motion * dt : 0f;
            hazeBudget += thermal * 6.0f * motion * dt;
            while (gasBudget >= 1f)
            {
                gasBudget -= 1f;
                var aerosol = gas.Plume.Appearance == AirborneAppearance.SolidAerosol;
                var fromMouth = aerosol || gas.HasBubbles && elapsed > 1.18f && gasCursor % 3 == 2;
                var height = fromMouth ? VesselContentsGeometry.Mouth + .004f : surface + .012f;
                puffs[gasCursor] = Spawn(height, gas.Plume.Visibility, false);
                gasCursor = (gasCursor + 1) % GasCapacity;
            }
            while (hazeBudget >= 1f)
            {
                hazeBudget -= 1f;
                puffs[GasCapacity + hazeCursor] = Spawn(VesselContentsGeometry.Mouth + .008f, thermal * .15f, true);
                hazeCursor = (hazeCursor + 1) % (Capacity - GasCapacity);
            }

            var minimum = Vector3.one;
            var maximum = -Vector3.one;
            var heavy = Mathf.InverseLerp(1f, 2.7f, gas.Plume.RelativeDensity);
            Count = 0;
            for (var i = 0; i < puffs.Length; i++)
            {
                ref var puff = ref puffs[i];
                if (puff.Life <= 0f) continue;
                var haze = i >= GasCapacity;
                puff.Age += dt * motion;
                if (puff.Age >= puff.Life)
                {
                    puff.Life = 0f;
                    continue;
                }
                puff.Released |= puff.Position.y >= VesselContentsGeometry.Mouth;
                var inside = !puff.Released;
                var rise = haze ? .043f : inside ? Mathf.Lerp(.102f, .059f, heavy) : Mathf.Lerp(.044f, -.010f, heavy);
                var flow = new Vector3(Mathf.Sin(puff.Seed + puff.Age * 2.4f) * .015f, rise, -.005f);
                if (!inside && extraction)
                    flow = Vector3.Lerp(flow, (ExtractionSlot - puff.Position).normalized * .29f, haze ? .53f : .84f);
                puff.Position += flow * (dt * motion);
                var radius = puff.Radius + puff.Age * (inside ? .011f : .021f);
                if (inside)
                {
                    var wall = VesselContentsGeometry.RadiusAt(puff.Position.y);
                    radius = Mathf.Min(radius, wall * .79f);
                    var radial = new Vector2(puff.Position.x, puff.Position.z);
                    radial = Vector2.ClampMagnitude(radial, Mathf.Max(.001f, wall - radius - .0005f));
                    puff.Position.x = radial.x;
                    puff.Position.z = radial.y;
                }
                var lifetime = puff.Age / puff.Life;
                var fade = Mathf.SmoothStep(0f, 1f, lifetime * 9f)
                    * (1f - Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(.48f, 1f, lifetime)));
                var intensity = fade * puff.Opacity * (reduced ? .53f : 1f);
                if (intensity <= .001f) continue;
                var padding = Vector3.one * (radius + .002f);
                minimum = Vector3.Min(minimum, puff.Position - padding);
                maximum = Vector3.Max(maximum, puff.Position + padding);
                centers[Count] = new Vector4(puff.Position.x, puff.Position.y, puff.Position.z, radius);
                weights[Count] = new Vector4(intensity, haze ? 1f : 0f, puff.Seed, 0f);
                Count++;
            }

            renderer.enabled = Count > 0;
            if (Count == 0) return;
            var center = (maximum + minimum) * .5f;
            var extent = (maximum - minimum).magnitude * .63f;
            properties.SetVector(CloudRect, new Vector4(center.x, center.y, center.z, extent));
            properties.SetVectorArray(Centers, centers);
            properties.SetVectorArray(Weights, weights);
            properties.SetFloat(CountId, Count);
            properties.SetFloat(VesselSurface, surface);
            properties.SetColor(ColorId, gas.Plume.Color);
            renderer.SetPropertyBlock(properties);
        }

        private Puff Spawn(float height, float opacity, bool haze)
        {
            var seed = ++sequence * 2.3999632f;
            var radial = haze ? .008f : height >= VesselContentsGeometry.Mouth ? .007f : .010f;
            return new Puff
            {
                Position = new Vector3(Mathf.Cos(seed) * radial, height, Mathf.Sin(seed) * radial),
                Radius = haze ? .019f : .012f + Mathf.Abs(Mathf.Sin(seed * .37f)) * .010f,
                Opacity = opacity,
                Life = haze ? 1.7f : 3.5f + Mathf.Sin(seed) * .54f,
                Seed = seed,
                Released = height >= VesselContentsGeometry.Mouth
            };
        }

        public void Dispose() => Object.Destroy(quad);
    }
}
