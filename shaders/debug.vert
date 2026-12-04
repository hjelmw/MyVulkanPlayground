#version 450
#define NODE_PUSH_CONSTANTS_TYPE SDebugPushConstants
#include "Bindless.glsl"

layout (set = 0, binding = 2) uniform DebugLines { SDebugVertexUniforms m_Data; } DebugBuffers[];

#define SDebugVertexConstants DebugBuffers[SNode.m_DebugBufferIndex].m_Data

layout (location = 0) in vec3 inWorldPosition;
layout (location = 1) in vec3 inColor;

layout (location = 1) out vec4 outColor;

void main()
{
	gl_Position = SDebugVertexConstants.m_ViewProjectionMatrix * vec4(inWorldPosition, 1.0);
	outColor = vec4(inColor, 1.0f);
}