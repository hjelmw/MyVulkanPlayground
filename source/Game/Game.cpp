#include "Game.hpp"
#include "Random.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm-aabb/AABB.hpp>

#include <GLFW/glfw3.h>
#include <imgui.h>

#include <Managers/InputManager.hpp>
#include <Managers/ModelManager.hpp>
#include <Scene/Environment.hpp>

/*
	Every number that changes how the game plays is in here. Distances are world units and speeds are units per second.
	For a feel of the scale: the plane has a wingspan of about 110, the zeppelin is 1400 long and the player cruises at 1300
*/
namespace NGame
{
	namespace Tuning
	{
		// --- Level ---
		constexpr uint32_t kLevelSeed         = 20240607; // Decides the curve, the enemy waves, the power ups and the clouds
		constexpr float    kTrackLength       = 700000.0f;
		constexpr float    kCruiseSpeed       = 1300.0f;  // The plane never slows down
		constexpr float    kBossTime          = 100.0f;   // Seconds into the level when the zeppelin shows up
		constexpr float    kFirstWaveTime     = 4.0f;
		constexpr float    kLastWaveTime      = 92.0f;

		// --- Player ---
		constexpr float    kHalfWidth         = 1100.0f;  // How far from the line the plane can go
		constexpr float    kHalfHeight        = 380.0f;
		constexpr float    kSwerveSpeed       = 1100.0f;
		constexpr float    kSwerveAcceleration= 7500.0f;
		constexpr float    kClimbSpeed        = 700.0f;
		constexpr float    kClimbAcceleration = 5200.0f;
		constexpr float    kPlayerRadius      = 45.0f;
		constexpr float    kPlayerScale       = 1.25f;
		constexpr int      kStartLives        = 3;
		constexpr float    kInvulnerableTime  = 2.5f;     // After taking a hit
		constexpr float    kFireInterval      = 0.12f;
		constexpr float    kPlayerBulletSpeed = 2300.0f;  // On top of the speed of the plane
		constexpr float    kPlayerBulletLife  = 1.3f;
		constexpr float    kDoubleDamageTime  = 12.0f;

		// --- Enemy planes ---
		constexpr float    kEnemyScale        = 1.7f;
		constexpr float    kEnemyRadius       = 70.0f;
		constexpr int      kEnemyHealth       = 2;
		constexpr float    kEnemyClosingSpeed = 950.0f;   // How fast the player flies up to them
		constexpr float    kEnemySpawnDistance= 4300.0f;  // In front of the player
		constexpr float    kEnemyFireRange    = 3300.0f;
		constexpr float    kEnemyShotInterval = 0.8f;
		constexpr int      kEnemyShots        = 3;
		constexpr float    kEnemyBulletSpeed  = 1100.0f;  // Toward the player, the plane flying into it makes it faster
		constexpr float    kEnemyBulletRadius = 16.0f;

		// --- Zeppelin ---
		constexpr float    kBossHealth        = 150.0f;
		constexpr float    kBossDistance      = 2700.0f;  // Stays this far in front of the player
		constexpr float    kBossEntryExtra    = 5500.0f;  // Starts this much further away and flies in
		constexpr float    kBossEntryTime     = 7.0f;
		constexpr float    kBossHalfLength    = 700.0f;   // The hitbox is an ellipsoid
		constexpr float    kBossHalfWidth     = 175.0f;
		constexpr float    kBossBulletSpeed   = 1000.0f;
		constexpr float    kBossBulletRadius  = 26.0f;
		constexpr float    kBossDeathTime     = 3.4f;

		// --- Pick ups ---
		constexpr float    kPickupRadius      = 55.0f;
		constexpr float    kPickupSpawnDistance = 9000.0f;

		// --- Camera ---
		constexpr float    kCameraBack        = 290.0f;
		constexpr float    kCameraUp          = 95.0f;
		constexpr float    kCameraLookAhead   = 700.0f;
		constexpr float    kCameraFov         = 80.0f;

		// --- Day and night ---
		constexpr float    kDayLength         = 300.0f;   // Seconds for the sun to go all the way around
		constexpr float    kStartTimeOfDay    = 0.82f;    // Sunrise is at 0.75, noon at 1.0 and sunset at 1.25. See SEnvironment::SetTimeOfDay

		// --- Clouds ---
		constexpr float    kCloudViewDistance = 17000.0f;
	}

	using namespace Tuning;

	namespace
	{
		float Approach(float value, float target, float maximumChange)
		{
			if (value < target)
				return std::min(value + maximumChange, target);
			return std::max(value - maximumChange, target);
		}

		float SmoothStep01(float x)
		{
			x = glm::clamp(x, 0.0f, 1.0f);
			return x * x * (3.0f - 2.0f * x);
		}

		// Does the segment from a to b come within radius of the center
		bool SegmentHitsSphere(const glm::vec3& a, const glm::vec3& b, const glm::vec3& center, float radius)
		{
			const glm::vec3 segment = b - a;
			const float     lengthSquared = glm::dot(segment, segment);
			float t = lengthSquared > 1e-6f ? glm::dot(center - a, segment) / lengthSquared : 0.0f;
			t = glm::clamp(t, 0.0f, 1.0f);
			const glm::vec3 closest = a + segment * t;
			return glm::dot(closest - center, closest - center) <= radius * radius;
		}

		ImU32 Color(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
	}

	// -------------------------------------------------------------------------------------------------------------------------
	// Setup
	// -------------------------------------------------------------------------------------------------------------------------

	void CGame::ParseCommandLine(int argc, char** argv)
	{
		for (int i = 1; i < argc; i++)
		{
			if (std::strcmp(argv[i], "--game-time") == 0 && i + 1 < argc)
				m_StartTime = (float)std::atof(argv[++i]);
			else if (std::strcmp(argv[i], "--god") == 0)
				m_God = true;
			else if (std::strcmp(argv[i], "--free-camera") == 0)
				m_FreeCamera = true;
		}
	}

	void CGame::RegisterModels(NVulkanEngine::CVulkanGraphicsEngine& engine)
	{
		NVulkanEngine::CModelManager* modelManager = engine.GetModelManager();

		auto add = [&](const char* path)
		{
			engine.AddModelFromFilepath(path);
			engine.PushModel();
		};

		m_ModelIndices.m_PlayerPlane = modelManager->GetCurrentModelIndex();
		add("models/game/PlayerPlane.obj");
		m_ModelIndices.m_PlayerPropeller = modelManager->GetCurrentModelIndex();
		add("models/game/Propeller.obj");

		m_ModelIndices.m_EnemyPlanes = modelManager->GetCurrentModelIndex();
		for (int i = 0; i < s_NumEnemies; i++)
		{
			add("models/game/EnemyPlane.obj");
			add("models/game/Propeller.obj");
		}

		m_ModelIndices.m_PlayerBullets = modelManager->GetCurrentModelIndex();
		for (int i = 0; i < s_NumPlayerBullets; i++)
			add("models/game/PlayerBullet.obj");

		m_ModelIndices.m_EnemyBullets = modelManager->GetCurrentModelIndex();
		for (int i = 0; i < s_NumEnemyBullets; i++)
			add("models/game/EnemyBullet.obj");

		m_ModelIndices.m_DoubleDamage = modelManager->GetCurrentModelIndex();
		for (int i = 0; i < s_NumPickups; i++)
			add("models/game/PowerCrate.obj");

		m_ModelIndices.m_Bombs = modelManager->GetCurrentModelIndex();
		for (int i = 0; i < s_NumPickups; i++)
			add("models/game/Mine.obj");

		m_ModelIndices.m_Explosions = modelManager->GetCurrentModelIndex();
		for (int i = 0; i < s_NumExplosions; i++)
			add("models/game/Blast.obj");

		m_ModelIndices.m_Zeppelin = modelManager->GetCurrentModelIndex();
		add("models/game/Zeppelin.obj");
	}

