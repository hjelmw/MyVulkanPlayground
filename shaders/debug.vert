#version 450
#extension GL_EXT_nonuniform_qualifier : require // Needed to index the unsized descriptor arrays

#include "ShaderConstants.hpp"

// Global bindless uniform buffers, same layout for every shader. See CBindlessTable
layout (set = 0, binding = 2) uniform DebugLines { SDebugVertexUniforms m_Data; } DebugBuffers[];

layout (push_constant) uniform DebugPush { SDebugPushConstants SDebugPush; };

// The index comes from a push constant so it is the same for the whole draw
#define SDebugVertexConstants DebugBuffers[SDebugPush.m_DebugBufferIndex].m_Data

layout (location = 0) in vec3 inWorldPosition;
layout (location = 1) in vec3 inColor;

layout (location = 1) out vec4 outColor;

void main()
{
	gl_Position = SDebugVertexConstants.m_ViewProjectionMatrix * vec4(inWorldPosition, 1.0);
	outColor = vec4(inColor, 1.0f);
}