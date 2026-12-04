#version 450
#extension GL_EXT_nonuniform_qualifier : require // Needed to index the unsized descriptor arrays

#include "ShaderConstants.hpp"

// Global bindless sampled images, same layout for every shader. See CBindlessTable
layout (set = 0, binding = 1) uniform sampler2D SampledImages[];

layout (location = 0) in vec3 inNormal;
layout (location = 1) in vec2 inUV;
layout (location = 2) in vec3 inColor;
layout (location = 3) in vec3 inWorldPosition;
layout (location = 4) in vec3 inTangent;

layout (location = 0) out vec4 outPosition;
layout (location = 1) out vec4 outNormal;
layout (location = 2) out vec4 outAlbedo;

//material push constants block
layout( push_constant ) uniform Material { SGeometryPushConstants SMaterialConstants; };

// The index comes from a push constant so it is the same for the whole draw. Only used if m_UseAlbedoTexture is set
#define samplerColor SampledImages[SMaterialConstants.m_AlbedoTextureIndex]

float LinearizeDepth(float d,float zNear, float zFar)
{
    return zNear * zFar / (zFar + d * (zNear - zFar));
}

void main() 
{
	const bool  useAlbedoTexture = SMaterialConstants.m_UseAlbedoTexture != 0;
	const float metalness        = SMaterialConstants.m_Metalness;
	const float fresnel          = SMaterialConstants.m_Fresnel;
	const float roughness        = SMaterialConstants.m_Shininess;

	outPosition = vec4(inWorldPosition, 1.0f);
	
	outNormal = vec4(inNormal, 1.0f);

	outAlbedo = vec4(useAlbedoTexture ? texture(samplerColor, inUV).rgb : SMaterialConstants.m_Diffuse.rgb, 1.0f);
}