	void CGame::Start(NVulkanEngine::CVulkanGraphicsEngine& engine)
	{
		m_Engine = &engine;
		NVulkanEngine::CModelManager* modelManager = engine.GetModelManager();

		auto find = [&](uint32_t index) { return modelManager->GetModel(index); };

		m_PlayerPlane     = find(m_ModelIndices.m_PlayerPlane);
		m_PlayerPropeller = find(m_ModelIndices.m_PlayerPropeller);
		for (int i = 0; i < s_NumEnemies; i++)
		{
			m_EnemyPlanes[i]     = find(m_ModelIndices.m_EnemyPlanes + 2 * i);
			m_EnemyPropellers[i] = find(m_ModelIndices.m_EnemyPlanes + 2 * i + 1);
		}
		for (int i = 0; i < s_NumPlayerBullets; i++) m_PlayerBulletModels[i] = find(m_ModelIndices.m_PlayerBullets + i);
		for (int i = 0; i < s_NumEnemyBullets;  i++) m_EnemyBulletModels[i]  = find(m_ModelIndices.m_EnemyBullets + i);
		for (int i = 0; i < s_NumPickups; i++)
		{
			m_DoubleDamageModels[i] = find(m_ModelIndices.m_DoubleDamage + i);
			m_BombModels[i]         = find(m_ModelIndices.m_Bombs + i);
		}
		for (int i = 0; i < s_NumExplosions; i++) m_ExplosionModels[i] = find(m_ModelIndices.m_Explosions + i);
		m_ZeppelinModel = find(m_ModelIndices.m_Zeppelin);

		GenerateLevel();
		StartRun();

		// Jump ahead in the level, for testing the later parts. Nothing can hurt the player on the way there
		if (m_StartTime > 0.0f)
		{
			const bool wasGod = m_God;
			m_God = true;
			for (float time = 0.0f; time < m_StartTime; time += 1.0f / 30.0f)
			{
				const float step = 1.0f / 30.0f;
				UpdatePlayer(step);
				UpdateSpawns();
				UpdateEnemies(step);
				UpdateBoss(step);
				UpdateBullets(step);
				UpdatePickups(step);
				UpdateExplosions(step);
				m_LevelTime += step;
				m_DayTime   += step;
			}
			m_God = wasGod;
		}

		m_Engine->GetInputManager()->SetExternalCamera(!m_FreeCamera);
		m_Started = true;
	}

	void CGame::GenerateLevel()
	{
		CRandom random(kLevelSeed);

		m_Track.Generate(kLevelSeed, kTrackLength);

		// --- Enemy waves: one to three planes every five seconds or so, coming in from alternating sides ---
		m_EnemySpawns.clear();
		float waveTime = kFirstWaveTime;
		int   waveIndex = 0;
		while (waveTime < kLastWaveTime)
		{
			const float roll  = random.Float();
			const int   count = roll < 0.5f ? 1 : (roll < 0.85f ? 2 : 3);
			const float side  = (waveIndex % 2 == 0) ? 1.0f : -1.0f;

			for (int i = 0; i < count; i++)
			{
				SEnemySpawn spawn;
				spawn.m_Time       = waveTime + i * 0.9f;
				const float planeSide = (count == 2 && i == 1) ? -side : side;
				spawn.m_StartU     = planeSide * random.Range(2300.0f, 3300.0f);
				spawn.m_EndU       = random.Range(-900.0f, 900.0f);
				spawn.m_BaseHeight = random.Range(-260.0f, 260.0f);
				m_EnemySpawns.push_back(spawn);
			}

			waveTime += random.Range(4.4f, 6.2f);
			waveIndex++;
		}
		std::sort(m_EnemySpawns.begin(), m_EnemySpawns.end(), [](const SEnemySpawn& a, const SEnemySpawn& b) { return a.m_Time < b.m_Time; });

		// --- Power ups and mines. Mines come in rows of three with one gap, so there is always a way through ---
		m_PickupSpawns.clear();
		float along = 5500.0f;
		while (along < kTrackLength - 20000.0f)
		{
			if (random.Chance(0.5f))
			{
				SPickupSpawn crate;
				crate.m_Along  = along;
				crate.m_Right  = random.Range(-900.0f, 900.0f);
				crate.m_Height = random.Range(-250.0f, 250.0f);
				crate.m_Type   = EPickupType::DoubleDamage;
				m_PickupSpawns.push_back(crate);
			}
			else
			{
				const int gap = random.Int(0, 2);
				for (int lane = 0; lane < 3; lane++)
				{
					if (lane == gap)
						continue;

					SPickupSpawn mine;
					mine.m_Along  = along;
					mine.m_Right  = (lane - 1) * 650.0f + random.Range(-80.0f, 80.0f);
					mine.m_Height = random.Range(-120.0f, 120.0f);
					mine.m_Type   = EPickupType::Bomb;
					m_PickupSpawns.push_back(mine);
				}
			}
			along += random.Range(4200.0f, 6800.0f);
		}

		// --- Clouds. A volume every so often, now and then a big one, scattered around the line and a bit above and below it ---
		m_Clouds.clear();
		for (float cloudAlong = 3000.0f; cloudAlong < kTrackLength; cloudAlong += random.Range(1100.0f, 2300.0f))
		{
			SCloudCluster cloud;
			const bool big = random.Chance(0.2f);
			cloud.m_Radius   = big ? random.Range(1300.0f, 1900.0f) : random.Range(600.0f, 1100.0f);
			cloud.m_Position = glm::vec3(cloudAlong, random.Range(-1300.0f, 1300.0f), random.Range(-500.0f, 350.0f));
			m_Clouds.push_back(cloud);
		}
	}

	void CGame::StartRun()
	{
		m_State       = EGameState::Playing;
		m_LevelTime   = 0.0f;
		m_DayTime     = 0.0f;
		m_Score       = 0;
		m_Lives       = kStartLives;

		m_PlayerAlong    = 0.0f;
		m_PlayerRight    = 0.0f;
		m_PlayerHeight   = 0.0f;
		m_PlayerVelRight = 0.0f;
		m_PlayerVelUp    = 0.0f;
		m_PlayerBank     = 0.0f;
		m_PlayerPitch    = 0.0f;
		m_PlayerAlive    = true;
		m_Invulnerable   = 0.0f;
		m_DoubleDamage   = 0.0f;
		m_FireCooldown   = 0.0f;
		m_ShakeTime      = 0.0f;
		m_HitFlash       = 0.0f;
		m_MessageTime    = 0.0f;
		m_PickupFlash    = 0.0f;

		m_CameraRight    = 0.0f;
		m_CameraHeight   = 0.0f;
		m_CameraRoll     = 0.0f;

		m_NextEnemySpawn = 0;
		for (SPickupSpawn& spawn : m_PickupSpawns)
			spawn.m_Spawned = false;

		for (SBullet&    bullet    : m_PlayerBullets) bullet.m_Active    = false;
		for (SBullet&    bullet    : m_EnemyBullets)  bullet.m_Active    = false;
		for (SEnemy&     enemy     : m_Enemies)       enemy.m_Active     = false;
		for (SPickup&    pickup    : m_Pickups)       pickup.m_Active    = false;
		for (SExplosion& explosion : m_Explosions)    explosion.m_Active = false;
		m_Boss = SBoss{};
	}

