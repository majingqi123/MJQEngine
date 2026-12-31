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

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;

out vec4 v_Color;

void main()
{
    v_Color = a_Color;
    gl_Position = u_ViewProjection * vec4(a_Position, 1.0);
}
