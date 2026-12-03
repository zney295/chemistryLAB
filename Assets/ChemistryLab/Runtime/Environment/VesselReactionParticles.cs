using System;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    internal readonly struct BubbleSource
    {
        public readonly Vector3 Position;
        public readonly float Width;

        public BubbleSource(Vector3 position, float width)
        {
            Position = position;
            Width = width;
        }
    }

    /// <summary>Manually feeds preallocated local particle systems from vessel geometry.</summary>
    internal sealed class VesselReactionParticles : IDisposable
    {
        private const int BubbleCapacity = 112;
        private const int FizzCapacity = 36;
        private const int GrainCapacity = 88;
        private readonly ParticleSystem.Particle[] buffer = new ParticleSystem.Particle[BubbleCapacity];
        private readonly VesselContentsGeometry geometry;
        private readonly Material bubbleMaterial;
        private readonly Texture2D bubbleMask;
        private readonly Material[] grainMaterials = new Material[4];
        private readonly Texture2D[] grainMasks = new Texture2D[4];
        private readonly ParticleSystem[] grains = new ParticleSystem[4];
        private readonly ParticleSystem bubbles, fizz;
        private readonly VesselCloudParticles clouds;
        private readonly float[] grainBudget = new float[VesselReactionVisual.SedimentCapacity];
        private float bubbleBudget;
        private uint randomState = 7159;

        public int BubbleCount => bubbles.particleCount;
        public int GrainCount
        {
            get
            {
                var count = 0;
                foreach (var system in grains) count += system.particleCount;
                return count;
            }
        }
        public int CloudCount => clouds.Count;

        public VesselReactionParticles(Transform root, VesselContentsGeometry geometry)
        {
            this.geometry = geometry;
            bubbleMask = CreateMask(PrecipitateMorphology.None);
            bubbleMaterial = new Material(Resources.Load<Material>("Art/ReactionParticle")) { mainTexture = bubbleMask };
            bubbles = CreateSystem(root, "NucleationBubbles", BubbleCapacity, bubbleMaterial);
            fizz = CreateSystem(root, "MeniscusFizz", FizzCapacity, bubbleMaterial, ParticleSystemRenderMode.HorizontalBillboard);
            var plume = new GameObject("PrecipitatePlume").transform;
            plume.SetParent(root, false);
            for (var i = 0; i < grains.Length; i++)
            {
                var form = (PrecipitateMorphology)(i + 1);
                grainMasks[i] = CreateMask(form);
                grainMaterials[i] = new Material(bubbleMaterial) { mainTexture = grainMasks[i] };
                grains[i] = CreateSystem(plume, form.ToString(), GrainCapacity, grainMaterials[i]);
            }
            clouds = new VesselCloudParticles(root);
        }

        public void Clear()
        {
            bubbles.Stop(false, ParticleSystemStopBehavior.StopEmittingAndClear);
            fizz.Stop(false, ParticleSystemStopBehavior.StopEmittingAndClear);
            foreach (var system in grains) system.Stop(false, ParticleSystemStopBehavior.StopEmittingAndClear);
            clouds.Clear();
            bubbleBudget = 0f;
            Array.Clear(grainBudget, 0, grainBudget.Length);
            randomState = 7159;
        }

        public void SetPaused(bool paused)
        {
            SetPaused(bubbles, paused);
            SetPaused(fizz, paused);
            foreach (var system in grains) SetPaused(system, paused);
        }

        private static void SetPaused(ParticleSystem system, bool paused)
        {
            if (paused && system.isPlaying) system.Pause(false);
            else if (!paused && system.isPaused) system.Play(false);
        }

        public void Tick(ReactionVisualProfile profile, BubbleSource[] sources, int sourceCount,
            float[] suspension, float activity, float warmth, float elapsed, float dt, bool reduced, bool extraction)
        {
            if (dt <= 0f) return;
            var motion = reduced ? .35f : 1f;
            SetSpeed(bubbles, motion);
            SetSpeed(fizz, motion);
            foreach (var system in grains) SetSpeed(system, motion);
            var gas = profile.Gas;
            var surface = geometry.Surface;
            bubbleBudget = Mathf.Min(8f, bubbleBudget + gas.BubbleRate * activity * dt * motion);
            while (bubbleBudget >= 1f && bubbles.particleCount < BubbleCapacity)
            {
                bubbleBudget -= 1f;
                EmitBubble(gas, surface, sources, sourceCount);
            }
            AdvanceBubbles(gas.RiseSpeed, surface, reduced);

            for (var i = 0; i < profile.Precipitates.Count && i < grainBudget.Length; i++)
            {
                var deposit = profile.Precipitates[i];
                var system = grains[(int)deposit.Morphology - 1];
                grainBudget[i] = Mathf.Min(5f, grainBudget[i] + suspension[i] * dt * motion * 76f);
                while (grainBudget[i] >= 1f && system.particleCount < GrainCapacity)
                {
                    grainBudget[i] -= 1f;
                    EmitGrain(system, deposit, surface, elapsed);
                }
            }
            foreach (var system in grains) ContainGrains(system, surface);
            clouds.Tick(gas, profile.Thermal.Haze * warmth, surface, activity, elapsed, dt, reduced, extraction);
        }

        private void EmitBubble(GasVisualState gas, float surface, BubbleSource[] sources, int sourceCount)
        {
            var diameter = Mathf.Min(gas.BubbleDiameter * Mathf.Lerp(.58f, 1.44f, Random()),
                (surface - VesselContentsGeometry.Bottom) * .65f);
            var radius = diameter * .5f;
            Vector3 position;
            var attached = gas.SurfaceNucleation && sourceCount > 0;
            if (attached)
            {
                var source = sources[Mathf.Min(sourceCount - 1, (int)(Random() * sourceCount))];
                position = source.Position + new Vector3((Random() - .5f) * source.Width, radius * .74f, 0f);
            }
            else
            {
                if (gas.SurfaceNucleation) return;
                position = Disc(Random() * .034f, VesselContentsGeometry.Bottom + radius + .001f);
            }
            position.y = Mathf.Clamp(position.y, VesselContentsGeometry.Bottom + radius, surface - radius);
            position = ContainRadially(position, radius * 1.08f);
            var life = Mathf.Clamp((surface - position.y) / Mathf.Max(.008f, gas.RiseSpeed) * 1.7f + .50f, .65f, 5f);
            Emit(bubbles, position, Vector3.zero, diameter, life, new Color(.82f, .93f, 1f), attached);
        }

        private void AdvanceBubbles(float riseSpeed, float surface, bool reduced)
        {
            var count = bubbles.GetParticles(buffer);
            for (var i = 0; i < count; i++)
            {
                var particle = buffer[i];
                var age = particle.startLifetime - particle.remainingLifetime;
                var radius = particle.startSize * .5f;
                var point = particle.position;
                if (point.y + radius >= surface)
                {
                    if (fizz.particleCount < FizzCapacity)
                    {
                        point.y = surface + .0011f;
                        var fizzDiameter = particle.startSize * (reduced ? 1.1f : 1.55f);
                        var position = ContainRadially(point, fizzDiameter * .57f);
                        Emit(fizz, position, Vector3.zero, fizzDiameter, reduced ? .10f : .15f, new Color(.89f, .96f, 1f));
                    }
                    particle.remainingLifetime = -1f;
                }
                else
                {
                    var attached = (particle.randomSeed & 1u) != 0;
                    if (age > (attached ? .16f : .036f))
                    {
                        var wobble = Mathf.Sin(age * 12f + particle.randomSeed % 19u) * .004f;
                        var variation = .78f + (particle.randomSeed % 29u) / 52f;
                        particle.velocity = new Vector3(reduced ? 0f : wobble, riseSpeed * variation,
                            reduced ? 0f : wobble * .49f);
                    }
                    particle.position = ContainRadially(point, radius * 1.04f);
                }
                buffer[i] = particle;
            }
            if (count > 0) bubbles.SetParticles(buffer, count);
        }

        private void EmitGrain(ParticleSystem system, PrecipitateVisualState precipitate, float surface, float elapsed)
        {
            var powder = precipitate.Morphology == PrecipitateMorphology.FinePowder;
            var crystal = precipitate.Morphology == PrecipitateMorphology.CrystallineSparkle;
            var diameter = Random() * (powder ? .0012f : .0029f) + .00095f;
            diameter = Mathf.Min(diameter, (surface - VesselContentsGeometry.Bottom) * .40f);
            var height = Mathf.Lerp(VesselContentsGeometry.Bottom, surface,
                Mathf.Lerp(.52f, .98f, Random()));
            var position = Disc(Mathf.Sqrt(Random()) * .88f * VesselContentsGeometry.RadiusAt(height), height);
            position = ContainRadially(position, diameter);
            var velocity = Disc(.0045f * Random(), -precipitate.SettlingSpeed * Mathf.Lerp(.65f, 1.35f, Random()));
            var color = Color.Lerp(precipitate.Color, Color.white, crystal ? Random() * .53f : Random() * .18f);
            if (precipitate.Compound.SurfaceOxidation > 0f)
            {
                var nearSurface = Mathf.InverseLerp(surface - .013f, surface, height);
                var oxidation = nearSurface * precipitate.Compound.SurfaceOxidation * Mathf.InverseLerp(1.5f, 12f, elapsed);
                color = Color.Lerp(color, precipitate.Compound.SurfaceOxidationColor, oxidation);
            }
            Emit(system, position, velocity, diameter, Mathf.Clamp((height - VesselContentsGeometry.Bottom)
                / -velocity.y * 1.2f, .13f, 12f), color);
        }

        private void ContainGrains(ParticleSystem system, float surface)
        {
            if (system.particleCount == 0) return;
            var count = system.GetParticles(buffer);
            for (var i = 0; i < count; i++)
            {
                var particle = buffer[i];
                var radius = particle.startSize * .5f;
                if (particle.position.y < VesselContentsGeometry.Bottom + radius)
                    particle.remainingLifetime = -1f;
                var point = particle.position;
                point.y = Mathf.Min(point.y, surface - radius);
                particle.position = ContainRadially(point, radius);
                buffer[i] = particle;
            }
            if (count > 0) system.SetParticles(buffer, count);
        }

        private void Emit(ParticleSystem system, Vector3 position, Vector3 velocity, float diameter,
            float life, Color color, bool attached = false)
        {
            if (!system.isPlaying) system.Play(false);
            var randomSeed = (Next() & 0x7ffffffeu) | (attached ? 1u : 0u);
            var emit = new ParticleSystem.EmitParams
            {
                position = position, velocity = velocity, startSize = diameter, startLifetime = life,
                startColor = color, randomSeed = Math.Max(attached ? 1u : 2u, randomSeed),
                rotation = Random() * 360f
            };
            system.Emit(emit, 1);
        }

        private Vector3 Disc(float radius, float height)
        {
            var angle = Random() * (2f * Mathf.PI);
            return new Vector3(Mathf.Cos(angle) * radius, height, Mathf.Sin(angle) * radius);
        }

        private static Vector3 ContainRadially(Vector3 point, float padding)
        {
            var radius = Mathf.Max(.0005f, VesselContentsGeometry.RadiusAt(point.y) - padding - .0011f);
            var square = point.x * point.x + point.z * point.z;
            var scale = square > radius * radius ? radius / Mathf.Sqrt(square) : 1f;
            return new Vector3(point.x * scale, point.y, point.z * scale);
        }

        private uint Next()
        {
            randomState = unchecked(randomState * 1664525u + 1013904223u);
            return randomState;
        }

        private float Random() => (Next() >> 8) * (1f / 16777216f);

        private static ParticleSystem CreateSystem(Transform root, string name, int capacity, Material material,
            ParticleSystemRenderMode mode = ParticleSystemRenderMode.Billboard)
        {
            var item = new GameObject(name);
            item.transform.SetParent(root, false);
            var system = item.AddComponent<ParticleSystem>();
            system.Stop(false, ParticleSystemStopBehavior.StopEmittingAndClear);
            system.useAutoRandomSeed = false;
            system.randomSeed = 4127;
            var main = system.main;
            main.loop = true;
            main.playOnAwake = false;
            main.useUnscaledTime = false;
            main.simulationSpace = ParticleSystemSimulationSpace.Local;
            main.cullingMode = ParticleSystemCullingMode.AlwaysSimulate;
            main.maxParticles = capacity;
            var emission = system.emission;
            emission.enabled = false;
            var shape = system.shape;
            shape.enabled = false;
            var renderer = item.GetComponent<ParticleSystemRenderer>();
            renderer.sharedMaterial = material;
            renderer.renderMode = mode;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;
            return system;
        }

        private static void SetSpeed(ParticleSystem system, float speed)
        {
            var main = system.main;
            if (!Mathf.Approximately(main.simulationSpeed, speed)) main.simulationSpeed = speed;
        }

        private static Texture2D CreateMask(PrecipitateMorphology form)
        {
            const int size = 64;
            var bubble = form == PrecipitateMorphology.None;
            var pixels = new Color32[size * size];
            for (var y = 0; y < size; y++)
                for (var x = 0; x < size; x++)
                {
                    var point = new Vector2((x + .5f) * 2f / size - 1f, (y + .5f) * 2f / size - 1f);
                    var distance = point.magnitude;
                    var arc = Mathf.Exp(-Mathf.Pow((distance - .73f) / .14f, 2f));
                    var reflection = Mathf.Exp(-(point - new Vector2(-.30f, .43f)).sqrMagnitude * 30f);
                    var alpha = bubble ? Mathf.Max(arc * (.52f + .48f * Mathf.Abs(point.y)), reflection) : GrainMask(point, distance, form);
                    var shade = bubble ? Mathf.Clamp01(.56f + .62f * (reflection + point.y * .7f))
                        : Mathf.Clamp01(.73f + point.y * .32f + point.x * .17f + (form == PrecipitateMorphology.CrystallineSparkle
                            ? Mathf.Exp(-Mathf.Abs(point.x + point.y * .62f) * 9f) * .29f : .10f * reflection));
                    var rgb = (byte)(shade * 255f);
                    pixels[y * size + x] = new Color32(rgb, rgb, rgb, (byte)(alpha * 255f));
                }
            var texture = new Texture2D(size, size, TextureFormat.RGBA32, false, true)
            {
                name = bubble ? "Bubble rim and highlight" : form + " precipitate grain",
                wrapMode = TextureWrapMode.Clamp,
                filterMode = FilterMode.Bilinear
            };
            texture.SetPixels32(pixels);
            texture.Apply(false, true);
            return texture;
        }

        private static float GrainMask(Vector2 point, float distance, PrecipitateMorphology form)
        {
            switch (form)
            {
                case PrecipitateMorphology.Gelatinous:
                    var edge = distance + Mathf.Sin(point.x * 7f + point.y * 4f) * .10f;
                    return Mathf.Clamp01((.91f - edge) * 2.1f);
                case PrecipitateMorphology.Flocculent:
                    var tuft = Mathf.Min((point - new Vector2(-.27f, -.1f)).magnitude,
                        Mathf.Min((point - new Vector2(.24f, -.23f)).magnitude, (point - new Vector2(.09f, .32f)).magnitude));
                    return Mathf.Clamp01((.53f - tuft) * 4.6f);
                case PrecipitateMorphology.CrystallineSparkle:
                    var facet = Mathf.Max(Mathf.Abs(point.y), Mathf.Abs(point.x) * .92f + Mathf.Abs(point.y) * .49f);
                    return Mathf.Clamp01((.84f - facet) * 8f);
                default:
                    return Mathf.Clamp01((.74f - distance) * 6f);
            }
        }

        public void Dispose()
        {
            Object.Destroy(bubbleMaterial);
            Object.Destroy(bubbleMask);
            foreach (var material in grainMaterials) Object.Destroy(material);
            foreach (var mask in grainMasks) Object.Destroy(mask);
            clouds.Dispose();
        }
    }
}
