#pragma once

#include <cstdint>

/*
	Small seeded random number generator. The standard library distributions give different numbers on different compilers,
	this one gives the same numbers everywhere so a level looks the same for everyone
*/

namespace NGame
{
	class CRandom
	{
	public:
		explicit CRandom(uint32_t seed) : m_State(0x9E3779B97F4A7C15ull ^ ((uint64_t)seed * 0xBF58476D1CE4E5B9ull)) { Next(); Next(); }

		uint32_t Next()
		{
			// xorshift64*
			m_State ^= m_State >> 12;
			m_State ^= m_State << 25;
			m_State ^= m_State >> 27;
			return (uint32_t)((m_State * 0x2545F4914F6CDD1Dull) >> 32);
		}

		// [0, 1)
		float Float() { return (float)(Next() >> 8) * (1.0f / 16777216.0f); }

		float Range(float minimum, float maximum) { return minimum + (maximum - minimum) * Float(); }

		// [minimum, maximum]
		int   Int(int minimum, int maximum) { return minimum + (int)(Next() % (uint32_t)(maximum - minimum + 1)); }

		bool  Chance(float probability) { return Float() < probability; }

	private:
		uint64_t m_State;
	};
};
