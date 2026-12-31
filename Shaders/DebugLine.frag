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

in vec4 v_Color;
out vec4 o_Color;

const uint kColorSpaceManualSrgb = 1u;

vec3 SrgbToLinear(vec3 srgbColor)
{
    vec3 low = srgbColor / 12.92;
    vec3 high = pow((srgbColor + 0.055) / 1.055, vec3(2.4));
    return mix(high, low, lessThanEqual(srgbColor, vec3(0.04045)));
}

void main()
{
    vec3 color = v_Color.rgb;
    if (u_FrameCounts.z != kColorSpaceManualSrgb)
    {
        color = SrgbToLinear(color);
    }
    o_Color = vec4(color, v_Color.a);
}
