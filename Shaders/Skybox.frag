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

layout(binding = 8) uniform samplerCube u_SkyboxCube;

in vec2 v_Ndc;
out vec4 o_Color;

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
    vec3 exposed = radiance * (u_ExposureParams.y * u_ExposureParams.x);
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

void main()
{
    float farDepth = u_FrameFlags.y;
    mat4 invViewProjection = inverse(u_ViewProjection);
    vec4 world = invViewProjection * vec4(v_Ndc, farDepth, 1.0);
    if (abs(world.w) > 1.0e-6)
    {
        world.xyz /= world.w;
    }
    vec3 direction = normalize(world.xyz - u_CameraPosition.xyz);
    vec3 radiance = texture(u_SkyboxCube, direction).rgb;
    vec3 mapped = ApplyExposureAndToneMap(radiance);
    o_Color = vec4(ApplyTargetEncoding(mapped), 1.0);
}
