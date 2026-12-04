#version 450
#extension GL_EXT_nonuniform_qualifier : require // Needed to index the unsized descriptor arrays

#include "ShaderConstants.hpp"

layout (location = 0) in vec3  inPosition;

// Global bindless uniform buffers, same layout for every shader. See CBindlessTable
layout (set = 0, binding = 2) uniform Shadow { SGeometryVertexUniforms m_Data; } ShadowBuffers[];

layout (push_constant) uniform ShadowPush { SShadowPushConstants SShadowPush; };

// The index comes from a push constant so it is the same for the whole draw
#define SShadowVertexConstants ShadowBuffers[SShadowPush.m_ShadowBufferIndex].m_Data

void main()
{
	const mat4 shadowModelViewProjectionMatrix = SShadowVertexConstants.m_ProjectionMatrix * SShadowVertexConstants.m_ViewMatrix * SShadowVertexConstants.m_ModelMatrix;
	const vec4 shadowPos = shadowModelViewProjectionMatrix * vec4(inPosition, 1.0);
	gl_Position = shadowPos;
}
