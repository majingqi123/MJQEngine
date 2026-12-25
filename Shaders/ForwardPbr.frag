#version 430 core

struct DirectionalLight
{
    vec4 directionIntensity;
    vec4 color;
};

struct PunctualLight
{
    vec4 positionType;
    vec4 directionRange;
    vec4 colorIntensity;
    vec4 coneAngles;
};

layout(std140, binding = 0) uniform PerFrame
{
    mat4 u_View;
    mat4 u_Projection;
    mat4 u_ViewProjection;
    vec4 u_CameraPosition;
    vec4 u_AmbientColorIntensity;
    vec4 u_ExposureParams;
    uvec4 u_FrameCounts;
    vec4 u_FrameFlags;
    vec4 u_Reserved0;
    DirectionalLight u_DirectionalLights[4];
    PunctualLight u_PunctualLights[32];
};

layout(std140, binding = 8) uniform PerMaterial
{
    vec4 u_BaseColorFactor;
    vec4 u_MetallicRoughnessNormalOcclusion;
    vec4 u_EmissiveAndCutoff;
    uvec4 u_MaterialModes;
};

layout(std140, binding = 16) uniform PerDraw
{
    mat4 u_World;
    mat4 u_NormalMatrix;
    vec4 u_TintColor;
    uvec4 u_DrawFlags;
};

layout(binding = 9) uniform sampler2D u_BaseColorTexture;
layout(binding = 10) uniform sampler2D u_MetallicRoughnessTexture;
layout(binding = 11) uniform sampler2D u_NormalTexture;
layout(binding = 12) uniform sampler2D u_OcclusionTexture;
layout(binding = 13) uniform sampler2D u_EmissiveTexture;

in vec3 v_WorldPos;
in vec3 v_WorldNormal;
in vec4 v_WorldTangent;
in vec2 v_Uv0;
in vec4 v_TintColor;

out vec4 o_Color;

const float kPi = 3.14159265358979323846;
const uint kShadingUnlit = 1u;
const uint kAlphaMask = 1u;
const uint kColorSpaceManualSrgb = 1u;

vec3 LinearToSrgb(vec3 linearColor)
{
    vec3 low = linearColor * 12.92;
    vec3 high = 1.055 * pow(max(linearColor, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
    return mix(high, low, lessThanEqual(linearColor, vec3(0.0031308)));
}

vec3 ApplyTargetEncoding(vec3 linearColor)
{
    if (u_FrameCounts.z == kColorSpaceManualSrgb)
    {
        return LinearToSrgb(linearColor);
    }
    return linearColor;
}

vec3 ReinhardToneMap(vec3 color)
{
    return color / (color + vec3(1.0));
}

vec3 AcesApproxToneMap(vec3 color)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((color * (a * color + b)) / (color * (c * color + d) + e), 0.0, 1.0);
}

vec3 ApplyExposureAndToneMap(vec3 radiance)
{
    vec3 exposed = radiance * u_ExposureParams.x;
    uint toneMapMode = uint(u_ExposureParams.z + 0.5);
    if (toneMapMode == 1u)
    {
        return ReinhardToneMap(exposed);
    }
    if (toneMapMode == 2u)
    {
        return AcesApproxToneMap(exposed);
    }
    return exposed;
}

vec2 SampleUv()
{
    vec2 uv = v_Uv0;
    if (u_FrameFlags.x > 0.5)
    {
        uv.y = 1.0 - uv.y;
    }
    return uv;
}

vec3 BuildDerivativeTbn(vec3 worldPos, vec2 uvUp, vec3 normal, out vec3 tangent, out vec3 bitangent)
{
    vec3 dpdx = dFdx(worldPos);
    vec3 dpdy = dFdy(worldPos);
    vec2 duvdx = dFdx(uvUp);
    vec2 duvdy = dFdy(uvUp);
    vec3 t = (dpdx * duvdy.y) - (dpdy * duvdx.y);
    vec3 b = (dpdy * duvdx.x) - (dpdx * duvdy.x);
    float det = (duvdx.x * duvdy.y) - (duvdy.x * duvdx.y);
    if (abs(det) <= 1.0e-8)
    {
        tangent = normalize(cross(abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0), normal));
        bitangent = cross(normal, tangent);
        return normal;
    }
    float invDet = 1.0 / det;
    tangent = normalize(t * invDet);
    bitangent = normalize(b * invDet);
    tangent = normalize(tangent - normal * dot(normal, tangent));
    bitangent = normalize(cross(normal, tangent));
    return normal;
}

