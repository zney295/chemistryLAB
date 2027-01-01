using System.Collections.Generic;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    /// <summary>Inner envelope of the authored Erlenmeyer flask in vessel-local metres.</summary>
    public sealed class VesselContentsGeometry
    {
        private static readonly Vector2[] Profile =
        {
            new Vector2(-.0045f, .0432f), new Vector2(.002f, .0468f),
            new Vector2(.012f, .0472f), new Vector2(.023f, .0449f),
            new Vector2(.047f, .0376f), new Vector2(.075f, .0284f),
            new Vector2(.103f, .0194f), new Vector2(.118f, .0156f),
            new Vector2(.130f, .0146f), new Vector2(.159f, .0145f),
            new Vector2(.172f, .0152f)
        };

        public const float Bottom = -.0045f;
        public const float Mouth = .171f;
        private const float MaximumFill = .118f;
        public float Surface { get; private set; } = .020f;
        public Mesh Liquid { get; } = new Mesh { name = "Flask shaped solution and meniscus" };
        public Mesh Sediment { get; } = BuildSediment();
        public Mesh Fragment { get; } = BuildFragment(false);
        public Mesh Nail { get; } = BuildFragment(true);
        private float lastVolume = -1f;

        public static float RadiusAt(float y)
        {
            for (var i = 1; i < Profile.Length; i++)
                if (y <= Profile[i].x)
                    return Mathf.Lerp(Profile[i - 1].y, Profile[i].y,
                        Mathf.InverseLerp(Profile[i - 1].x, Profile[i].x, y));
            return Profile[Profile.Length - 1].y;
        }

        public void SetVolume(float litres)
        {
            if (Mathf.Approximately(litres, lastVolume)) return;
            lastVolume = litres;
            Surface = SurfaceForVolume(litres);
            BuildLiquid();
        }

        internal static float SurfaceForVolume(float litres)
        {
            var low = Bottom + .002f;
            var high = MaximumFill;
            for (var i = 0; i < 18; i++)
            {
                var mid = (low + high) * .5f;
                if (VolumeBelow(mid) < Mathf.Max(.002f, litres) * .001f) low = mid;
                else high = mid;
            }
            return (low + high) * .5f;
        }

        internal float LayerHeightFraction(float fraction)
        {
            if (fraction <= 0f || fraction >= 1f) return Mathf.Clamp01(fraction);
            var lowerLitres = VolumeBelow(Surface) * (1f - fraction) * 1000f;
            return Mathf.Clamp01((Surface - SurfaceForVolume(lowerLitres)) / (Surface - Bottom));
        }

        private static float VolumeBelow(float y)
        {
            var volume = 0f;
            for (var i = 1; i < Profile.Length; i++)
            {
                var bottom = Profile[i - 1].x;
                if (y <= bottom) break;
                var top = Mathf.Min(y, Profile[i].x);
                var r0 = RadiusAt(bottom);
                var r1 = RadiusAt(top);
                volume += Mathf.PI * (top - bottom) * (r0 * r0 + r0 * r1 + r1 * r1) / 3f;
            }
            return volume;
        }

        private void BuildLiquid()
        {
            const int segments = 64;
            var rings = new List<Vector2> { Profile[0] };
            for (var i = 1; i < Profile.Length && Profile[i].x < Surface - .0008f; i++) rings.Add(Profile[i]);
            var radius = RadiusAt(Surface);
            rings.Add(new Vector2(Surface + .00055f, radius));
            rings.Add(new Vector2(Surface, radius - .0012f));
            // Give waves interior vertices while keeping the meniscus fixed.
            for (var i = 11; i > 0; i--)
                rings.Add(new Vector2(Surface, (radius - .0012f) * (i / 12f)));
            var vertices = new Vector3[rings.Count * segments + 2];
            var triangles = new List<int>(rings.Count * segments * 6);
            for (var ring = 0; ring < rings.Count; ring++)
                for (var point = 0; point < segments; point++)
                {
                    var angle = point * Mathf.PI * 2f / segments;
                    vertices[ring * segments + point] = new Vector3(
                        Mathf.Cos(angle) * rings[ring].y, rings[ring].x, Mathf.Sin(angle) * rings[ring].y);
                    if (ring > 0) AddQuad(triangles, ring, point, segments);
                }
            var bottom = vertices.Length - 2;
            var top = vertices.Length - 1;
            vertices[bottom] = new Vector3(0f, Bottom, 0f);
            vertices[top] = new Vector3(0f, Surface, 0f);
            AddCap(triangles, bottom, 0, segments, false);
            AddCap(triangles, top, (rings.Count - 1) * segments, segments, true);
            Liquid.Clear();
            ApplyMesh(Liquid, vertices, triangles);
        }

        private static Mesh BuildSediment()
        {
            // Unit-height cap with a bevel and an uneven surface. The renderer scales
            // the height during settling without rebuilding the mesh.
            const int segments = 48;
            var radii = new[] { .0388f, .0358f, .030f, .023f, .012f, .0035f };
            var heights = new[] { 0f, .23f, .55f, .83f, .96f, .92f };
            var vertices = new Vector3[segments * radii.Length + 1];
            var triangles = new List<int>((radii.Length * 2 - 1) * segments * 3);
            for (var ring = 0; ring < radii.Length; ring++)
                for (var point = 0; point < segments; point++)
                {
                    var angle = point * 2f * Mathf.PI / segments;
                    var unevenness = Mathf.Sin(angle * 7f + ring * .8f) * .56f + Mathf.Cos(angle * 13f - ring) * .44f;
                    var radius = radii[ring] * (1f + .047f * unevenness);
                    vertices[ring * segments + point] = new Vector3(Mathf.Cos(angle) * radius,
                        heights[ring] * (1f + .24f * unevenness), Mathf.Sin(angle) * radius);
                    if (ring > 0) AddQuad(triangles, ring, point, segments);
                }
            vertices[vertices.Length - 1] = new Vector3(0f, .92f, 0f);
            AddCap(triangles, vertices.Length - 1, (radii.Length - 1) * segments, segments, true);
            var mesh = new Mesh { name = "Uneven flask sediment" };
            ApplyMesh(mesh, vertices, triangles);
            return mesh;
        }

        private static Mesh BuildFragment(bool nail)
        {
            const int segments = 12;
            var rings = nail ? new[] { -.5f, -.42f, -.36f, .30f, .50f } : new[] { -.5f, -.37f, -.16f, .12f, .38f, .49f };
            var widths = nail ? new[] { .40f, .5f, .22f, .19f, .016f } : new[] { .18f, .36f, .48f, .49f, .32f, .12f };
            var vertices = new Vector3[segments * rings.Length + 2];
            var triangles = new List<int>();
            for (var ring = 0; ring < rings.Length; ring++)
                for (var point = 0; point < segments; point++)
                {
                    var angle = point * 2f * Mathf.PI / segments;
                    if (!nail) angle += .17f * ring + .07f * Mathf.Sin(point * 3.7f);
                    var width = widths[ring] * (nail ? 1f : .90f + .10f * Mathf.Sin((ring + 1) * point * 1.71f));
                    vertices[ring * segments + point] = new Vector3(rings[ring], width * Mathf.Cos(angle), -width * Mathf.Sin(angle));
                    if (ring > 0) AddQuad(triangles, ring, point, segments);
                }
            vertices[vertices.Length - 2] = Vector3.right * rings[0];
            vertices[vertices.Length - 1] = Vector3.right * rings[rings.Length - 1];
            AddCap(triangles, vertices.Length - 2, 0, segments, false);
            AddCap(triangles, vertices.Length - 1, (rings.Length - 1) * segments, segments, true);
            // Duplicate vertices per triangle to keep the material response faceted.
            var faces = new Vector3[triangles.Count];
            for (var i = 0; i < triangles.Count; i++)
            {
                faces[i] = vertices[triangles[i]];
                triangles[i] = i;
            }
            var mesh = new Mesh { name = nail ? "Faceted iron nail" : "Faceted reagent fragment" };
            ApplyMesh(mesh, faces, triangles);
            return mesh;
        }

        private static void AddQuad(List<int> triangles, int ring, int point, int segments)
        {
            var previous = (ring - 1) * segments;
            var current = ring * segments;
            var next = (point + 1) % segments;
            triangles.Add(previous + point); triangles.Add(current + point); triangles.Add(previous + next);
            triangles.Add(previous + next); triangles.Add(current + point); triangles.Add(current + next);
        }

        private static void AddCap(List<int> triangles, int center, int ring, int segments, bool top)
        {
            for (var point = 0; point < segments; point++)
            {
                var next = (point + 1) % segments;
                triangles.Add(center);
                triangles.Add(ring + (top ? next : point));
                triangles.Add(ring + (top ? point : next));
            }
        }

        private static void ApplyMesh(Mesh mesh, Vector3[] vertices, List<int> triangles)
        {
            mesh.vertices = vertices;
            mesh.SetTriangles(triangles, 0);
            mesh.RecalculateNormals();
            mesh.RecalculateBounds();
        }

        public void Dispose()
        {
            Object.Destroy(Liquid);
            Object.Destroy(Sediment);
            Object.Destroy(Fragment);
            Object.Destroy(Nail);
        }
    }
}
