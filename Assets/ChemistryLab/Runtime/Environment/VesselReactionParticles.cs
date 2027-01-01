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
        private const int BubbleCapacity = 192;
        private const int FizzCapacity = 64;
        private const int GrainCapacity = 160;
        private const int GrainTypes = 4;
        private const int DiscCapacity = BubbleCapacity + FizzCapacity + GrainTypes * GrainCapacity;
        private const int GridSide = 16;
        private readonly ParticleSystem.Particle[] buffer = new ParticleSystem.Particle[BubbleCapacity];
        private readonly VesselContentsGeometry geometry;
        private readonly Transform vessel;
        private Camera camera;
        private Matrix4x4 vesselToEye;
        // One projected particle layer leaves room for the glass, liquid and bed.
        // One-based indices let Array.Clear reset just the grid, with no per-tick allocation.
        private readonly Vector3[] discs = new Vector3[DiscCapacity + 1];
        private readonly int[] nextDisc = new int[DiscCapacity + 1];
        private readonly int[] cellHeads = new int[GridSide * GridSide];
        private Vector2 gridCentre;
        private float cellsPerUnit, largestRadius;
        private int discCount;
        private readonly Material bubbleMaterial;
        private readonly Texture2D bubbleMask;
        private readonly Material[] grainMaterials = new Material[GrainTypes];
        private readonly Texture2D[] grainMasks = new Texture2D[GrainTypes];
        private readonly ParticleSystem[] grains = new ParticleSystem[GrainTypes];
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
            vessel = root;
            bubbleMask = CreateMask(PrecipitateMorphology.None);
            bubbleMaterial = new Material(Resources.Load<Material>("Art/ReactionParticle")) { mainTexture = bubbleMask };
            bubbles = CreateSystem(root, "NucleationBubbles", BubbleCapacity, bubbleMaterial);
            fizz = CreateSystem(root, "MeniscusFizz", FizzCapacity, bubbleMaterial, ParticleSystemRenderMode.HorizontalBillboard);
            var ring = fizz.sizeOverLifetime;
            ring.enabled = true;
            ring.size = new ParticleSystem.MinMaxCurve(1f, AnimationCurve.EaseInOut(0f, .55f, 1f, 1.9f));
            var fade = fizz.colorOverLifetime;
            fade.enabled = true;
            var opacity = new Gradient();
            opacity.SetKeys(new[] { new GradientColorKey(Color.white, 0f), new GradientColorKey(Color.white, 1f) },
                new[] { new GradientAlphaKey(1f, 0f), new GradientAlphaKey(0f, 1f) });
            fade.color = opacity;
            var plume = new GameObject("PrecipitatePlume").transform;
            plume.SetParent(root, false);
            for (var i = 0; i < grains.Length; i++)
            {
                var form = (PrecipitateMorphology)(i + 1);
                grainMasks[i] = CreateMask(form);
                grainMaterials[i] = new Material(bubbleMaterial) { mainTexture = grainMasks[i] };
                grainMaterials[i].SetFloat("_Morphology", (float)form);
                grains[i] = CreateSystem(plume, form.ToString(), GrainCapacity, grainMaterials[i]);
            }
            clouds = new VesselCloudParticles(root);
        }

        public void SetCamera(Camera viewCamera)
        {
            camera = viewCamera;
        }

        public void Clear()
        {
            if (camera == null)
            {
                camera = Camera.main;
            }
            if (camera == null)
            {
                var player = Object.FindAnyObjectByType<FirstPersonChemistController>();
                if (player != null) camera = player.ViewCamera;
            }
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

        private static int ScaledCap(int baseCap)
        {
            var scale = Mathf.Max(0.30f, LabGraphicsSettings.ParticleBudgetScale);
            return Mathf.Max(1, Mathf.RoundToInt(baseCap * scale));
        }

        public void Tick(ReactionVisualProfile profile, BubbleSource[] sources, int sourceCount,
            float[] suspension, float activity, float warmth, float elapsed, float dt, bool reduced, bool extraction)
        {
            if (dt <= 0f) return;
            if (camera != null)
            {
                discCount = 0;
                largestRadius = 0f;
                Array.Clear(cellHeads, 0, cellHeads.Length);
                vesselToEye = camera.worldToCameraMatrix * vessel.localToWorldMatrix;
                var centre = vesselToEye.MultiplyPoint3x4(new Vector3(0, geometry.Surface * .5f, 0));
                var depth = Mathf.Max(.01f, -centre.z);
                gridCentre = new Vector2(centre.x / depth, centre.y / depth);
                cellsPerUnit = GridSide * depth / .14f;
            }
            var motion = reduced ? .35f : 1f;
            if (reduced)
                foreach (var system in grains)
                    if (system.particleCount > 0) system.Clear(false);
            SetSpeed(bubbles, motion);
            SetSpeed(fizz, motion);
            var ring = fizz.sizeOverLifetime;
            if (ring.enabled == reduced) ring.enabled = !reduced;
            foreach (var system in grains) SetSpeed(system, motion);
            var bubbleCap = ScaledCap(BubbleCapacity);
            var fizzCap = ScaledCap(FizzCapacity);
            var grainCap = ScaledCap(GrainCapacity);
            var gas = profile.Gas;
            var surface = geometry.Surface;
            bubbleBudget = Mathf.Min(8f, bubbleBudget + gas.BubbleRate * activity * dt * motion);
            while (bubbleBudget >= 1f && bubbles.particleCount < bubbleCap)
            {
                bubbleBudget -= 1f;
                EmitBubble(gas, surface, sources, sourceCount);
            }
            AdvanceBubbles(gas.RiseSpeed, surface, reduced, fizzCap);
            if (fizz.particleCount > 0)
            {
                var count = fizz.GetParticles(buffer);
                for (var i = 0; i < count; i++)
                    FitBillboard(ref buffer[i], reduced ? 1f : 1.9f);
                fizz.SetParticles(buffer, count);
            }

            for (var i = 0; i < profile.Precipitates.Count && i < grainBudget.Length; i++)
            {
                var deposit = profile.Precipitates[i];
                var system = grains[(int)deposit.Morphology - 1];
                grainBudget[i] = Mathf.Min(5f, grainBudget[i] + suspension[i] * dt * motion
                    * (deposit.Morphology == PrecipitateMorphology.CrystallineSparkle ? 235f : 84f));
                while (grainBudget[i] >= 1f && system.particleCount < grainCap)
                {
                    grainBudget[i] -= 1f;
                    EmitGrain(system, deposit, surface, elapsed);
                }
            }
            var spin = reduced ? 0f : 120f * dt * Mathf.Clamp01(1f - elapsed / ReactionVisualProfile.MixingSeconds);
            var swirl = Quaternion.AngleAxis(spin, Vector3.up);
            foreach (var system in grains) ContainGrains(system, surface, swirl);
            clouds.Tick(gas, profile.Thermal.Haze * warmth, surface, activity, elapsed, dt, reduced, extraction);
        }

        private void EmitBubble(GasVisualState gas, float surface, BubbleSource[] sources, int sourceCount)
        {
            var diameter = Mathf.Min(gas.BubbleDiameter * Mathf.Lerp(.34f, 1.13f, Random()),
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

        private void AdvanceBubbles(float riseSpeed, float surface, bool reduced, int fizzCap)
        {
            var count = bubbles.GetParticles(buffer);
            for (var i = 0; i < count; i++)
            {
                var particle = buffer[i];
                particle.startSize = OriginalSize(particle);
                var age = particle.startLifetime - particle.remainingLifetime;
                var radius = particle.startSize * .5f;
                var point = particle.position;
                if (point.y + radius >= surface)
                {
                    if (fizz.particleCount < fizzCap)
                    {
                        point.y = surface + .0011f;
                        var fizzDiameter = particle.startSize * (reduced ? .72f : 1.05f);
                        var position = ContainRadially(point, fizzDiameter);
                        Emit(fizz, position, Vector3.zero, fizzDiameter, reduced ? .10f : .23f, new Color(.89f, .96f, 1f));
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
                    FitBillboard(ref particle);
                }
                buffer[i] = particle;
            }
            if (count > 0) bubbles.SetParticles(buffer, count);
        }

        private void EmitGrain(ParticleSystem system, PrecipitateVisualState precipitate, float surface, float elapsed)
        {
            var powder = precipitate.Morphology == PrecipitateMorphology.FinePowder;
            var crystal = precipitate.Morphology == PrecipitateMorphology.CrystallineSparkle;
            var gel = precipitate.Morphology == PrecipitateMorphology.Gelatinous;
            var diameter = gel ? Mathf.Lerp(.006f,.014f,Random())
                : Random() * (powder ? .0012f : .0026f) + .0011f;
            diameter = Mathf.Min(diameter, (surface - VesselContentsGeometry.Bottom) * .40f);
            var height = Mathf.Lerp(VesselContentsGeometry.Bottom, surface,
                Mathf.Lerp(.52f, .98f, Random()));
            var spread = Mathf.Lerp(.22f, .88f, Mathf.SmoothStep(0f, 1f, elapsed / ReactionVisualProfile.MixingSeconds));
            var position = Disc(Mathf.Sqrt(Random()) * spread * VesselContentsGeometry.RadiusAt(height), height);
            position = ContainRadially(position, diameter);
            var velocity = Disc(.0045f * Random(), -precipitate.SettlingSpeed * Mathf.Lerp(.65f, 1.35f, Random()));
            var color = Color.Lerp(precipitate.Color, Color.white, crystal ? Random() * .04f : Random() * .13f);
            if (precipitate.Compound.SurfaceOxidation > 0f)
            {
                var nearSurface = Mathf.InverseLerp(surface - .013f, surface, height);
                var oxidation = nearSurface * precipitate.Compound.SurfaceOxidation * Mathf.InverseLerp(1.5f, 12f, elapsed);
                color = Color.Lerp(color, precipitate.Compound.SurfaceOxidationColor, oxidation);
            }
            if (gel) color.a = .27f;
            Emit(system, position, velocity, diameter, Mathf.Clamp((height - VesselContentsGeometry.Bottom)
                / -velocity.y * 1.2f, .13f, 12f), color);
        }

        private void ContainGrains(ParticleSystem system, float surface, Quaternion swirl)
        {
            if (system.particleCount == 0) return;
            var count = system.GetParticles(buffer);
            for (var i = 0; i < count; i++)
            {
                var particle = buffer[i];
                particle.startSize = OriginalSize(particle);
                var radius = particle.startSize * .5f;
                if (particle.position.y < VesselContentsGeometry.Bottom + radius)
                    particle.remainingLifetime = -1f;
                var age = particle.startLifetime - particle.remainingLifetime;
                var phase = particle.randomSeed % 97u + age*(2.1f + (particle.randomSeed % 13u)*.17f);
                if (system == grains[(int)PrecipitateMorphology.CrystallineSparkle-1])
                {
                    particle.rotation = phase*36f + 19f*Mathf.Sin(phase);
                    particle.velocity = new Vector3(.007f*Mathf.Sin(phase),particle.velocity.y,.004f*Mathf.Cos(phase));
                }
                else if (system == grains[(int)PrecipitateMorphology.Gelatinous-1])
                {
                    particle.rotation = 22f*Mathf.Sin(phase*.44f);
                    particle.velocity = new Vector3(.002f*Mathf.Sin(phase*.73f),particle.velocity.y,.001f*Mathf.Cos(phase));
                }
                var point = swirl * particle.position;
                point.y = Mathf.Min(point.y, surface - radius);
                particle.position = ContainRadially(point, radius);
                // Gel has an irregular rim slightly wider than its nominal disc.
                FitBillboard(ref particle, system == grains[(int)PrecipitateMorphology.Gelatinous - 1] ? 1.12f : 1f);
                buffer[i] = particle;
            }
            if (count > 0) system.SetParticles(buffer, count);
        }

        // Preserve the physical diameter (in 10-micron steps) in the upper seed
        // bits. A temporary overlap only changes rendering, never rise or settling.
        private static float OriginalSize(ParticleSystem.Particle particle) =>
            (particle.randomSeed >> 20) * .00001f;

        private int Cell(float offset) =>
            Mathf.Clamp(Mathf.FloorToInt(offset * cellsPerUnit + GridSide * .5f), 0, GridSide - 1);

        private void FitBillboard(ref ParticleSystem.Particle particle, float expansion = 1f)
        {
            var diameter = OriginalSize(particle);
            particle.startSize = diameter;
            if (camera == null || particle.remainingLifetime <= 0f) return;
            var eye = vesselToEye.MultiplyPoint3x4(particle.position);
            if (eye.z >= -.01f) return;
            var invDepth = -1f / eye.z;
            var x = eye.x * invDepth;
            var y = eye.y * invDepth;
            var radius = diameter * expansion * invDepth * .52f;
            var available = radius;
            // Search only cells whose centres could contain an intersecting particle.
            // Projecting in eye space keeps the test independent of FOV and aspect ratio.
            var dxCentre = x - gridCentre.x;
            var dyCentre = y - gridCentre.y;
            var range = radius + largestRadius;
            var firstX = Cell(dxCentre - range);
            var lastX = Cell(dxCentre + range);
            var lastY = Cell(dyCentre + range);
            for (var row = Cell(dyCentre - range); row <= lastY; row++)
            for (var column = firstX; column <= lastX; column++)
            for (var j = cellHeads[row * GridSide + column]; j != 0; j = nextDisc[j])
            {
                var other = discs[j];
                var dx = other.x - x;
                var dy = other.y - y;
                var distanceSquared = dx*dx + dy*dy;
                var reach = available + other.z;
                if (distanceSquared >= reach*reach) continue;
                available = Mathf.Sqrt(distanceSquared) - other.z;
                if (available <= radius*.18f)
                {
                    particle.startSize = 0f;
                    return;
                }
            }
            var cell = Cell(dyCentre) * GridSide + Cell(dxCentre);
            discCount++;
            discs[discCount] = new Vector3(x, y, available);
            nextDisc[discCount] = cellHeads[cell];
            cellHeads[cell] = discCount;
            largestRadius = Mathf.Max(largestRadius, available);
            particle.startSize = diameter * (available / radius);
        }

        private void Emit(ParticleSystem system, Vector3 position, Vector3 velocity, float diameter,
            float life, Color color, bool attached = false)
        {
            if (!system.isPlaying) system.Play(false);
            var sizeCode = (uint)Mathf.Clamp(Mathf.RoundToInt(diameter * 100000f), 1, 4095);
            var seed = (sizeCode << 20) | (Next() & 0xffffeu) | (attached ? 1u : 0u);
            var emit = new ParticleSystem.EmitParams
            {
                position = position, velocity = velocity, startSize = diameter, startLifetime = life,
                startColor = color, randomSeed = seed,
                rotation = system == bubbles || system == fizz ? 0f : Random() * 360f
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
                    var edge = distance + Mathf.Sin(point.x * 7f + point.y * 4f) * .10f
                        + .075f*Mathf.Cos(point.y*12f - point.x*5f);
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
