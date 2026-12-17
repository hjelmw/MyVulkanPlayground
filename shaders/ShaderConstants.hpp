#ifndef SHADER_CONSTANTS_HPP
#define SHADER_CONSTANTS_HPP

#ifdef __cplusplus
#include <glm/glm.hpp>
#include <glm/ext/matrix_transform.hpp>

using uint    = glm::uint32;
using vec2    = glm::vec2;
using vec3    = glm::vec3;
using vec4    = glm::vec4;
using mat3    = glm::mat3;
using mat4    = glm::mat4;

#define INIT_INTEGER = 0
#define INIT_FLOAT   = 0.0f
#define INIT_VEC2    = glm::vec2(0.0f, 0.0f)
#define INIT_VEC3    = glm::vec3(0.0f, 0.0f, 0.0f)
#define INIT_VEC4    = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)
#define INIT_MAT4    = glm::identity<glm::mat4>()
#else
#define INIT_INTEGER
#define INIT_FLOAT
#define INIT_VEC2
#define INIT_VEC3
#define INIT_VEC4
#define INIT_MAT4
#endif

struct SGeometryVertexUniforms
{
	mat4 m_ModelMatrix      INIT_MAT4;
	mat4 m_ViewMatrix       INIT_MAT4;
	mat4 m_ProjectionMatrix INIT_MAT4;
};

struct SGeometryPushConstants
{
	vec4  m_Diffuse           INIT_VEC4;
	//
	float m_Shininess         INIT_FLOAT;
	float m_Metalness         INIT_FLOAT;
	float m_Fresnel           INIT_FLOAT;
	float m_Emission          INIT_FLOAT;
	//
	float m_Transparency      INIT_FLOAT;
	float m_Reflectivity      INIT_FLOAT;
	int   m_UseAlbedoTexture  INIT_INTEGER;
	//
	uint  m_GeometryBufferIndex INIT_INTEGER;
	uint  m_AlbedoTextureIndex  INIT_INTEGER;
};

struct SShadowPushConstants
{
	uint m_ShadowBufferIndex INIT_INTEGER; // Uniform buffer holding SGeometryVertexUniforms
};

struct SLightData
{
	mat4  m_LightMatrix    INIT_MAT4;
	//
	vec3  m_LightPosition  INIT_VEC3;
	float m_LightRadius    INIT_FLOAT;
	//
	vec3  m_LightColor     INIT_VEC3;
	float m_LightIntensity INIT_FLOAT;
};

struct SDeferredLightingFragmentUniforms
{
	SLightData m_Lights[1];
	//
	vec3  m_ViewPos          INIT_VEC3;
	float m_ShadowDepthBias  INIT_FLOAT;
	//
	vec3  m_SunDirection     INIT_VEC3; // Towards the sun
	float m_SunIntensity     INIT_FLOAT;
	//
	vec3  m_SunColor         INIT_VEC3;
	float m_AmbientIntensity INIT_FLOAT;
	//
	vec3  m_AmbientColor     INIT_VEC3;
	float m_FogDensity       INIT_FLOAT; // Exponential fog, per world unit
	//
	vec3  m_FogColor         INIT_VEC3;
	float m_Pad0             INIT_FLOAT;
};

struct STerrainVertexPushConstants
{
	mat4 m_ViewProjectionMatrix INIT_MAT4;
	mat4 m_ModelMatrix          INIT_MAT4;
};

struct SAtmosphericsPushConstants
{
	mat4  m_InvViewProjectionMatrix INIT_MAT4;
	//
	float m_CameraFar               INIT_FLOAT;
	//
	uint  m_AtmosphericsBufferIndex INIT_INTEGER;
};

