using UnityEngine;

namespace ChemistryLab.Desktop
{
    /// <summary>
    /// Built-in pipeline HDR post-processing stack: depth-normals contact SSAO,
    /// multi-mip Kawase bloom, ACES filmic tone mapping, and architectural lab grading.
    /// Zero per-frame heap allocations and zero external package dependencies.
    /// </summary>
    [DisallowMultipleComponent]
    [RequireComponent(typeof(Camera))]
    public sealed class LabPostProcessing : MonoBehaviour
    {
        private static readonly int BloomTexId = Shader.PropertyToID("_BloomTex");
        private static readonly int AoTexId = Shader.PropertyToID("_AoTex");
        private static readonly int BlurDirId = Shader.PropertyToID("_BlurDir");
        private static readonly int ExposureId = Shader.PropertyToID("_Exposure");
        private static readonly int BloomThresholdId = Shader.PropertyToID("_BloomThreshold");
        private static readonly int BloomSoftKneeId = Shader.PropertyToID("_BloomSoftKnee");
        private static readonly int BloomIntensityId = Shader.PropertyToID("_BloomIntensity");
        private static readonly int AoStrengthId = Shader.PropertyToID("_AoStrength");
        private static readonly int AoRadiusId = Shader.PropertyToID("_AoRadius");
        private static readonly int SaturationId = Shader.PropertyToID("_Saturation");
        private static readonly int ContrastId = Shader.PropertyToID("_Contrast");
        private static readonly int VignetteId = Shader.PropertyToID("_Vignette");

        private Material material;
        private Camera attachedCamera;

        private void Awake()
        {
            attachedCamera = GetComponent<Camera>();
            if (attachedCamera != null)
            {
                attachedCamera.allowHDR = true;
                attachedCamera.depthTextureMode |= DepthTextureMode.DepthNormals;
            }

            var template = Resources.Load<Material>("Art/PostProcess");
            if (template != null && template.shader != null && template.shader.isSupported)
            {
                material = new Material(template) { hideFlags = HideFlags.HideAndDontSave };
            }
            else
            {
                var shader = Shader.Find("ChemistryLab/PostProcess");
                if (shader != null && shader.isSupported)
                {
                    material = new Material(shader) { hideFlags = HideFlags.HideAndDontSave };
                }
            }
        }

        private void OnDestroy()
        {
            if (material != null)
            {
                Destroy(material);
                material = null;
            }
        }

        private void OnRenderImage(RenderTexture source, RenderTexture destination)
        {
            if (material == null || source == null)
            {
                Graphics.Blit(source, destination);
                return;
            }

            var reduced = LabAccessibility.ReducedMotion;
            material.SetFloat(ExposureId, 0.88f);
            material.SetFloat(BloomThresholdId, 1.15f);
            material.SetFloat(BloomSoftKneeId, 0.45f);
            material.SetFloat(BloomIntensityId, reduced ? 0.09f : 0.20f);
            material.SetFloat(AoStrengthId, 0.62f);
            material.SetFloat(AoRadiusId, 0.32f);
            material.SetFloat(SaturationId, 1.09f);
            material.SetFloat(ContrastId, 1.05f);
            material.SetFloat(VignetteId, reduced ? 0.04f : 0.10f);

            var width = source.width;
            var height = source.height;
            var halfW = Mathf.Max(1, width / 2);
            var halfH = Mathf.Max(1, height / 2);
            var qtrW = Mathf.Max(1, width / 4);
            var qtrH = Mathf.Max(1, height / 4);
            var eighthW = Mathf.Max(1, width / 8);
            var eighthH = Mathf.Max(1, height / 8);

            // 1. Half-resolution contact SSAO + separable bilateral blur
            var aoRaw = RenderTexture.GetTemporary(halfW, halfH, 0, RenderTextureFormat.RHalf);
            var aoTmp = RenderTexture.GetTemporary(halfW, halfH, 0, RenderTextureFormat.RHalf);
            aoRaw.filterMode = FilterMode.Bilinear;
            aoTmp.filterMode = FilterMode.Bilinear;

            Graphics.Blit(source, aoRaw, material, 0);
            material.SetVector(BlurDirId, new Vector4(1f, 0f, 0f, 0f));
            Graphics.Blit(aoRaw, aoTmp, material, 1);
            material.SetVector(BlurDirId, new Vector4(0f, 1f, 0f, 0f));
            Graphics.Blit(aoTmp, aoRaw, material, 1);

            // 2. Multi-mip soft HDR bloom (3 mip levels)
            var hdrFormat = SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.DefaultHDR)
                ? RenderTextureFormat.DefaultHDR
                : RenderTextureFormat.ARGBHalf;
            var bloom1 = RenderTexture.GetTemporary(halfW, halfH, 0, hdrFormat);
            var bloom2 = RenderTexture.GetTemporary(qtrW, qtrH, 0, hdrFormat);
            var bloom3 = RenderTexture.GetTemporary(eighthW, eighthH, 0, hdrFormat);
            bloom1.filterMode = FilterMode.Bilinear;
            bloom2.filterMode = FilterMode.Bilinear;
            bloom3.filterMode = FilterMode.Bilinear;

            Graphics.Blit(source, bloom1, material, 2); // Prefilter
            Graphics.Blit(bloom1, bloom2, material, 3); // Downsample 1/4
            Graphics.Blit(bloom2, bloom3, material, 3); // Downsample 1/8
            Graphics.Blit(bloom3, bloom2, material, 4); // Additive tent upsample -> 1/4
            Graphics.Blit(bloom2, bloom1, material, 4); // Additive tent upsample -> 1/2

            // 3. Final composite (AO + HDR Bloom + ACES Filmic + Lab Color Grading)
            material.SetTexture(AoTexId, aoRaw);
            material.SetTexture(BloomTexId, bloom1);
            Graphics.Blit(source, destination, material, 5);

            RenderTexture.ReleaseTemporary(bloom3);
            RenderTexture.ReleaseTemporary(bloom2);
            RenderTexture.ReleaseTemporary(bloom1);
            RenderTexture.ReleaseTemporary(aoTmp);
            RenderTexture.ReleaseTemporary(aoRaw);
        }
    }
}