	float CGame::RandomFloat()
	{
		// Cheap hash, this is only for effects that do not have to be the same every time
		m_RandomCounter = m_RandomCounter * 1664525u + 1013904223u;
		return (float)(m_RandomCounter >> 8) * (1.0f / 16777216.0f);
	}

	glm::vec3 CGame::PlayerVelocity() const
	{
		return glm::vec3(kCruiseSpeed, m_PlayerVelRight, m_PlayerVelUp);
	}

	// -------------------------------------------------------------------------------------------------------------------------
	// Every frame
	// -------------------------------------------------------------------------------------------------------------------------

	void CGame::Update(float deltaTime)
	{
		if (!m_Started)
			return;

		deltaTime = glm::clamp(deltaTime, 0.0f, 0.05f);

		ReadInput(deltaTime);

		// Hold N to watch the day and night go by faster
		NVulkanEngine::CInputManager* input = m_Engine->GetInputManager();
		const float timeScale = input->IsKeyDown(GLFW_KEY_N) ? 20.0f : 1.0f;

		UpdatePlayer(deltaTime);
		UpdateSpawns();
		UpdateEnemies(deltaTime);
		UpdateBoss(deltaTime);
		UpdateBullets(deltaTime);
		UpdatePickups(deltaTime);
		UpdateExplosions(deltaTime);

		if (m_State == EGameState::Playing)
			m_LevelTime += deltaTime;
		m_MessageTime += deltaTime;
		m_DayTime     += deltaTime * timeScale;

		m_Invulnerable = std::max(m_Invulnerable - deltaTime, 0.0f);
		m_DoubleDamage = std::max(m_DoubleDamage - deltaTime, 0.0f);
		m_ShakeTime    = std::max(m_ShakeTime    - deltaTime, 0.0f);
		m_HitFlash     = std::max(m_HitFlash     - deltaTime * 2.0f, 0.0f);
		m_PickupFlash  = std::max(m_PickupFlash  - deltaTime, 0.0f);
		m_Boss.m_FlashTimer = std::max(m_Boss.m_FlashTimer - deltaTime, 0.0f);
		m_PropAngle   += deltaTime * 45.0f;

		UpdateModels(deltaTime);
		UpdateCamera(deltaTime);
		UpdateEnvironment(deltaTime);

		input->ClearKeyPresses();
	}

	void CGame::ReadInput(float deltaTime)
	{
		NVulkanEngine::CInputManager* input = m_Engine->GetInputManager();

		if (input->WasKeyPressed(GLFW_KEY_R))
			StartRun();

		if (input->WasKeyPressed(GLFW_KEY_F2))
		{
			m_FreeCamera = !m_FreeCamera;
			input->SetExternalCamera(!m_FreeCamera);
		}

		// The fly camera uses WASD too, so the plane stays put while it is on
		m_SteerRight = 0.0f;
		m_SteerUp    = 0.0f;
		m_Fire       = false;
		if (!m_FreeCamera)
		{
			if (input->IsKeyDown(GLFW_KEY_D) || input->IsKeyDown(GLFW_KEY_RIGHT)) m_SteerRight += 1.0f;
			if (input->IsKeyDown(GLFW_KEY_A) || input->IsKeyDown(GLFW_KEY_LEFT))  m_SteerRight -= 1.0f;
			if (input->IsKeyDown(GLFW_KEY_W) || input->IsKeyDown(GLFW_KEY_UP))    m_SteerUp    += 1.0f;
			if (input->IsKeyDown(GLFW_KEY_S) || input->IsKeyDown(GLFW_KEY_DOWN))  m_SteerUp    -= 1.0f;
			m_Fire = input->IsKeyDown(GLFW_KEY_SPACE);
		}
	}

	void CGame::UpdatePlayer(float deltaTime)
	{
		// The plane never stops
		m_PlayerAlong += kCruiseSpeed * deltaTime;

		const bool canSteer = m_PlayerAlive && m_State == EGameState::Playing;
		const float steerRight = canSteer ? m_SteerRight : 0.0f;
		const float steerUp    = canSteer ? m_SteerUp    : 0.0f;

		m_PlayerVelRight = Approach(m_PlayerVelRight, steerRight * kSwerveSpeed, kSwerveAcceleration * deltaTime);
		m_PlayerVelUp    = Approach(m_PlayerVelUp,    steerUp    * kClimbSpeed,  kClimbAcceleration  * deltaTime);

		m_PlayerRight  += m_PlayerVelRight * deltaTime;
		m_PlayerHeight += m_PlayerVelUp    * deltaTime;

		if (std::fabs(m_PlayerRight) > kHalfWidth)
		{
			m_PlayerRight    = glm::clamp(m_PlayerRight, -kHalfWidth, kHalfWidth);
			m_PlayerVelRight = 0.0f;
		}
		if (std::fabs(m_PlayerHeight) > kHalfHeight)
		{
			m_PlayerHeight = glm::clamp(m_PlayerHeight, -kHalfHeight, kHalfHeight);
			m_PlayerVelUp  = 0.0f;
		}

		// Lean into the turns
		const float smoothing = std::min(deltaTime * 8.0f, 1.0f);
		m_PlayerBank  += (-m_PlayerVelRight / kSwerveSpeed * 0.65f - m_PlayerBank)  * smoothing;
		m_PlayerPitch += ( m_PlayerVelUp    / kClimbSpeed  * 0.30f - m_PlayerPitch) * smoothing;

		m_FireCooldown -= deltaTime;
		if (canSteer && m_Fire && m_FireCooldown <= 0.0f)
		{
			FirePlayerBullets();
			m_FireCooldown = kFireInterval;
		}
	}

	void CGame::FirePlayerBullets()
	{
		const bool  doubleDamage = m_DoubleDamage > 0.0f;
		const float gunOffsets[2] = { -17.0f * kPlayerScale, 17.0f * kPlayerScale };

		for (float gunOffset : gunOffsets)
		{
			for (SBullet& bullet : m_PlayerBullets)
			{
				if (bullet.m_Active)
					continue;

				bullet.m_Active           = true;
				bullet.m_FromPlayer       = true;
				bullet.m_Position         = PlayerPosition() + glm::vec3(60.0f, gunOffset, -4.0f);
				bullet.m_PreviousPosition = bullet.m_Position;
				bullet.m_Velocity         = glm::vec3(kCruiseSpeed + kPlayerBulletSpeed, 0.0f, 0.0f);
				bullet.m_Age              = 0.0f;
				bullet.m_Lifetime         = kPlayerBulletLife;
				bullet.m_Radius           = doubleDamage ? 26.0f : 14.0f;
				bullet.m_Damage           = doubleDamage ? 2.0f : 1.0f;
				bullet.m_Scale            = doubleDamage ? 1.9f : 1.0f;
				break;
			}
		}
	}

	void CGame::FireEnemyBullet(const glm::vec3& from, const glm::vec3& velocity, float radius, float scale, float lifetime)
	{
		for (SBullet& bullet : m_EnemyBullets)
		{
			if (bullet.m_Active)
				continue;

			bullet.m_Active           = true;
			bullet.m_FromPlayer       = false;
			bullet.m_Position         = from;
			bullet.m_PreviousPosition = from;
			bullet.m_Velocity         = velocity;
			bullet.m_Age              = 0.0f;
			bullet.m_Lifetime         = lifetime;
			bullet.m_Radius           = radius;
			bullet.m_Damage           = 1.0f;
			bullet.m_Scale            = scale;
			return;
		}
	}