struct SAtmosphericsFragmentUniforms
{
	vec3  m_PlanetCameraPosition     INIT_VEC3;
	float m_CameraNear               INIT_FLOAT;
	//
	vec3  m_PlanetCenter             INIT_VEC3;
	float m_CameraFar                INIT_FLOAT;
	//
	vec3     m_PlanetToSunDir        INIT_VEC3;
	int      m_NumInScatteringPoints INIT_INTEGER;
	//
	int      m_NumOpticalDepthPoints INIT_INTEGER;
	float    m_PlanetRadius          INIT_FLOAT;
	float    m_AtmosphereRadius      INIT_FLOAT;
	float    m_AbsorptionFallof      INIT_FLOAT;
	//
	vec3  m_AbsorptionBeta           INIT_VEC3;
	float m_AbsorptionHeight         INIT_FLOAT;
	//
	vec3  m_RayleighBetaScattering   INIT_VEC3;
	float m_RayleighHeight           INIT_FLOAT;
	//
	vec3  m_MieBetaScattering        INIT_VEC3;
	float m_MieHeight                INIT_FLOAT;
	//
	uint   m_AllowMieScattering      INIT_INTEGER;
	float  m_ScatteringIntensity     INIT_FLOAT;
	vec2   m_Pad0                    INIT_VEC2;
};

#define MAX_CLOUD_CLUSTERS 16

struct SCloudPushConstants
{
	mat4 m_InvViewProjectionMatrix INIT_MAT4;
	//
	uint m_CloudBufferIndex        INIT_INTEGER;
};

struct SCloudFragmentUniforms
{
	vec3  m_CameraPosition   INIT_VEC3;
	float m_Time             INIT_FLOAT;
	//
	vec3  m_LightDirection   INIT_VEC3; // Towards the sun or the moon
	float m_LightIntensity   INIT_FLOAT;
	//
	vec3  m_LightColor       INIT_VEC3;
	float m_AmbientIntensity INIT_FLOAT;
	//
	vec3  m_AmbientColor     INIT_VEC3;
	float m_FogDensity       INIT_FLOAT;
	//
	vec3  m_FogColor         INIT_VEC3;
	float m_MaxDistance      INIT_FLOAT; // The raymarch gives up here
	//
	int   m_NumClusters      INIT_INTEGER;
	int   m_NumSteps         INIT_INTEGER;
	int   m_NumLightSteps    INIT_INTEGER;
	float m_Density          INIT_FLOAT;
	//
	vec4  m_Clusters[MAX_CLOUD_CLUSTERS]; // xyz is the center and w the radius of every cloud volume
};

struct SDebugVertexUniforms
{
	mat4 m_ViewProjectionMatrix INIT_MAT4;
};

struct SDebugPushConstants
{
	uint m_DebugBufferIndex INIT_INTEGER; // Uniform buffer holding SDebugVertexUniforms
};

struct SDeferredLightingPushConstants
{
	uint m_LightingBufferIndex INIT_INTEGER; // Uniform buffer holding SDeferredLightingFragmentUniforms
};

// Every bindless slot the shaders can use. Pushed at offset 0 by every bindless pipeline, see Bindless.glsl.
// Node specific push constants follow right after it. Size is a multiple of 16 so those start aligned
struct SBindlessPushConstants
{
	uint m_SceneColorStorageIndex INIT_INTEGER; // Storage image array
	uint m_SceneColorIndex        INIT_INTEGER; // Sampled image array from here on
	uint m_GBufferPositionsIndex  INIT_INTEGER;
	uint m_GBufferNormalsIndex    INIT_INTEGER;
	uint m_GBufferAlbedoIndex     INIT_INTEGER;
	uint m_GBufferDepthIndex      INIT_INTEGER;
	uint m_ShadowMapIndex         INIT_INTEGER;
	uint m_AtmosphericsIndex      INIT_INTEGER;
};


#undef INIT_INTEGER
#undef INIT_FLOAT
#undef INIT_VEC2
#undef INIT_VEC3
#undef INIT_VEC4
#undef INIT_MAT4
#endif // SHADER_CONSTANTS_HPP