#version 450

#include "ShaderConstants.hpp"

layout (location = 0) out vec2 outUV;
layout (location = 1) out vec3 outCameraRayDir;

// Same block as in atmospherics.frag, the vertex shader only needs the ray matrix and far plane
layout( push_constant ) uniform constants{ SAtmosphericsPushConstants SAtmosphericsVertexConstants; };

void main() 
{
	outUV = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);

	vec4 position = vec4(outUV * 2.0f - 1.0f, 0.0f, 1.0f);
	gl_Position = position;

	mat4 invViewProj = SAtmosphericsVertexConstants.m_InvViewProjectionMatrix;
	
	float cameraFar  = SAtmosphericsVertexConstants.m_CameraFar;

	vec4 rayDir = invViewProj * position;
	rayDir.xyz  = (rayDir.xyz / rayDir.w) * (1.0f / cameraFar);
	
	outCameraRayDir = rayDir.xyz;
}