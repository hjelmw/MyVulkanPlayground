#pragma once

#include <cstdint>

#include <glm/glm.hpp>

/*
	Everything about the world that changes over time and that more than one draw node cares about:
	where the sun and moon are, how the light is colored, fog and the cloud volumes.
	The game writes it every frame and the draw nodes read it, so the engine never needs to know about the game
*/

namespace NVulkanEngine
{
	constexpr uint32_t g_MaxCloudClusters = 16;

	struct SEnvironment
	{
		// 0 to 1, 0 is noon, 0.25 is sunset, 0.5 is midnight and 0.75 is sunrise. Wraps around
		float     m_TimeOfDay        = 0.0f;

		glm::vec3 m_SunDirection     = glm::vec3(0.0f, 1.0f, 0.0f); // Towards the sun, it keeps going below the horizon during the night
		glm::vec3 m_LightDirection   = glm::vec3(0.0f, 1.0f, 0.0f); // Towards the main light. The sun by day, the moon by night
		glm::vec3 m_LightColor       = glm::vec3(1.0f, 1.0f, 1.0f);
		float     m_LightIntensity   = 1.0f;

		glm::vec3 m_AmbientColor     = glm::vec3(0.5f, 0.6f, 0.8f);
		float     m_AmbientIntensity = 0.15f;

		glm::vec3 m_FogColor         = glm::vec3(0.6f, 0.72f, 0.9f);
		float     m_FogDensity       = 1.0f / 20000.0f; // Per world unit

		float     m_Night            = 0.0f; // 0 in daylight, 1 when it is properly dark

		// Cloud volumes, xyz is the center and w the radius. See CCloudNode
		uint32_t  m_NumCloudClusters = 0;
		glm::vec4 m_CloudClusters[g_MaxCloudClusters] = {};
		float     m_CloudTime        = 0.0f; // Seconds, makes the noise drift

		// Sets the sun, moon, light colors, ambient and fog from the time of day
		void SetTimeOfDay(float timeOfDay);
	};

	SEnvironment& GetEnvironment();
};
