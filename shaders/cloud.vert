#version 450

#define NODE_PUSH_CONSTANTS_TYPE SCloudPushConstants
#include "Bindless.glsl"

layout (location = 0) out vec2 outUV;
layout (location = 1) out vec3 outCameraRayDir;

void main()
{
	outUV = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);

	vec4 position = vec4(outUV * 2.0f - 1.0f, 0.0f, 1.0f);
	gl_Position = position;

	// The matrix has no camera translation so this point on the near plane is also the direction of the ray
	vec4 rayDir = SNode.m_InvViewProjectionMatrix * position;
	outCameraRayDir = rayDir.xyz / rayDir.w;
}
