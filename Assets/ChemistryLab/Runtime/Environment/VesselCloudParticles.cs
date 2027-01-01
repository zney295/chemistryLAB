using System;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    /// <summary>Preallocated headspace puffs, composited by a single camera-facing draw.</summary>
    internal sealed class VesselCloudParticles : IDisposable
    {
        private const int GasCapacity = 16;
        private const int Capacity = 20;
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
        }

        private readonly Puff[] puffs = new Puff[Capacity];
        private readonly Vector4[] centers = new Vector4[Capacity];
        private readonly Vector4[] weights = new Vector4[Capacity];
        private readonly MaterialPropertyBlock properties = new MaterialPropertyBlock();
        private readonly MeshRenderer renderer;
        private readonly Mesh quad;
        private static readonly int VisualTime = Shader.PropertyToID("_VisualTime");
        private float gasLevel, hazeLevel, bend, clock;
        private int sequence;
        private bool debris;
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
            gasLevel = hazeLevel = bend = clock = 0f;
            sequence = Count = 0;
            debris = false;
            renderer.enabled = false;
        }

        public void SeedDebris(bool reduced)
        {
            Clear();
            debris = true;
            var budgetScale = Mathf.Max(0.30f, LabGraphicsSettings.ParticleBudgetScale);
            var baseCount = reduced ? 4 : 10;
            var count = Mathf.Max(reduced ? 2 : 3, Mathf.RoundToInt(baseCount * budgetScale));
            for (var i = 0; i < count; i++)
            {
                var seed = i * 2.3999632f;
                var puff = new Puff
                {
                    Position = new Vector3(Mathf.Cos(seed)*.038f, .024f + .011f*i, Mathf.Sin(seed)*.038f),
                    Radius = .033f + .005f*(i%4), Life = 1.6f + .19f*(i%5),
                    Opacity = reduced ? .19f : .46f, Seed = seed
                };
                puffs[i] = puff;
            }
        }

        public void Tick(GasVisualState gas, float thermal, float surface,
            float activity, float elapsed, float dt, bool reduced, bool extraction)
        {
            if (dt <= 0f) return;
            // Advect a continuous column, sampled by overlapping kernels. Vary the
            // centreline rather than respawning independent spheres in the neck.
            clock += reduced ? 0f : dt;
            bend = Mathf.MoveTowards(bend, extraction ? 1f : 0f, dt * 1.65f);
            var target = gas.GasVisiblePlume ? activity * gas.Plume.Visibility : 0f;
            gasLevel = Mathf.MoveTowards(gasLevel, target, dt * (target > gasLevel ? 2.5f : .32f));
            hazeLevel = Mathf.MoveTowards(hazeLevel, thermal, dt * .6f);
            var reach = Mathf.Clamp01(elapsed / (reduced ? 1f : 2.15f));
            if (!debris && gasLevel <= .001f && hazeLevel <= .001f)
            {
                renderer.enabled = false;
                Count = 0;
                return;
            }

            var minimum = Vector3.one;
            var maximum = -Vector3.one;
            var heavy = Mathf.InverseLerp(1f, 2.7f, gas.Plume.RelativeDensity);
            Count = 0;
            var steamOnly = gasLevel <= .001f;
            var budgetScale = Mathf.Max(0.30f, LabGraphicsSettings.ParticleBudgetScale);
            var activeSteamCount = Mathf.Max(6, Mathf.RoundToInt(Capacity * budgetScale));
            var activeGasCount = Mathf.Max(5, Mathf.RoundToInt(GasCapacity * budgetScale));
            var activeHazeCount = Mathf.Max(2, Mathf.RoundToInt((Capacity - GasCapacity) * budgetScale));
            var loopCount = debris ? puffs.Length : (steamOnly ? activeSteamCount : activeGasCount + activeHazeCount);
            for (var idx = 0; idx < loopCount; idx++)
            {
                var i = idx;
                var haze = false;
                if (!debris && !steamOnly)
                {
                    haze = idx >= activeGasCount;
                    i = haze ? GasCapacity + (idx - activeGasCount) : idx;
                }
                ref var puff = ref puffs[i];
                if (!debris) haze |= steamOnly;
                float radius, intensity;
                if (debris)
                {
                    if (puff.Life <= 0f) continue;
                    puff.Age += dt;
                    var life = Mathf.Clamp01(puff.Age / puff.Life);
                    puff.Position.y = Mathf.Max(.004f, puff.Position.y - dt*(.023f + .08f*life));
                    if (!reduced) puff.Position += new Vector3(Mathf.Cos(puff.Seed), 0f,
                        Mathf.Sin(puff.Seed)-bend) * (dt*.058f*(1f-life));
                    radius = puff.Radius*(1f+.65f*life);
                    intensity = puff.Opacity*(1f-life)*(1f-life);
                }
                else
                {
                    var u = steamOnly
                        ? (idx + .5f) / activeSteamCount
                        : (haze ? (idx - activeGasCount + .5f) / activeHazeCount : (idx + .5f) / activeGasCount);
                    var mouth = VesselContentsGeometry.Mouth;
                    var insideHeight = mouth - surface;
                    var length = insideHeight + Mathf.Lerp(.116f,.245f,bend);
                    var distance = u * length;
                    var outside = Mathf.Max(0f, distance-insideHeight);
                    var phase = distance*37f - clock*(1.6f-.55f*heavy);
                    var curl = reduced ? 0f : .002f + outside*.096f;
                    var y = surface + distance;
                    var z = 0f;
                    if (outside > 0f)
                    {
                        var lift = outside*(1f-heavy*.48f);
                        var suction = bend * Mathf.SmoothStep(0f,1f,outside/.085f);
                        y = mouth + Mathf.Lerp(lift,.046f + outside*(ExtractionSlot.y-mouth),suction);
                        z = suction*outside*Mathf.Sign(ExtractionSlot.z);
                    }
                    puff.Position = new Vector3(curl*Mathf.Sin(phase), y, z+curl*.64f*Mathf.Cos(phase*.83f));
                    radius = outside <= 0f ? VesselContentsGeometry.RadiusAt(y)*1.06f
                        : .016f + .050f*Mathf.SmoothStep(0f,1f,outside/.145f);
                    intensity = (haze ? hazeLevel*(steamOnly ? .58f : .35f) : gasLevel*.86f)
                        * Mathf.SmoothStep(0f,1f,(reach-u+.06f)*7f) * (1f-Mathf.Pow(u,4f));
                    if (reduced) intensity *= .51f;
                }
                if (intensity <= .001f) continue;
                var padding = new Vector3(radius, radius*1.65f,
                    radius*1.18f + Mathf.Min(.027f, Mathf.Abs(puff.Position.z)*.65f));
                minimum = Vector3.Min(minimum, puff.Position - padding);
                maximum = Vector3.Max(maximum, puff.Position + padding);
                centers[Count] = new Vector4(puff.Position.x, puff.Position.y, puff.Position.z, radius);
                weights[Count] = new Vector4(intensity, haze ? 1f : 0f, 0f, 0f);
                Count++;
            }

            renderer.enabled = Count > 0;
            if (Count == 0) return;
            var center = (maximum + minimum) * .5f;
            var extent = (maximum - minimum).magnitude * .54f;
            properties.SetVector(CloudRect, new Vector4(center.x, center.y, center.z, extent));
            properties.SetVectorArray(Centers, centers);
            properties.SetVectorArray(Weights, weights);
            properties.SetFloat(CountId, Count);
            properties.SetFloat(VisualTime, reduced ? 0f : clock);
            properties.SetFloat(VesselSurface, surface);
            properties.SetColor(ColorId, gas.Plume.Color);
            renderer.SetPropertyBlock(properties);
        }

        public void Dispose() => Object.Destroy(quad);
    }
}