	// The velocity for a bullet that is shot from 'from' at the speed given, toward where the player is going to be.
	// Lead is 0 to aim at where the player is now and 1 for where the player ends up if it keeps its current speed
	glm::vec3 CGame::AimAtPlayer(const glm::vec3& from, float bulletSpeed, float lead, float inaccuracy)
	{
		const glm::vec3 playerPosition = PlayerPosition();
		const float     timeToHit      = glm::length(playerPosition - from) / (bulletSpeed + kCruiseSpeed);

		glm::vec3 target = playerPosition + PlayerVelocity() * timeToHit * lead;
		target.y += RandomRange(-inaccuracy, inaccuracy);
		target.z += RandomRange(-inaccuracy, inaccuracy);

		return glm::normalize(target - from) * bulletSpeed;
	}

	void CGame::UpdateSpawns()
	{
		if (m_State != EGameState::Playing)
			return;

		// Enemy planes, from the list the level made
		while (!m_Boss.m_Spawned && m_NextEnemySpawn < m_EnemySpawns.size() && m_EnemySpawns[m_NextEnemySpawn].m_Time <= m_LevelTime)
		{
			const SEnemySpawn& spawn = m_EnemySpawns[m_NextEnemySpawn++];

			for (SEnemy& enemy : m_Enemies)
			{
				if (enemy.m_Active)
					continue;

				enemy = SEnemy{};
				enemy.m_Active     = true;
				enemy.m_Position   = glm::vec3(m_PlayerAlong + kEnemySpawnDistance, spawn.m_StartU, spawn.m_BaseHeight);
				enemy.m_StartU     = spawn.m_StartU;
				enemy.m_EndU       = spawn.m_EndU;
				enemy.m_BaseHeight = spawn.m_BaseHeight;
				enemy.m_FlightTime = kEnemySpawnDistance / kEnemyClosingSpeed;
				enemy.m_SwayPhase  = RandomRange(0.0f, glm::two_pi<float>());
				enemy.m_FireTimer  = 0.4f;
				enemy.m_Health     = kEnemyHealth;
				break;
			}
		}

		if (!m_Boss.m_Spawned && m_LevelTime >= kBossTime)
			StartBossFight();

		// Power ups and mines, they are placed along the line and get a model when they come into view
		for (SPickupSpawn& spawn : m_PickupSpawns)
		{
			if (spawn.m_Spawned)
				continue;
			if (spawn.m_Along - m_PlayerAlong > kPickupSpawnDistance)
				break; // The list is sorted along the line

			if (spawn.m_Along < m_PlayerAlong)
			{
				spawn.m_Spawned = true; // Already flown past, only happens when skipping ahead
				continue;
			}

			for (SPickup& pickup : m_Pickups)
			{
				if (pickup.m_Active)
					continue;

				pickup.m_Active   = true;
				pickup.m_Type     = spawn.m_Type;
				pickup.m_Position = glm::vec3(spawn.m_Along, spawn.m_Right, spawn.m_Height);
				pickup.m_Spin     = 0.0f;
				spawn.m_Spawned   = true;
				break;
			}

			if (!spawn.m_Spawned)
				break; // No free slot, try again next frame
		}
	}

	void CGame::UpdateEnemies(float deltaTime)
	{
		for (SEnemy& enemy : m_Enemies)
		{
			if (!enemy.m_Active)
				continue;

			enemy.m_Age += deltaTime;
			enemy.m_PropAngle += deltaTime * 50.0f;

			const glm::vec3 previousPosition = enemy.m_Position;

			// Slow along the line, so the player catches up with it, while it crosses over to its lane
			const float flight = SmoothStep01(enemy.m_Age / enemy.m_FlightTime);
			enemy.m_Position.x += (kCruiseSpeed - kEnemyClosingSpeed) * deltaTime;
			enemy.m_Position.y  = glm::mix(enemy.m_StartU, enemy.m_EndU, flight);
			enemy.m_Position.z  = enemy.m_BaseHeight + 70.0f * std::sin(enemy.m_Age * 1.9f + enemy.m_SwayPhase);

			if (deltaTime > 0.0f)
				enemy.m_Velocity = (enemy.m_Position - previousPosition) / deltaTime;

			// Shoot a few times while in range
			enemy.m_FireTimer -= deltaTime;
			const float distance = enemy.m_Position.x - m_PlayerAlong;
			if (m_PlayerAlive && m_State == EGameState::Playing && distance < kEnemyFireRange && distance > 600.0f
				&& enemy.m_ShotsFired < kEnemyShots && enemy.m_FireTimer <= 0.0f)
			{
				const glm::vec3 muzzle = enemy.m_Position + glm::vec3(-90.0f, 0.0f, 0.0f);
				FireEnemyBullet(muzzle, AimAtPlayer(muzzle, kEnemyBulletSpeed, 0.55f, 60.0f), kEnemyBulletRadius, 1.4f, 5.0f);
				enemy.m_ShotsFired++;
				enemy.m_FireTimer = kEnemyShotInterval;
			}

			// Flying into the plane hurts both
			if (m_PlayerAlive && glm::length(enemy.m_Position - PlayerPosition()) < kEnemyRadius + kPlayerRadius)
			{
				HurtPlayer(enemy.m_Position);
				KillEnemy(enemy);
				continue;
			}

			if (enemy.m_Position.x < m_PlayerAlong - 700.0f)
				enemy.m_Active = false;
		}
	}

	void CGame::KillEnemy(SEnemy& enemy)
	{
		enemy.m_Active = false;
		AddExplosion(enemy.m_Position, 150.0f, 0.8f);
		m_Score += 100;
	}

	void CGame::StartBossFight()
	{
		m_Boss = SBoss{};
		m_Boss.m_Spawned     = true;
		m_Boss.m_Health      = kBossHealth;
		m_Boss.m_MaxHealth   = kBossHealth;
		m_Boss.m_FanTimer    = 2.0f;
		m_Boss.m_WallTimer   = 5.5f;
		m_Boss.m_SpiralTimer = 8.0f;
		m_Boss.m_Position    = glm::vec3(m_PlayerAlong + kBossDistance + kBossEntryExtra, 0.0f, 0.0f);
	}

