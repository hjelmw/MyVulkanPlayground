#include "Environment.hpp"

#include <cmath>

#include <glm/gtc/constants.hpp>

namespace NVulkanEngine
{
	namespace
	{
		float SmoothStep(float edge0, float edge1, float x)
		{
			const float t = glm::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
			return t * t * (3.0f - 2.0f * t);
		}
	}

	SEnvironment& GetEnvironment()
	{
		static SEnvironment s_Environment;
		return s_Environment;
	}

	void SEnvironment::SetTimeOfDay(float timeOfDay)
	{
		m_TimeOfDay = timeOfDay - std::floor(timeOfDay);

		// The sun travels around a tilted circle. At time 0 it is straight above and halfway through the cycle it is straight below
		constexpr float sunPathAzimuth = glm::radians(55.0f);
		const float     sunAngle       = m_TimeOfDay * glm::two_pi<float>();

		// Rotate the circle around the Y axis so the sun does not pass exactly over the flight direction
		const float flatX = -std::sin(sunAngle);
		const glm::vec3 sunDirection = glm::normalize(glm::vec3(flatX * std::cos(sunPathAzimuth), std::cos(sunAngle), -flatX * std::sin(sunPathAzimuth)));

		const float sunHeight = sunDirection.y; // 1 when overhead, 0 at the horizon

		m_SunDirection = sunDirection;

		const float day  = SmoothStep(-0.08f, 0.22f, sunHeight);
		m_Night          = 1.0f - SmoothStep(-0.25f, 0.02f, sunHeight);
		const float dusk = std::exp(-sunHeight * sunHeight / 0.02f); // Peaks when the sun is at the horizon

		const glm::vec3 sunLow   = glm::vec3(1.0f, 0.42f, 0.18f);
		const glm::vec3 sunHigh  = glm::vec3(1.0f, 0.96f, 0.88f);
		const glm::vec3 moonTint = glm::vec3(0.55f, 0.66f, 1.0f);

		const float sunIntensity  = 1.15f * SmoothStep(-0.02f, 0.14f, sunHeight);
		const float moonIntensity = 0.22f * SmoothStep(-0.02f, 0.14f, -sunHeight);

		if (sunHeight >= 0.0f)
		{
			m_LightDirection = sunDirection;
			m_LightColor     = glm::mix(sunLow, sunHigh, SmoothStep(0.0f, 0.45f, sunHeight));
			m_LightIntensity = sunIntensity;
		}
		else
		{
			m_LightDirection = -sunDirection;
			m_LightColor     = moonTint;
			m_LightIntensity = moonIntensity;
		}

		const glm::vec3 ambientDay   = glm::vec3(0.55f, 0.66f, 0.88f);
		const glm::vec3 ambientNight = glm::vec3(0.22f, 0.30f, 0.55f);
		m_AmbientColor     = glm::mix(ambientNight, ambientDay, day);
		m_AmbientColor     = glm::mix(m_AmbientColor, glm::vec3(0.8f, 0.5f, 0.45f), dusk * 0.45f);
		m_AmbientIntensity = glm::mix(0.10f, 0.30f, day);

		const glm::vec3 fogDay   = glm::vec3(0.62f, 0.76f, 0.95f);
		const glm::vec3 fogNight = glm::vec3(0.012f, 0.02f, 0.05f);
		const glm::vec3 fogDusk  = glm::vec3(0.95f, 0.5f, 0.32f);
		m_FogColor = glm::mix(fogNight, fogDay, day);
		m_FogColor = glm::mix(m_FogColor, fogDusk, dusk * 0.7f);
	}
};
