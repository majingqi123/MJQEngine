#version 430 core

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec4 a_Tangent;
layout(location = 3) in vec2 a_Uv0;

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

layout(std140, binding = 16) uniform PerDraw
{
    mat4 u_World;
    mat4 u_NormalMatrix;
    vec4 u_TintColor;
    uvec4 u_DrawFlags;
};

out vec3 v_WorldPos;
out vec3 v_WorldNormal;
out vec4 v_WorldTangent;
out vec2 v_Uv0;
out vec4 v_TintColor;

void main()
{
    vec4 worldPos = u_World * vec4(a_Position, 1.0);
    v_WorldPos = worldPos.xyz;
    v_WorldNormal = mat3(u_NormalMatrix) * a_Normal;
    v_WorldTangent = vec4(mat3(u_World) * a_Tangent.xyz, a_Tangent.w);
    v_Uv0 = a_Uv0;
    v_TintColor = u_TintColor;
    gl_Position = u_ViewProjection * worldPos;
}