	void CGame::UpdateBoss(float deltaTime)
	{
		if (!m_Boss.m_Spawned)
			return;

		SBoss& boss = m_Boss;
		boss.m_Age += deltaTime;

		const float entry = SmoothStep01(boss.m_Age / kBossEntryTime);
		boss.m_Position.x = m_PlayerAlong + kBossDistance + (1.0f - entry) * kBossEntryExtra;
		boss.m_Position.y = 650.0f * std::sin(boss.m_Age * 0.42f) * entry;
		boss.m_Position.z = (60.0f * std::sin(boss.m_Age * 0.9f) + 40.0f) * entry;

		if (boss.m_Defeated)
		{
			// Blows up piece by piece. The player cannot lose anymore
			const float previousTimer = boss.m_DeathTimer;
			boss.m_DeathTimer += deltaTime;

			if (boss.m_DeathTimer < kBossDeathTime && (int)(boss.m_DeathTimer / 0.16f) != (int)(previousTimer / 0.16f))
			{
				const glm::vec3 spot = boss.m_Position + glm::vec3(RandomRange(-650.0f, 650.0f), RandomRange(-150.0f, 150.0f), RandomRange(-150.0f, 150.0f));
				AddExplosion(spot, RandomRange(150.0f, 280.0f), 0.7f);
			}

			if (boss.m_DeathTimer >= kBossDeathTime && m_State == EGameState::Playing)
			{
				AddExplosion(boss.m_Position, 600.0f, 1.2f);
				m_Score += m_Lives * 1000; // Bonus for the lives left
				m_State = EGameState::Victory;
				m_MessageTime = 0.0f;
			}
			return;
		}

		if (entry < 1.0f || !m_PlayerAlive || m_State != EGameState::Playing)
			return;

		// The fewer hit points are left the more it throws at the player
		const float healthLeft = boss.m_Health / boss.m_MaxHealth;
		const int   phase      = healthLeft > 0.66f ? 0 : (healthLeft > 0.33f ? 1 : 2);

		const glm::vec3 muzzle = boss.m_Position + glm::vec3(-(kBossHalfLength + 30.0f), 0.0f, 0.0f);

		// A few shots at the player
		boss.m_FanTimer -= deltaTime;
		if (boss.m_FanTimer <= 0.0f)
		{
			boss.m_FanTimer = phase == 2 ? 1.6f : 2.3f;
			const glm::vec3 aim = AimAtPlayer(muzzle, kBossBulletSpeed, 0.35f, 0.0f);
			for (int i = -2; i <= 2; i++)
			{
				glm::vec3 direction = glm::normalize(aim);
				direction.y += i * 0.10f;
				FireEnemyBullet(muzzle, glm::normalize(direction) * kBossBulletSpeed, kBossBulletRadius, 2.0f, 6.0f);
			}
		}

		// A row of shots across the whole width with a gap to fly through
		boss.m_WallTimer -= deltaTime;
		if (boss.m_WallTimer <= 0.0f)
		{
			boss.m_WallTimer = phase == 0 ? 8.0f : (phase == 1 ? 6.5f : 5.0f);
			const int   gap    = (int)(RandomFloat() * 8.0f); // Slots gap and gap + 1 stay empty
			const float height = m_PlayerHeight + RandomRange(-50.0f, 50.0f);
			for (int slot = 0; slot < 9; slot++)
			{
				if (slot == gap || slot == gap + 1)
					continue;

				const glm::vec3 from(muzzle.x, -1100.0f + slot * 275.0f, height);
				FireEnemyBullet(from, glm::vec3(-kBossBulletSpeed, 0.0f, 0.0f), kBossBulletRadius, 2.0f, 6.0f);
			}
		}

		// A twisting spray from the second phase on
		if (phase >= 1)
		{
			boss.m_SpiralTimer -= deltaTime;
			if (boss.m_SpiralTimer <= 0.0f && boss.m_SpiralShots == 0)
			{
				boss.m_SpiralTimer = phase == 1 ? 8.0f : 6.0f;
				boss.m_SpiralShots = 26;
				boss.m_SpiralAngle = RandomRange(0.0f, glm::two_pi<float>());
				boss.m_SpiralDelay = 0.0f;
			}

			if (boss.m_SpiralShots > 0)
			{
				boss.m_SpiralDelay -= deltaTime;
				if (boss.m_SpiralDelay <= 0.0f)
				{
					boss.m_SpiralDelay = 0.075f;
					boss.m_SpiralAngle += 0.62f;
					boss.m_SpiralShots--;

					const float cone = 0.10f + 0.14f * (0.5f + 0.5f * std::sin((float)boss.m_SpiralShots * 0.45f));
					glm::vec3 direction = glm::normalize(AimAtPlayer(muzzle, 1.0f, 0.0f, 0.0f));
					direction.y += std::cos(boss.m_SpiralAngle) * cone;
					direction.z += std::sin(boss.m_SpiralAngle) * cone;
					FireEnemyBullet(muzzle, glm::normalize(direction) * (kBossBulletSpeed * 0.9f), kBossBulletRadius * 0.8f, 1.6f, 6.0f);
				}
			}
		}
	}

	void CGame::DamageBoss(float damage, const glm::vec3& hitPosition)
	{
		if (m_Boss.m_Defeated)
			return;

		m_Boss.m_Health -= damage;
		m_Boss.m_FlashTimer = 0.08f;
		m_Score += 5;
		AddExplosion(hitPosition, 45.0f, 0.3f);

		if (m_Boss.m_Health <= 0.0f)
		{
			m_Boss.m_Health   = 0.0f;
			m_Boss.m_Defeated = true;
			m_Score += 5000;
		}
	}

	void CGame::UpdateBullets(float deltaTime)
	{
		const glm::vec3 playerPosition = PlayerPosition();

		for (SBullet& bullet : m_PlayerBullets)
		{
			if (!bullet.m_Active)
				continue;

			bullet.m_PreviousPosition = bullet.m_Position;
			bullet.m_Position        += bullet.m_Velocity * deltaTime;
			bullet.m_Age             += deltaTime;
			if (bullet.m_Age >= bullet.m_Lifetime)
			{
				bullet.m_Active = false;
				continue;
			}

			for (SEnemy& enemy : m_Enemies)
			{
				if (!enemy.m_Active || !SegmentHitsSphere(bullet.m_PreviousPosition, bullet.m_Position, enemy.m_Position, kEnemyRadius + bullet.m_Radius))
					continue;

				bullet.m_Active = false;
				enemy.m_Health -= (int)bullet.m_Damage;
				if (enemy.m_Health <= 0)
					KillEnemy(enemy);
				else
					AddExplosion(bullet.m_Position, 50.0f, 0.3f);
				break;
			}
			if (!bullet.m_Active)
				continue;

			// The zeppelin is big and the bullets are fast, so check along the way and not just at the end
			if (m_Boss.m_Spawned && !m_Boss.m_Defeated)
			{
				for (int check = 0; check < 3; check++)
				{
					const glm::vec3 point = glm::mix(bullet.m_PreviousPosition, bullet.m_Position, check * 0.5f);
					const glm::vec3 offset = point - m_Boss.m_Position;
					const float a = offset.x / (kBossHalfLength + bullet.m_Radius);
					const float b = offset.y / (kBossHalfWidth  + bullet.m_Radius);
					const float c = offset.z / (kBossHalfWidth  + bullet.m_Radius);
					if (a * a + b * b + c * c < 1.0f)
					{
						bullet.m_Active = false;
						DamageBoss(bullet.m_Damage, point);
						break;
					}
				}
			}
			if (!bullet.m_Active)
				continue;

			// Mines can be shot
			for (SPickup& pickup : m_Pickups)
			{
				if (pickup.m_Active && pickup.m_Type == EPickupType::Bomb
					&& SegmentHitsSphere(bullet.m_PreviousPosition, bullet.m_Position, pickup.m_Position, kPickupRadius + bullet.m_Radius))
				{
					pickup.m_Active = false;
					bullet.m_Active = false;
					AddExplosion(pickup.m_Position, 200.0f, 0.7f);
					m_Score += 25;
					break;
				}
			}
		}

		for (SBullet& bullet : m_EnemyBullets)
		{
			if (!bullet.m_Active)
				continue;

			bullet.m_PreviousPosition = bullet.m_Position;
			bullet.m_Position        += bullet.m_Velocity * deltaTime;
			bullet.m_Age             += deltaTime;
			if (bullet.m_Age >= bullet.m_Lifetime || bullet.m_Position.x < m_PlayerAlong - 900.0f)
			{
				bullet.m_Active = false;
				continue;
			}

			if (m_PlayerAlive && SegmentHitsSphere(bullet.m_PreviousPosition, bullet.m_Position, playerPosition, kPlayerRadius + bullet.m_Radius))
			{
				bullet.m_Active = false;
				HurtPlayer(bullet.m_Position);
			}
		}
	}

	void CGame::HurtPlayer(const glm::vec3& hitPosition)
	{
		if (!m_PlayerAlive || m_State != EGameState::Playing || m_God || m_Invulnerable > 0.0f)
			return;

		m_Lives--;
		m_Invulnerable = kInvulnerableTime;
		m_ShakeTime    = 0.5f;
		m_HitFlash     = 1.0f;
		AddExplosion(hitPosition, 90.0f, 0.5f);

		if (m_Lives <= 0)
		{
			m_PlayerAlive = false;
			m_State       = EGameState::GameOver;
			m_MessageTime = 0.0f;
			AddExplosion(PlayerPosition(), 320.0f, 1.1f);
		}
	}

