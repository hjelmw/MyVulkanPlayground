#version 450

#define NODE_PUSH_CONSTANTS_TYPE SAtmosphericsPushConstants
#include "Bindless.glsl"

layout (location = 0) out vec2 outUV;
layout (location = 1) out vec3 outCameraRayDir;

void main() 
{
	outUV = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);

	vec4 position = vec4(outUV * 2.0f - 1.0f, 0.0f, 1.0f);
	gl_Position = position;

	mat4 invViewProj = SNode.m_InvViewProjectionMatrix;
	
	float cameraFar  = SNode.m_CameraFar;

	vec4 rayDir = invViewProj * position;
	rayDir.xyz  = (rayDir.xyz / rayDir.w) * (1.0f / cameraFar);
	
	outCameraRayDir = rayDir.xyz;
}