#include "Track.hpp"
#include "Random.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

namespace NGame
{
	namespace
	{
		constexpr float kFlightAltitude = 2700.0f; // World height of the line. The highest mountains reach about 1900
		constexpr float kPadding        = 6000.0f; // The line goes on a bit past its length so the camera and enemies can look ahead of the end

		struct SWave
		{
			float m_Amplitude;  // Radians of turn
			float m_Wavelength; // Distance along the line
			float m_Phase;
		};
	}

	void CTrack::Generate(uint32_t seed, float length)
	{
		CRandom random(seed);

		// A long slow bend, a medium bend and a short wiggle. Amplitudes add up to less than a quarter turn
		const SWave waves[3] =
		{
			{ random.Range(0.52f, 0.62f), random.Range(26000.0f, 34000.0f), random.Range(0.0f, glm::two_pi<float>()) },
			{ random.Range(0.28f, 0.36f), random.Range(12000.0f, 16000.0f), random.Range(0.0f, glm::two_pi<float>()) },
			{ random.Range(0.10f, 0.16f), random.Range(5500.0f,   8000.0f), random.Range(0.0f, glm::two_pi<float>()) },
		};

		// The waves fade in over the first stretch so the line always starts out heading straight ahead.
		// The heading never gets beyond the sum of the amplitudes, which is why the line cannot double back
		auto headingAt = [&](float distance)
		{
			const float fadeIn = glm::smoothstep(0.0f, 3500.0f, distance);

			float heading = 0.0f;
			for (const SWave& wave : waves)
				heading += wave.m_Amplitude * std::sin(glm::two_pi<float>() * distance / wave.m_Wavelength + wave.m_Phase);
			return heading * fadeIn;
		};

		const float altitudePhase = random.Range(0.0f, glm::two_pi<float>());

		m_Length = length;
		const uint32_t numPoints = (uint32_t)std::ceil((length + kPadding) / s_StepLength) + 2;

		m_Points.clear();
		m_Headings.clear();
		m_Points.reserve(numPoints);
		m_Headings.reserve(numPoints);

		glm::vec3 position(0.0f);
		for (uint32_t i = 0; i < numPoints; i++)
		{
			const float distance = i * s_StepLength;
			const float heading  = headingAt(distance);

			position.y = kFlightAltitude + 140.0f * std::sin(glm::two_pi<float>() * distance / 9000.0f + altitudePhase);

			m_Points.push_back(position);
			m_Headings.push_back(heading);

			// Walk half a step with the heading in the middle of the step, that is close enough to the integral
			const float middleHeading = headingAt(distance + 0.5f * s_StepLength);
			position.x += std::sin(middleHeading) * s_StepLength;
			position.z -= std::cos(middleHeading) * s_StepLength;
		}
	}

	STrackFrame CTrack::Sample(float distance) const
	{
		STrackFrame frame;
		if (m_Points.size() < 2)
			return frame;

		const float lastDistance = (float)(m_Points.size() - 1) * s_StepLength;
		distance = glm::clamp(distance, 0.0f, lastDistance - 0.01f);

		const uint32_t index    = (uint32_t)(distance / s_StepLength);
		const float    fraction = distance / s_StepLength - (float)index;

		frame.m_Position = glm::mix(m_Points[index], m_Points[index + 1], fraction);

		const float heading = glm::mix(m_Headings[index], m_Headings[index + 1], fraction);
		frame.m_Forward = glm::vec3(std::sin(heading), 0.0f, -std::cos(heading));
		frame.m_Right   = glm::vec3(std::cos(heading), 0.0f,  std::sin(heading));
		frame.m_Up      = glm::vec3(0.0f, 1.0f, 0.0f);

		return frame;
	}

	glm::vec3 CTrack::ToWorld(float along, float right, float up) const
	{
		const STrackFrame frame = Sample(along);
		return frame.m_Position + frame.m_Right * right + frame.m_Up * up;
	}

	glm::vec3 CTrack::DirectionToWorld(float along, const glm::vec3& trackDirection) const
	{
		const STrackFrame frame = Sample(along);
		return frame.m_Forward * trackDirection.x + frame.m_Right * trackDirection.y + frame.m_Up * trackDirection.z;
	}
};