	void CGame::UpdatePickups(float deltaTime)
	{
		for (SPickup& pickup : m_Pickups)
		{
			if (!pickup.m_Active)
				continue;

			pickup.m_Spin += deltaTime * (pickup.m_Type == EPickupType::DoubleDamage ? 2.4f : 0.9f);

			if (pickup.m_Position.x < m_PlayerAlong - 500.0f)
			{
				pickup.m_Active = false;
				continue;
			}

			if (m_PlayerAlive && glm::length(pickup.m_Position - PlayerPosition()) < kPickupRadius + kPlayerRadius)
				CollectPickup(pickup);
		}
	}

	void CGame::CollectPickup(SPickup& pickup)
	{
		pickup.m_Active = false;

		if (pickup.m_Type == EPickupType::DoubleDamage)
		{
			m_DoubleDamage    = kDoubleDamageTime;
			m_PickupFlash     = 1.6f;
			m_PickupFlashKind = 0;
			m_Score          += 50;
		}
		else
		{
			m_PickupFlash     = 1.6f;
			m_PickupFlashKind = 1;
			AddExplosion(pickup.m_Position, 260.0f, 0.8f);
			HurtPlayer(pickup.m_Position);
		}
	}

	void CGame::AddExplosion(const glm::vec3& position, float radius, float duration)
	{
		SExplosion* slot = nullptr;
		for (SExplosion& explosion : m_Explosions)
		{
			if (!explosion.m_Active)
			{
				slot = &explosion;
				break;
			}
			if (!slot || explosion.m_Age / explosion.m_Duration > slot->m_Age / slot->m_Duration)
				slot = &explosion; // All busy, replace the one that is furthest along
		}

		slot->m_Active   = true;
		slot->m_Position = position;
		slot->m_Age      = 0.0f;
		slot->m_Duration = duration;
		slot->m_Radius   = radius;
	}

	void CGame::UpdateExplosions(float deltaTime)
	{
		for (SExplosion& explosion : m_Explosions)
		{
			if (!explosion.m_Active)
				continue;

			explosion.m_Age += deltaTime;
			if (explosion.m_Age >= explosion.m_Duration)
				explosion.m_Active = false;
		}
	}

	// -------------------------------------------------------------------------------------------------------------------------
	// Putting it on screen
	// -------------------------------------------------------------------------------------------------------------------------

	glm::mat4 CGame::PlaceModel(const glm::vec3& trackPosition, const glm::vec3& trackDirection, float rollRadians, float scale, glm::mat4* unscaledOut) const
	{
		const glm::vec3 worldPosition = m_Track.ToWorld(trackPosition);
		const glm::vec3 forward = glm::normalize(m_Track.DirectionToWorld(trackPosition.x, trackDirection));

		glm::vec3 right = glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f));
		right = glm::length(right) > 1e-4f ? glm::normalize(right) : glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 up = glm::cross(right, forward);

		const float cosRoll = std::cos(rollRadians);
		const float sinRoll = std::sin(rollRadians);

		// The models point down -Z, so the third axis is backward
		glm::mat4 placement(1.0f);
		placement[0] = glm::vec4(right * cosRoll + up * sinRoll, 0.0f);
		placement[1] = glm::vec4(-right * sinRoll + up * cosRoll, 0.0f);
		placement[2] = glm::vec4(-forward, 0.0f);
		placement[3] = glm::vec4(worldPosition, 1.0f);

		if (unscaledOut)
			*unscaledOut = placement;

