#version 450
#define NODE_PUSH_CONSTANTS_TYPE SGeometryPushConstants
#include "Bindless.glsl"

layout (location = 0) in vec3 inNormal;
layout (location = 1) in vec2 inUV;
layout (location = 2) in vec3 inColor;
layout (location = 3) in vec3 inWorldPosition;
layout (location = 4) in vec3 inTangent;

layout (location = 0) out vec4 outPosition;
layout (location = 1) out vec4 outNormal;
layout (location = 2) out vec4 outAlbedo;

// The index comes from a push constant so it is the same for the whole draw. Only used if m_UseAlbedoTexture is set
#define samplerColor SampledImages[SNode.m_AlbedoTextureIndex]

float LinearizeDepth(float d,float zNear, float zFar)
{
    return zNear * zFar / (zFar + d * (zNear - zFar));
}

void main() 
{
	const bool  useAlbedoTexture = SNode.m_UseAlbedoTexture != 0;
	const float metalness        = SNode.m_Metalness;
	const float fresnel          = SNode.m_Fresnel;
	const float roughness        = SNode.m_Shininess;

	outPosition = vec4(inWorldPosition, 1.0f);
	
	outNormal = vec4(inNormal, 1.0f);

	outAlbedo = vec4(useAlbedoTexture ? texture(samplerColor, inUV).rgb : SNode.m_Diffuse.rgb, 1.0f);
}