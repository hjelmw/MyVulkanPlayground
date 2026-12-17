#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

/*
	The line the player flies along. A curve in the ground plane whose direction is a sum of sine and cosine waves of different
	lengths, so it sweeps left and right in long bends with a few smaller wiggles on top. The waves come from the seed,
	so a level always gets the same line.

	Everything in the game is placed in track space instead of world space:
	  s = distance along the line, u = how far to the right of it, h = how far above it
	That way things keep their place relative to the curve no matter how it bends
*/

namespace NGame
{
	struct STrackFrame
	{
		glm::vec3 m_Position = glm::vec3(0.0f); // Point on the line
		glm::vec3 m_Forward  = glm::vec3(0.0f, 0.0f, -1.0f);
		glm::vec3 m_Right    = glm::vec3(1.0f, 0.0f, 0.0f);
		glm::vec3 m_Up       = glm::vec3(0.0f, 1.0f, 0.0f);
	};

	class CTrack
	{
	public:
		// Length is how far the line goes, the player flies out of it at the end
		void Generate(uint32_t seed, float length);

		STrackFrame Sample(float distance) const;

		// Track space (along, right, up) to world space
		glm::vec3   ToWorld(float along, float right, float up) const;
		glm::vec3   ToWorld(const glm::vec3& trackPosition) const { return ToWorld(trackPosition.x, trackPosition.y, trackPosition.z); }

		// Direction in track space to direction in world space. The directions are relative to the frame at 'along'
		glm::vec3   DirectionToWorld(float along, const glm::vec3& trackDirection) const;

		float       GetLength() const { return m_Length; }

	private:
		static constexpr float s_StepLength = 50.0f; // Distance between the points of the line

		float                  m_Length   = 0.0f;
		std::vector<glm::vec3> m_Points   = {}; // World position of the line
		std::vector<float>     m_Headings = {}; // Direction of the line in the ground plane, 0 is -Z and positive turns toward +X
	};
};
