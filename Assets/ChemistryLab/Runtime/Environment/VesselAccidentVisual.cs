using System;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

namespace ChemistryLab.Desktop
{
    /// <summary>Preallocated debris at a single station. All playback follows scaled time.</summary>
    internal sealed class VesselAccidentVisual : IDisposable
    {
        private const int ShardCount = 15;
        private static readonly Color Dust = new Color(.34f, .31f, .28f);
        private readonly Transform intact;
        private readonly Mesh[] pieces = new Mesh[4];
        private readonly Mesh wave, footprint;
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
            shardMaterial = new Material(Resources.Load<Material>("Art/Glass"))
            {
                color = new Color(.67f, .84f, .86f, .23f), renderQueue = 3102
            };
            shardMaterial.SetFloat("_EdgeOpacity", .82f);
            shardMaterial.SetFloat("_ReflectionBoost", 1.22f);
            var translucent = Resources.Load<Material>("Art/Precipitate");
            charMaterial = new Material(translucent) { color = new Color(.045f, .031f, .023f) };
            charMaterial.SetFloat("_SurfaceEffect", 1f);
            waveMaterial = new Material(translucent);
            waveMaterial.color = new Color(.85f, .79f, .68f);
            waveMaterial.SetFloat("_Opacity", 0f);
            waveMaterial.SetFloat("_SurfaceEffect", 2f);
            for (var i = 0; i < pieces.Length; i++) pieces[i] = MakeShard(i);
            wave = MakeFootprint("Pressure ripple annulus", .61f);
            footprint = MakeFootprint("Ash footprint", 0f);
            charMark = NewRenderer(root, "Scorch and dust mark", footprint, charMaterial);
            charMark.transform.localPosition = Vector3.up * -.008f;
            charMark.transform.localScale = new Vector3(.185f, 1f, .146f);
            for (var i = 0; i < shards.Length; i++)
            {
                var angle = i * 2.3999632f;
                var distance = .06f + .145f * (i % 5) / 4f;
                endpoints[i] = new Vector3(Mathf.Cos(angle) * distance, -.0076f, Mathf.Sin(angle) * distance);
                shards[i] = NewRenderer(root, "Glass fragment", pieces[i % pieces.Length], shardMaterial);
                var size = .009f + .026f * Mathf.Abs(Mathf.Sin(angle * .83f));
                shards[i].transform.localScale = new Vector3(size, .016f, size*(.36f+.13f*(i%5)));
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
            if (playback - dt < .62f) ArrangeShards(flight, reduced);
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
                var landing = stationary ? 1f : Mathf.Clamp01(t*(1f+.09f*(i%5)));
                var position = Vector3.Lerp(Vector3.up * .072f, endpoints[i], landing);
                position.y += 4f * landing * (1f - landing) * (.055f + .008f * i);
                shard.transform.localPosition = position;
                shard.transform.localRotation = Quaternion.Euler((1f-landing)*(137f+12f*i),
                    137.5f*i + 67f*landing, (1f-landing)*22f*i);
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

        private static Mesh MakeShard(int variant)
        {
            // A thin curved polygon with separate fractured edge normals.
            var sides = 4 + variant;
            var rim = new Vector3[sides];
            for (var i = 0; i < sides; i++)
            {
                var angle = (i + .15f*Mathf.Sin(i*7.3f+variant))*2f*Mathf.PI/sides;
                var r = .44f + .11f*Mathf.Cos(i*2.6f+variant);
                var x = r*Mathf.Cos(angle);
                rim[i] = new Vector3(x, .17f*x*x, r*Mathf.Sin(angle));
            }
            var vertices = new Vector3[sides*12];
            var indices = new int[vertices.Length];
            var thickness = Vector3.up*.078f;
            for (var i = 0; i < sides; i++)
            {
                var a = rim[i];
                var b = rim[(i+1)%sides];
                var k = i*12;
                vertices[k] = Vector3.zero; vertices[k+1] = a; vertices[k+2] = b;
                vertices[k+3] = thickness; vertices[k+4] = b+thickness; vertices[k+5] = a+thickness;
                vertices[k+6] = a; vertices[k+7] = a+thickness; vertices[k+8] = b;
                vertices[k+9] = b; vertices[k+10] = a+thickness; vertices[k+11] = b+thickness;
            }
            for (var i = 0; i < indices.Length; i++) indices[i] = i;
            var mesh = new Mesh { name = "Broken borosilicate shard", vertices = vertices, triangles = indices };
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
                vertices[i * 2] = radial;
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
            foreach (var piece in pieces) Object.Destroy(piece);
            Object.Destroy(wave); Object.Destroy(footprint);
            Object.Destroy(shardMaterial); Object.Destroy(charMaterial); Object.Destroy(waveMaterial);
        }
    }
}