void BuildShadingFrame(vec2 uv, out vec3 normal, out vec3 tangent, out vec3 bitangent)
{
    vec3 geometricNormal = normalize(v_WorldNormal);
    bool geomNeg = u_DrawFlags.y != 0u;
    bool useDerivative = u_DrawFlags.x != 0u;
    vec3 vertexTangent = v_WorldTangent.xyz;
    vec3 orthoTangent = vertexTangent - geometricNormal * dot(geometricNormal, vertexTangent);
    if (useDerivative || length(orthoTangent) <= 1.0e-3)
    {
        vec2 uvUp = vec2(v_Uv0.x, 1.0 - v_Uv0.y);
        BuildDerivativeTbn(v_WorldPos, uvUp, geometricNormal, tangent, bitangent);
        normal = geometricNormal;
    }
    else
    {
        tangent = normalize(orthoTangent);
        float handedness = v_WorldTangent.w * (geomNeg ? -1.0 : 1.0);
        bitangent = cross(geometricNormal, tangent) * handedness;
        normal = geometricNormal;
    }

    bool doubleSided = u_MaterialModes.z != 0u;
    if (doubleSided && !gl_FrontFacing)
    {
        tangent = -tangent;
        bitangent = -bitangent;
        normal = -normal;
    }
}

float DistributionGGX(float nDotH, float alpha)
{
    float a2 = alpha * alpha;
    float denom = (nDotH * nDotH) * (a2 - 1.0) + 1.0;
    return a2 / max(kPi * denom * denom, 1.0e-7);
}

float GeometrySchlickGGX(float nDotX, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return nDotX / max(nDotX * (1.0 - k) + k, 1.0e-7);
}