		return placement * glm::scale(glm::mat4(1.0f), glm::vec3(scale));
	}

	void CGame::ShowModel(NVulkanEngine::CModel* model, const glm::mat4& transform, bool visible)
	{
		model->SetTransform(transform);
		model->SetVisible(visible);
	}

	void CGame::UpdateModels(float deltaTime)
	{
		// --- Player ---
		{
			const bool blinkVisible = m_Invulnerable <= 0.0f || std::fmod(m_Invulnerable * 10.0f, 1.0f) < 0.6f;
			const bool visible      = m_PlayerAlive && blinkVisible;

			const glm::vec3 direction = glm::normalize(glm::vec3(kCruiseSpeed, m_PlayerVelRight * 0.5f, m_PlayerVelUp * 0.5f));

			glm::mat4 unscaled(1.0f);
			const glm::mat4 plane = PlaceModel(PlayerPosition(), direction, m_PlayerBank, kPlayerScale, &unscaled);
			ShowModel(m_PlayerPlane, plane, visible);

			const glm::mat4 propeller = unscaled
				* glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -35.0f * kPlayerScale))
				* glm::rotate(glm::mat4(1.0f), m_PropAngle, glm::vec3(0.0f, 0.0f, 1.0f))
				* glm::scale(glm::mat4(1.0f), glm::vec3(kPlayerScale));
			ShowModel(m_PlayerPropeller, propeller, visible);
		}

		// --- Enemy planes. They face the player ---
		for (int i = 0; i < s_NumEnemies; i++)
		{
			const SEnemy& enemy = m_Enemies[i];
			if (!enemy.m_Active)
			{
				m_EnemyPlanes[i]->SetVisible(false);
				m_EnemyPropellers[i]->SetVisible(false);
				continue;
			}

			const glm::vec3 toPlayer = PlayerPosition() - enemy.m_Position;
			const glm::vec3 direction = glm::length(toPlayer) > 1.0f ? glm::normalize(toPlayer) : glm::vec3(-1.0f, 0.0f, 0.0f);
			const float     bank      = glm::clamp(enemy.m_Velocity.y / 900.0f, -1.0f, 1.0f) * 0.8f;

			glm::mat4 unscaled(1.0f);
			ShowModel(m_EnemyPlanes[i], PlaceModel(enemy.m_Position, direction, bank, kEnemyScale, &unscaled));

			const glm::mat4 propeller = unscaled
				* glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -35.0f * kEnemyScale))
				* glm::rotate(glm::mat4(1.0f), enemy.m_PropAngle, glm::vec3(0.0f, 0.0f, 1.0f))
				* glm::scale(glm::mat4(1.0f), glm::vec3(kEnemyScale));
			ShowModel(m_EnemyPropellers[i], propeller);
		}

		// --- Bullets ---
		for (int i = 0; i < s_NumPlayerBullets; i++)
		{
			const SBullet& bullet = m_PlayerBullets[i];
			if (!bullet.m_Active) { m_PlayerBulletModels[i]->SetVisible(false); continue; }
			ShowModel(m_PlayerBulletModels[i], PlaceModel(bullet.m_Position, glm::normalize(bullet.m_Velocity), 0.0f, bullet.m_Scale));
		}
		for (int i = 0; i < s_NumEnemyBullets; i++)
		{
			const SBullet& bullet = m_EnemyBullets[i];
			if (!bullet.m_Active) { m_EnemyBulletModels[i]->SetVisible(false); continue; }
			ShowModel(m_EnemyBulletModels[i], PlaceModel(bullet.m_Position, glm::normalize(bullet.m_Velocity), 0.0f, bullet.m_Scale));
		}

		// --- Power ups and mines. Each pick up slot has a model of both kinds, only one is shown ---
		for (int i = 0; i < s_NumPickups; i++)
		{
			const SPickup& pickup = m_Pickups[i];
			const bool isCrate = pickup.m_Active && pickup.m_Type == EPickupType::DoubleDamage;
			const bool isBomb  = pickup.m_Active && pickup.m_Type == EPickupType::Bomb;

			if (isCrate)
			{
				glm::mat4 unscaled(1.0f);
				PlaceModel(pickup.m_Position, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f, 1.0f, &unscaled);
				ShowModel(m_DoubleDamageModels[i], unscaled * glm::rotate(glm::mat4(1.0f), pickup.m_Spin, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::scale(glm::mat4(1.0f), glm::vec3(1.25f)));
			}
			else
			{
				m_DoubleDamageModels[i]->SetVisible(false);
			}

			if (isBomb)
			{
				glm::mat4 unscaled(1.0f);
				PlaceModel(pickup.m_Position, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f, 1.0f, &unscaled);
				ShowModel(m_BombModels[i], unscaled
					* glm::rotate(glm::mat4(1.0f), pickup.m_Spin, glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f)))
					* glm::scale(glm::mat4(1.0f), glm::vec3(1.2f)));
			}
			else
			{
				m_BombModels[i]->SetVisible(false);
			}
		}

		// --- Explosions grow and shrink again ---
		for (int i = 0; i < s_NumExplosions; i++)
		{
			const SExplosion& explosion = m_Explosions[i];
			if (!explosion.m_Active) { m_ExplosionModels[i]->SetVisible(false); continue; }

			const float progress = explosion.m_Age / explosion.m_Duration;
			const float size     = explosion.m_Radius * std::sqrt(std::sin(glm::pi<float>() * progress));

			glm::mat4 unscaled(1.0f);
			PlaceModel(explosion.m_Position, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f, 1.0f, &unscaled);
			ShowModel(m_ExplosionModels[i], unscaled * glm::scale(glm::mat4(1.0f), glm::vec3(std::max(size, 0.01f))));
		}

		// --- The zeppelin flies along the line with its stern toward the player ---
		{
			const bool visible = m_Boss.m_Spawned && !(m_Boss.m_Defeated && m_Boss.m_DeathTimer >= kBossDeathTime);
			ShowModel(m_ZeppelinModel, PlaceModel(m_Boss.m_Position, glm::vec3(1.0f, 0.0f, 0.0f), 0.0f, 1.0f), visible);
		}
	}

	void CGame::UpdateCamera(float deltaTime)
	{
		NVulkanEngine::CInputManager* input = m_Engine->GetInputManager();
		if (m_FreeCamera)
			return;

		// Follows the plane loosely so swerving feels like moving across the screen
		const float follow = std::min(deltaTime * 5.0f, 1.0f);
		m_CameraRight  += (m_PlayerRight  * 0.6f - m_CameraRight)  * follow;
		m_CameraHeight += (m_PlayerHeight * 0.6f - m_CameraHeight) * follow;
		m_CameraRoll   += (m_PlayerBank   * 0.25f - m_CameraRoll)  * follow;

		float shakeRight = 0.0f;
		float shakeUp    = 0.0f;
		if (m_ShakeTime > 0.0f)
		{
			shakeRight = std::sin(m_DayTime * 90.0f) * m_ShakeTime * 40.0f;
			shakeUp    = std::cos(m_DayTime * 77.0f) * m_ShakeTime * 40.0f;
		}

		const glm::vec3 position = m_Track.ToWorld(m_PlayerAlong - kCameraBack, m_CameraRight + shakeRight, m_CameraHeight + kCameraUp + shakeUp);
		const glm::vec3 target   = m_Track.ToWorld(m_PlayerAlong + kCameraLookAhead, m_PlayerRight * 0.85f, m_PlayerHeight * 0.85f);

		const glm::vec3 forward = glm::normalize(target - position);
		const glm::vec3 right   = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
		const glm::vec3 up      = glm::normalize(glm::cross(right, forward));
		const glm::vec3 rolledUp = glm::normalize(up * std::cos(m_CameraRoll) + right * std::sin(m_CameraRoll));

		input->SetExternalCamera(true);
		input->SetExternalCameraPose(position, forward, rolledUp, kCameraFov);
	}

	void CGame::UpdateEnvironment(float deltaTime)
	{
		NVulkanEngine::SEnvironment& environment = NVulkanEngine::GetEnvironment();

		environment.SetTimeOfDay(kStartTimeOfDay + m_DayTime / kDayLength);
		environment.m_CloudTime = m_DayTime;

		// The clouds close to the player, in the order they come. The list is sorted along the line
		uint32_t numClouds = 0;
		for (const SCloudCluster& cloud : m_Clouds)
		{
			if (cloud.m_Position.x + cloud.m_Radius < m_PlayerAlong - kCameraBack - 600.0f)
				continue;
			if (cloud.m_Position.x - cloud.m_Radius > m_PlayerAlong + kCloudViewDistance || numClouds >= NVulkanEngine::g_MaxCloudClusters)
				break;

			const glm::vec3 center = m_Track.ToWorld(cloud.m_Position);
			environment.m_CloudClusters[numClouds++] = glm::vec4(center, cloud.m_Radius);
		}
		environment.m_NumCloudClusters = numClouds;

		// The shadow map only has to cover what the player can see. A box around the plane, snapped so the shadows do not crawl
		const glm::vec3 playerWorld = m_Track.ToWorld(PlayerPosition());
		constexpr float snap = 500.0f;
		const float centerX = std::round(playerWorld.x / snap) * snap;
		const float centerZ = std::round(playerWorld.z / snap) * snap;

		glm::AABB shadowBounds;
		shadowBounds.extend(glm::vec3(centerX - 8000.0f, -800.0f, centerZ - 8000.0f));
		shadowBounds.extend(glm::vec3(centerX + 8000.0f, 3700.0f, centerZ + 8000.0f));
		m_Engine->GetModelManager()->SetSceneBounds(shadowBounds);
	}

	// -------------------------------------------------------------------------------------------------------------------------
	// HUD
	// -------------------------------------------------------------------------------------------------------------------------

	void CGame::DrawHud(const NVulkanEngine::CVulkanGraphicsEngine::SViewportRect& viewport)
	{
		if (!m_Started)
			return;

		const float width  = viewport.m_MaxX - viewport.m_MinX;
		const float height = viewport.m_MaxY - viewport.m_MinY;
		if (width < 64.0f || height < 64.0f)
			return;

		ImDrawList* drawList = ImGui::GetForegroundDrawList();
		ImFont*     font     = ImGui::GetFont();

		const float unit = height / 1080.0f; // Sizes are made for 1080p
		const ImVec2 origin(viewport.m_MinX, viewport.m_MinY);

		enum { Left = 0, Center = 1, Right = 2 };
		auto text = [&](ImVec2 position, float size, ImU32 color, const char* string, int alignment)
		{
			size *= unit;
			const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, string);
			if (alignment == Center)
				position.x -= extent.x * 0.5f;
			else if (alignment == Right)
				position.x -= extent.x;
			position.y -= extent.y * 0.5f;
			drawList->AddText(font, size, ImVec2(position.x + 2.0f * unit, position.y + 2.0f * unit), Color(0, 0, 0, 200), string);
			drawList->AddText(font, size, position, color, string);
		};

		auto at = [&](float x, float y) { return ImVec2(origin.x + x * width, origin.y + y * height); };

		// Red flash at the edges when hit
		if (m_HitFlash > 0.0f)
		{
			const int alpha = (int)(m_HitFlash * 110.0f);
			drawList->AddRectFilledMultiColor(origin, ImVec2(origin.x + width, origin.y + height),
				Color(255, 0, 0, alpha), Color(255, 0, 0, alpha), Color(255, 0, 0, alpha / 3), Color(255, 0, 0, alpha / 3));
		}

		char buffer[128];

		// --- Lives ---
		text(at(0.02f, 0.045f), 28.0f, Color(255, 255, 255), "LIVES", Left);
		for (int i = 0; i < kStartLives; i++)
		{
			const ImVec2 center(origin.x + width * 0.02f + (22.0f + i * 42.0f) * unit, origin.y + height * 0.045f + 44.0f * unit);
			if (i < m_Lives)
			{
				drawList->AddCircleFilled(center, 16.0f * unit, Color(230, 40, 50));
				drawList->AddCircle(center, 16.0f * unit, Color(255, 255, 255), 24, 2.0f * unit);
			}
			else
			{
				drawList->AddCircle(center, 16.0f * unit, Color(120, 120, 120), 24, 2.0f * unit);
			}
		}

		// --- Score ---
		std::snprintf(buffer, sizeof(buffer), "SCORE  %06d", m_Score);
		text(at(0.98f, 0.045f), 30.0f, Color(255, 255, 255), buffer, Right);

		// --- Progress to the zeppelin ---
		if (!m_Boss.m_Spawned && m_State == EGameState::Playing)
		{
			const float progress = glm::clamp(m_LevelTime / kBossTime, 0.0f, 1.0f);
			const ImVec2 barMin = at(0.35f, 0.955f);
			const ImVec2 barMax = at(0.65f, 0.968f);
			drawList->AddRectFilled(barMin, barMax, Color(0, 0, 0, 140), 4.0f * unit);
			drawList->AddRectFilled(barMin, ImVec2(barMin.x + (barMax.x - barMin.x) * progress, barMax.y), Color(90, 190, 255), 4.0f * unit);
			text(at(0.5f, 0.935f), 20.0f, Color(220, 235, 255), "ZEPPELIN", Center);
		}

		// --- Boss health ---
		if (m_Boss.m_Spawned && !m_Boss.m_Defeated)
		{
			const float healthFraction = glm::clamp(m_Boss.m_Health / m_Boss.m_MaxHealth, 0.0f, 1.0f);
			const ImVec2 barMin = at(0.3f, 0.06f);
			const ImVec2 barMax = at(0.7f, 0.082f);
			drawList->AddRectFilled(barMin, barMax, Color(0, 0, 0, 160), 4.0f * unit);
			const ImU32 fill = m_Boss.m_FlashTimer > 0.0f ? Color(255, 255, 255) : Color(220, 50, 40);
			drawList->AddRectFilled(barMin, ImVec2(barMin.x + (barMax.x - barMin.x) * healthFraction, barMax.y), fill, 4.0f * unit);
			drawList->AddRect(barMin, barMax, Color(255, 255, 255, 200), 4.0f * unit, 0, 2.0f * unit);
			text(at(0.5f, 0.04f), 26.0f, Color(255, 255, 255), "ZEPPELIN", Center);
		}

		// --- Power up ---
		if (m_DoubleDamage > 0.0f)
		{
			std::snprintf(buffer, sizeof(buffer), "DOUBLE DAMAGE  %.1fs", m_DoubleDamage);
			text(at(0.02f, 0.14f), 26.0f, Color(255, 205, 60), buffer, Left);
		}

		// --- Reticle, two rings ahead of the plane along the line of fire ---
		if (m_PlayerAlive && m_State == EGameState::Playing && !m_FreeCamera)
		{
			NVulkanEngine::CCamera* camera = m_Engine->GetInputManager()->GetCamera();
			const glm::mat4 viewProjection = camera->GetProjectionMatrix() * camera->GetLookAtMatrix();

			auto project = [&](float distanceAhead, ImVec2& screen)
			{
				const glm::vec3 world = m_Track.ToWorld(m_PlayerAlong + distanceAhead, m_PlayerRight, m_PlayerHeight);
				const glm::vec4 clip  = viewProjection * glm::vec4(world, 1.0f);
				if (clip.w <= 0.0f)
					return false;
				const glm::vec2 ndc = glm::vec2(clip.x, clip.y) / clip.w;
				screen = ImVec2(origin.x + (ndc.x * 0.5f + 0.5f) * width, origin.y + (ndc.y * 0.5f + 0.5f) * height);
				return true;
			};

			ImVec2 closeRing, farRing;
			const ImU32 reticleColor = m_DoubleDamage > 0.0f ? Color(255, 205, 60, 220) : Color(255, 255, 255, 200);
			if (project(1000.0f, closeRing))
				drawList->AddCircle(closeRing, 20.0f * unit, reticleColor, 24, 2.0f * unit);
			if (project(2200.0f, farRing))
			{
				drawList->AddCircle(farRing, 12.0f * unit, reticleColor, 24, 2.0f * unit);
				drawList->AddCircleFilled(farRing, 2.5f * unit, reticleColor);
			}
		}

		// --- Messages in the middle ---
		if (m_State == EGameState::Playing)
		{
			if (m_LevelTime < 7.0f && m_PlayerAlive)
			{
				const int alpha = (int)(255.0f * glm::clamp(7.0f - m_LevelTime, 0.0f, 1.0f));
				text(at(0.5f, 0.80f), 30.0f, Color(255, 255, 255, alpha), "A / D or LEFT / RIGHT  swerve      W / S  climb and dive      SPACE  shoot", Center);
				text(at(0.5f, 0.85f), 24.0f, Color(255, 255, 255, alpha), "Collect the gold crates, shoot or avoid the mines. R restarts, hold N for fast day and night", Center);
			}

			if (m_Boss.m_Spawned && m_Boss.m_Age < 5.0f)
			{
				const int alpha = (int)(255.0f * (0.55f + 0.45f * std::sin(m_Boss.m_Age * 9.0f)));
				text(at(0.5f, 0.30f), 64.0f, Color(255, 60, 50, alpha), "WARNING", Center);
				text(at(0.5f, 0.37f), 30.0f, Color(255, 255, 255, alpha), "A zeppelin is coming in", Center);
			}

			if (m_PickupFlash > 0.0f)
			{
				const int alpha = (int)(255.0f * glm::clamp(m_PickupFlash, 0.0f, 1.0f));
				if (m_PickupFlashKind == 0)
					text(at(0.5f, 0.62f), 40.0f, Color(255, 205, 60, alpha), "DOUBLE DAMAGE!", Center);
				else
					text(at(0.5f, 0.62f), 40.0f, Color(255, 90, 60, alpha), "MINE!", Center);
			}
		}
		else if (m_State == EGameState::GameOver)
		{
			drawList->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), Color(0, 0, 0, (int)(130.0f * glm::clamp(m_MessageTime, 0.0f, 1.0f))));
			text(at(0.5f, 0.42f), 110.0f, Color(255, 70, 60), "GAME OVER", Center);
			std::snprintf(buffer, sizeof(buffer), "Score %d", m_Score);
			text(at(0.5f, 0.54f), 40.0f, Color(255, 255, 255), buffer, Center);
			text(at(0.5f, 0.60f), 30.0f, Color(220, 220, 220), "Press R to try again", Center);
		}
		else if (m_State == EGameState::Victory)
		{
			drawList->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), Color(0, 0, 0, (int)(110.0f * glm::clamp(m_MessageTime, 0.0f, 1.0f))));
			text(at(0.5f, 0.42f), 100.0f, Color(255, 215, 80), "ZEPPELIN DOWN", Center);
			std::snprintf(buffer, sizeof(buffer), "Score %d   Lives left %d", m_Score, m_Lives);
			text(at(0.5f, 0.54f), 40.0f, Color(255, 255, 255), buffer, Center);
			text(at(0.5f, 0.60f), 30.0f, Color(220, 220, 220), "Press R to fly it again", Center);
		}
	}
};
