#version 450
#define NODE_PUSH_CONSTANTS_TYPE SShadowPushConstants
#include "Bindless.glsl"

layout (location = 0) in vec3  inPosition;

layout (set = 0, binding = 2) uniform Shadow { SGeometryVertexUniforms m_Data; } ShadowBuffers[];

#define SShadowVertexConstants ShadowBuffers[SNode.m_ShadowBufferIndex].m_Data

void main()
{
	const mat4 shadowModelViewProjectionMatrix = SShadowVertexConstants.m_ProjectionMatrix * SShadowVertexConstants.m_ViewMatrix * SShadowVertexConstants.m_ModelMatrix;
	const vec4 shadowPos = shadowModelViewProjectionMatrix * vec4(inPosition, 1.0);
	gl_Position = shadowPos;
}
