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

out vec2 v_Ndc;

void main()
{
    vec2 uv = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    v_Ndc = uv * 2.0 - 1.0;
    float farDepth = u_FrameFlags.y;
    gl_Position = vec4(v_Ndc, farDepth, 1.0);
}
