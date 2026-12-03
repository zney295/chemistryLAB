using System;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    /// <summary>Preallocated debris at a single station. All playback follows scaled time.</summary>
    internal sealed class VesselAccidentVisual : IDisposable
    {
        private const int ShardCount = 12;
        private static readonly Color Dust = new Color(.34f, .31f, .28f);
        private readonly Transform intact;
        private readonly Mesh piece, wave, footprint;
        private readonly MeshRenderer charMark, shockwave;
        private readonly MeshRenderer[] shards = new MeshRenderer[ShardCount];
        private readonly Vector3[] endpoints = new Vector3[ShardCount];
        private readonly Material shardMaterial, charMaterial, waveMaterial;
        private readonly Light warningLight;
        private readonly VesselCloudParticles dust;
        private readonly GasVisualState dustOptics = new GasVisualState("", false, false,
            new AirborneOptics(AirborneAppearance.ColouredGas, Dust, 1.36f, .4f), 0f, 0f, 1f, 24f);
        private float age, playback = -1f;
        private bool damaged;

        public VesselAccidentVisual(Transform parent)
        {
            intact = parent.Find("Authored ReactionFlask") ?? parent.Find("Erlenmeyer Reaction Flask")
                ?? parent.Find("Reaction Flask Fallback");
            var root = new GameObject("Station accident effects").transform;
            root.SetParent(parent, false);
            var template = Resources.Load<Material>("Art/ReactionSolid");
            shardMaterial = new Material(template) { color = new Color(.72f, .86f, .88f) };
            shardMaterial.SetFloat("_Metallic", .60f);
            shardMaterial.SetFloat("_Glossiness", .86f);
            var translucent = Resources.Load<Material>("Art/Precipitate");
            charMaterial = new Material(translucent) { color = new Color(.045f, .031f, .023f) };
            charMaterial.SetFloat("_SurfaceEffect", 1f);
            waveMaterial = new Material(translucent);
            waveMaterial.color = new Color(.85f, .79f, .68f);
            waveMaterial.SetFloat("_Opacity", 0f);
            waveMaterial.SetFloat("_SurfaceEffect", 2f);
            piece = MakeShard();
            wave = MakeFootprint("Pressure ripple annulus", .61f);
            footprint = MakeFootprint("Ash footprint", 0f);
            charMark = NewRenderer(root, "Scorch and dust mark", footprint, charMaterial);
            charMark.transform.localPosition = Vector3.up * -.008f;
            charMark.transform.localScale = new Vector3(.185f, 1f, .146f);
            for (var i = 0; i < shards.Length; i++)
            {
                var angle = i * 2.3999632f;
                var distance = .06f + .145f * (i % 5) / 4f;
                endpoints[i] = new Vector3(Mathf.Cos(angle) * distance, -.005f, Mathf.Sin(angle) * distance);
                shards[i] = NewRenderer(root, "Glass fragment", piece, shardMaterial);
                var size = .012f + .007f * (i % 4);
                shards[i].transform.localScale = new Vector3(size, size, size);
            }
            shockwave = NewRenderer(root, "Pressure ripple", wave, waveMaterial);
            var beacon = new GameObject("Station warning beacon");
            beacon.transform.SetParent(root, false);
            beacon.transform.localPosition = new Vector3(0f, .21f, 0f);
            warningLight = beacon.AddComponent<Light>();
            warningLight.type = LightType.Point;
            warningLight.range = .84f;
            warningLight.intensity = 0f;
            warningLight.shadows = LightShadows.None;
            dust = new VesselCloudParticles(root, "Accident dust");
        }

        public void RestoreDamage()
        {
            damaged = true;
            if (intact != null) intact.gameObject.SetActive(false);
            charMark.enabled = true;
            ArrangeShards(1f, true);
        }

        public void Play(bool reduced)
        {
            RestoreDamage();
            playback = 0f;
            ArrangeShards(reduced ? 1f : 0f, reduced);
            dust.SeedDebris(reduced);
        }

        public void Repair()
        {
            damaged = false;
            if (intact != null) intact.gameObject.SetActive(true);
            charMark.enabled = false;
            shockwave.enabled = false;
            foreach (var shard in shards) shard.enabled = false;
            warningLight.intensity = 0f;
            dust.Clear();
            playback = -1f;
        }

        public void Tick(float dt, LabWarningStage stage, bool reduced, bool extraction)
        {
            age += dt;
            if (!damaged)
            {
                var active = stage == LabWarningStage.Warning || stage == LabWarningStage.Critical;
                warningLight.color = new Color(1f, .36f, .075f);
                warningLight.intensity = active ? reduced ? .21f : .25f + .32f * Mathf.Abs(Mathf.Sin(age * 8f)) : 0f;
                return;
            }
            if (playback < 0f) return;
            playback += dt;
            float flight = Mathf.Clamp01(playback / .48f);
            if (playback < .62f) ArrangeShards(flight, reduced);
            shockwave.enabled = !reduced && playback < .36f;
            if (shockwave.enabled)
            {
                var spread = Mathf.Lerp(.055f, .32f, playback / .36f);
                shockwave.transform.localPosition = Vector3.up * .005f;
                shockwave.transform.localScale = new Vector3(spread, 1f, spread);
                waveMaterial.SetFloat("_Opacity", .32f * (1f - playback / .36f));
            }
            warningLight.color = new Color(1f, .72f, .42f);
            warningLight.intensity = reduced ? .12f : 1.65f * Mathf.Clamp01(1f - playback / .15f);
            dust.Tick(dustOptics, 0f, -.019f, 0f, playback, dt, reduced, extraction);
            if (playback > 10f && dust.Count == 0) { playback = -1f; warningLight.intensity = 0f; }
        }

        private void ArrangeShards(float t, bool stationary)
        {
            for (var i = 0; i < shards.Length; i++)
            {
                var shard = shards[i];
                shard.enabled = true;
                var position = stationary ? endpoints[i] : Vector3.Lerp(Vector3.up * .072f, endpoints[i], t);
                if (!stationary) position.y += 4f * t * (1f - t) * (.07f + .009f * i);
                shard.transform.localPosition = position;
                shard.transform.localRotation = Quaternion.Euler(18f + t * (i % 3) * 58f, 19f * i + 67f * t, 22f * i);
            }
        }

        private static MeshRenderer NewRenderer(Transform root, string name, Mesh mesh, Material material)
        {
            var item = new GameObject(name);
            item.transform.SetParent(root, false);
            item.AddComponent<MeshFilter>().sharedMesh = mesh;
            var renderer = item.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = material;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;
            renderer.enabled = false;
            return renderer;
        }

        private static Mesh MakeShard()
        {
            var mesh = new Mesh { name = "Broken borosilicate shard", vertices = new[]
            {
                new Vector3(-.57f,0f,-.28f), new Vector3(.48f,0f,-.33f), new Vector3(.14f,0f,.52f), new Vector3(0f,.105f,0f)
            }, triangles = new[] { 0, 3, 1, 1, 3, 2, 2, 3, 0, 0, 1, 2 } };
            mesh.RecalculateNormals();
            return mesh;
        }

        private static Mesh MakeFootprint(string name, float innerRadius)
        {
            const int segments = 48;
            var vertices = new Vector3[segments * 2];
            var triangles = new int[segments * 6];
            for (var i = 0; i < segments; i++)
            {
                var angle = i * 2f * Mathf.PI / segments;
                var radial = new Vector3(Mathf.Cos(angle), 0f, Mathf.Sin(angle));
                vertices[i * 2] = radial * (.89f + .11f * Mathf.Sin(angle * 7f));
                vertices[i * 2 + 1] = radial * innerRadius;
                var next = (i + 1) % segments * 2;
                var offset = i * 6;
                triangles[offset] = i * 2; triangles[offset + 1] = i * 2 + 1; triangles[offset + 2] = next;
                triangles[offset + 3] = next; triangles[offset + 4] = i * 2 + 1; triangles[offset + 5] = next + 1;
            }
            var mesh = new Mesh { name = name, vertices = vertices, triangles = triangles };
            mesh.RecalculateNormals();
            return mesh;
        }

        public void Dispose()
        {
            dust.Dispose();
            Object.Destroy(piece); Object.Destroy(wave); Object.Destroy(footprint);
            Object.Destroy(shardMaterial); Object.Destroy(charMaterial); Object.Destroy(waveMaterial);
        }
    }
}