float GeometrySmith(float nDotV, float nDotL, float roughness)
{
    return GeometrySchlickGGX(nDotV, roughness) * GeometrySchlickGGX(nDotL, roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 f0)
{
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 EvaluateBrdf(vec3 n, vec3 v, vec3 l, vec3 albedo, float metallic, float roughness, vec3 radiance)
{
    vec3 h = normalize(v + l);
    float nDotL = max(dot(n, l), 0.0);
    float nDotV = max(dot(n, v), 0.0);
    float nDotH = max(dot(n, h), 0.0);
    float vDotH = max(dot(v, h), 0.0);
    if (nDotL <= 0.0 || nDotV <= 0.0)
    {
        return vec3(0.0);
    }

    float alpha = max(roughness * roughness, 1.0e-4);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    vec3 f = FresnelSchlick(vDotH, f0);
    float d = DistributionGGX(nDotH, alpha);
    float g = GeometrySmith(nDotV, nDotL, roughness);
    vec3 specular = (d * g * f) / max(4.0 * nDotV * nDotL, 1.0e-7);
    vec3 diffuse = (vec3(1.0) - f) * (1.0 - metallic) * albedo * 0.96 / kPi;
    return (diffuse + specular) * radiance * nDotL;
}

float PunctualAttenuation(float distance, float range)
{
    float rangeSafe = max(range, 1.0e-4);
    float ratio = distance / rangeSafe;
    float window = clamp(1.0 - (ratio * ratio * ratio * ratio), 0.0, 1.0);
    return (window * window) / max(distance * distance, 1.0e-4);
}

void main()
{
    vec2 uv = SampleUv();
    vec4 baseSample = texture(u_BaseColorTexture, uv);
    vec4 baseColor = u_BaseColorFactor * v_TintColor * baseSample;
    uint alphaMode = u_MaterialModes.y;
    if (alphaMode == kAlphaMask && baseColor.a < u_EmissiveAndCutoff.w)
    {
        discard;
    }

    uint shadingModel = u_MaterialModes.x;
    vec3 emissive = u_EmissiveAndCutoff.xyz * texture(u_EmissiveTexture, uv).rgb;
    if (shadingModel == kShadingUnlit)
    {
        o_Color = vec4(ApplyTargetEncoding(baseColor.rgb + emissive), baseColor.a);
        return;
    }

    vec3 normal;
    vec3 tangent;
    vec3 bitangent;
    BuildShadingFrame(uv, normal, tangent, bitangent);

    vec3 normalSample = texture(u_NormalTexture, uv).xyz * 2.0 - 1.0;
    normalSample.xy *= u_MetallicRoughnessNormalOcclusion.z;
    normal = normalize(tangent * normalSample.x + bitangent * normalSample.y + normal * normalSample.z);

    vec4 mrSample = texture(u_MetallicRoughnessTexture, uv);
    float metallic = clamp(u_MetallicRoughnessNormalOcclusion.x * mrSample.b, 0.0, 1.0);
    float roughness = clamp(u_MetallicRoughnessNormalOcclusion.y * mrSample.g, 0.04, 1.0);
    float occlusion = mix(1.0, texture(u_OcclusionTexture, uv).r, u_MetallicRoughnessNormalOcclusion.w);

    vec3 viewDir = normalize(u_CameraPosition.xyz - v_WorldPos);
    vec3 lit = vec3(0.0);

    uint directionalCount = min(u_FrameCounts.x, 4u);
    for (uint i = 0u; i < directionalCount; ++i)
    {
        vec3 lightDir = normalize(-u_DirectionalLights[i].directionIntensity.xyz);
        vec3 radiance = u_DirectionalLights[i].color.rgb * u_DirectionalLights[i].directionIntensity.w;
        lit += EvaluateBrdf(normal, viewDir, lightDir, baseColor.rgb, metallic, roughness, radiance);
    }

    uint punctualCount = min(u_FrameCounts.y, 32u);
    for (uint i = 0u; i < punctualCount; ++i)
    {
        vec3 toLight = u_PunctualLights[i].positionType.xyz - v_WorldPos;
        float distance = length(toLight);
        vec3 lightDir = toLight / max(distance, 1.0e-4);
        float attenuation = PunctualAttenuation(distance, u_PunctualLights[i].directionRange.w);
        uint lightType = uint(u_PunctualLights[i].positionType.w + 0.5);
        if (lightType == 1u)
        {
            vec3 spotDir = normalize(u_PunctualLights[i].directionRange.xyz);
            float cosAngle = dot(-lightDir, spotDir);
            float innerCos = cos(u_PunctualLights[i].coneAngles.x);
            float outerCos = cos(u_PunctualLights[i].coneAngles.y);
            float angleScale = 1.0 / max(0.001, innerCos - outerCos);
            float angleOffset = -outerCos * angleScale;
            float spot = clamp(cosAngle * angleScale + angleOffset, 0.0, 1.0);
            attenuation *= spot * spot;
        }
        vec3 radiance = u_PunctualLights[i].colorIntensity.rgb * u_PunctualLights[i].colorIntensity.w * attenuation;
        lit += EvaluateBrdf(normal, viewDir, lightDir, baseColor.rgb, metallic, roughness, radiance);
    }

    vec3 ambient = u_AmbientColorIntensity.rgb * u_AmbientColorIntensity.w * occlusion * baseColor.rgb;
    vec3 radiance = lit + ambient + emissive;
    vec3 mapped = ApplyExposureAndToneMap(radiance);
    o_Color = vec4(ApplyTargetEncoding(mapped), baseColor.a);
}
