#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include <Core/VulkanGraphicsEngine.hpp>

#include "Track.hpp"

/*
	Dogfighting game. A ride along shooter, the plane flies the curved line of the level at a constant speed and the player can
	only swerve around it. Enemy planes come in from the sides, clouds hide what is ahead and a zeppelin waits at the end.

	How it fits in the engine:
	  RegisterModels() before CreateScene() asks for a pool of every model the game needs. Objects are never created while playing,
	    they are moved out of their pool and shown or hidden, see CModel::SetVisible()
	  Update() runs once a frame before DrawFrame(). It moves the models, the camera and the environment (day and night, clouds)
	  DrawHud() is called by the engine while the ImGui frame is open
	All the numbers worth tweaking are at the top of Game.cpp
*/

namespace NVulkanEngine
{
	class CModel;
}

namespace NGame
{
	enum class EGameState
	{
		Playing,
		GameOver,
		Victory
	};

	enum class EPickupType
	{
		DoubleDamage,
		Bomb
	};

	// Positions and velocities of everything are in track space, see CTrack: x is along the line, y to the right of it and z above it

	struct SBullet
	{
		bool      m_Active     = false;
		bool      m_FromPlayer = false;
		glm::vec3 m_Position   = glm::vec3(0.0f);
		glm::vec3 m_PreviousPosition = glm::vec3(0.0f);
		glm::vec3 m_Velocity   = glm::vec3(0.0f);
		float     m_Age        = 0.0f;
		float     m_Lifetime   = 1.0f;
		float     m_Radius     = 10.0f;
		float     m_Damage     = 1.0f;
		float     m_Scale      = 1.0f;
	};

	struct SEnemy
	{
		bool      m_Active     = false;
		glm::vec3 m_Position   = glm::vec3(0.0f);
		glm::vec3 m_Velocity   = glm::vec3(0.0f);
		float     m_Age        = 0.0f;
		float     m_FlightTime = 1.0f;  // Time it takes to cross from the side to its target lane
		float     m_StartU     = 0.0f;
		float     m_EndU       = 0.0f;
		float     m_BaseHeight = 0.0f;
		float     m_SwayPhase  = 0.0f;
		float     m_FireTimer  = 0.0f;
		int       m_ShotsFired = 0;
		int       m_Health     = 2;
		float     m_PropAngle  = 0.0f;
	};

	struct SPickup
	{
		bool        m_Active   = false;
		EPickupType m_Type     = EPickupType::DoubleDamage;
		glm::vec3   m_Position = glm::vec3(0.0f);
		float       m_Spin     = 0.0f;
	};

	struct SExplosion
	{
		bool      m_Active   = false;
		glm::vec3 m_Position = glm::vec3(0.0f);
		float     m_Age      = 0.0f;
		float     m_Duration = 0.5f;
		float     m_Radius   = 100.0f;
	};

	struct SBoss
	{
		bool      m_Spawned      = false; // The zeppelin has been called in
		bool      m_Defeated     = false;
		glm::vec3 m_Position     = glm::vec3(0.0f);
		float     m_Age          = 0.0f;
		float     m_Health       = 0.0f;
		float     m_MaxHealth    = 0.0f;
		float     m_FanTimer     = 0.0f;
		float     m_WallTimer    = 0.0f;
		float     m_SpiralTimer  = 0.0f;
		int       m_SpiralShots  = 0;      // Left in the spray that is going on
		float     m_SpiralAngle  = 0.0f;
		float     m_SpiralDelay  = 0.0f;
		float     m_DeathTimer   = 0.0f;
		float     m_FlashTimer   = 0.0f;
	};

	// Parts of the level that are decided by the seed. The same seed gives the same level
	struct SEnemySpawn
	{
		float m_Time       = 0.0f; // Seconds into the level
		float m_StartU     = 0.0f;
		float m_EndU       = 0.0f;
		float m_BaseHeight = 0.0f;
	};

	struct SPickupSpawn
	{
		float       m_Along   = 0.0f;
		float       m_Right   = 0.0f;
		float       m_Height  = 0.0f;
		EPickupType m_Type    = EPickupType::DoubleDamage;
		bool        m_Spawned = false;
	};

	struct SCloudCluster
	{
		glm::vec3 m_Position = glm::vec3(0.0f); // Track space
		float     m_Radius   = 800.0f;
	};

	class CGame
	{
	public:
		// --game-time <seconds> starts that far into the level, --god makes the player immune and --free-camera starts with the fly camera
		void ParseCommandLine(int argc, char** argv);

		// Before CreateScene(): queue up the models of the game
		void RegisterModels(NVulkanEngine::CVulkanGraphicsEngine& engine);

		// After CreateScene(): find the models again, build the level and start
		void Start(NVulkanEngine::CVulkanGraphicsEngine& engine);

		void Update(float deltaTime);

		void DrawHud(const NVulkanEngine::CVulkanGraphicsEngine::SViewportRect& viewport);

	private:
		// --- Level ---
		void GenerateLevel();
		void StartRun();

		// --- Simulation ---
		void ReadInput(float deltaTime);
		void UpdatePlayer(float deltaTime);
		void UpdateSpawns();
		void UpdateEnemies(float deltaTime);
		void UpdateBoss(float deltaTime);
		void UpdateBullets(float deltaTime);
		void UpdatePickups(float deltaTime);
		void UpdateExplosions(float deltaTime);

		void FirePlayerBullets();
		void FireEnemyBullet(const glm::vec3& from, const glm::vec3& velocity, float radius, float scale, float lifetime);
		glm::vec3 AimAtPlayer(const glm::vec3& from, float bulletSpeed, float lead, float inaccuracy);
		void StartBossFight();
		void DamageBoss(float damage, const glm::vec3& hitPosition);
		void HurtPlayer(const glm::vec3& hitPosition);
		void KillEnemy(SEnemy& enemy);
		void AddExplosion(const glm::vec3& position, float radius, float duration);
		void CollectPickup(SPickup& pickup);

		// --- Presentation ---
		void UpdateModels(float deltaTime);
		void UpdateCamera(float deltaTime);
		void UpdateEnvironment(float deltaTime);

		glm::vec3 PlayerPosition() const { return glm::vec3(m_PlayerAlong, m_PlayerRight, m_PlayerHeight); }
		glm::vec3 PlayerVelocity() const;

		// Matrix that puts a model at a track space position, pointing along a track space direction
		glm::mat4 PlaceModel(const glm::vec3& trackPosition, const glm::vec3& trackDirection, float rollRadians, float scale, glm::mat4* unscaledOut = nullptr) const;
		void ShowModel(NVulkanEngine::CModel* model, const glm::mat4& transform, bool visible = true);

		// --- Engine ---
		NVulkanEngine::CVulkanGraphicsEngine* m_Engine = nullptr;

		// --- Models ---
		static constexpr int s_NumEnemies       = 6;
		static constexpr int s_NumPlayerBullets = 40;
		static constexpr int s_NumEnemyBullets  = 72;
		static constexpr int s_NumPickups       = 8;
		static constexpr int s_NumExplosions    = 8;

		// Indices in the model manager, found while registering. The pointers only exist once the scene is created
		struct SModelIndices
		{
			uint32_t m_PlayerPlane     = 0;
			uint32_t m_PlayerPropeller = 0;
			uint32_t m_EnemyPlanes     = 0; // Plane and propeller of enemy i are at m_EnemyPlanes + 2 * i and + 1
			uint32_t m_PlayerBullets   = 0;
			uint32_t m_EnemyBullets    = 0;
			uint32_t m_DoubleDamage    = 0;
			uint32_t m_Bombs           = 0;
			uint32_t m_Explosions      = 0;
			uint32_t m_Zeppelin        = 0;
		} m_ModelIndices;

		NVulkanEngine::CModel* m_PlayerPlane     = nullptr;
		NVulkanEngine::CModel* m_PlayerPropeller = nullptr;
		std::array<NVulkanEngine::CModel*, s_NumEnemies>       m_EnemyPlanes      = {};
		std::array<NVulkanEngine::CModel*, s_NumEnemies>       m_EnemyPropellers  = {};
		std::array<NVulkanEngine::CModel*, s_NumPlayerBullets> m_PlayerBulletModels = {};
		std::array<NVulkanEngine::CModel*, s_NumEnemyBullets>  m_EnemyBulletModels  = {};
		std::array<NVulkanEngine::CModel*, s_NumPickups>       m_DoubleDamageModels = {};
		std::array<NVulkanEngine::CModel*, s_NumPickups>       m_BombModels         = {};
		std::array<NVulkanEngine::CModel*, s_NumExplosions>    m_ExplosionModels    = {};
		NVulkanEngine::CModel* m_ZeppelinModel = nullptr;

		// --- Level ---
		CTrack                     m_Track;
		std::vector<SEnemySpawn>   m_EnemySpawns;
		std::vector<SPickupSpawn>  m_PickupSpawns;
		std::vector<SCloudCluster> m_Clouds;
		size_t                     m_NextEnemySpawn = 0;

		// --- State ---
		EGameState m_State     = EGameState::Playing;
		float      m_LevelTime = 0.0f;
		float      m_DayTime   = 0.0f; // Seconds. Keeps counting after the level is over
		int        m_Score     = 0;
		int        m_Lives     = 3;

		float m_PlayerAlong    = 0.0f;
		float m_PlayerRight    = 0.0f;
		float m_PlayerHeight   = 0.0f;
		float m_PlayerVelRight = 0.0f;
		float m_PlayerVelUp    = 0.0f;
		float m_PlayerBank     = 0.0f; // Roll, smoothed
		float m_PlayerPitch    = 0.0f;
		bool  m_PlayerAlive    = true;
		float m_Invulnerable   = 0.0f; // Seconds left
		float m_DoubleDamage   = 0.0f; // Seconds left of the power up
		float m_FireCooldown   = 0.0f;
		float m_PropAngle      = 0.0f;

		float m_ShakeTime      = 0.0f;
		float m_HitFlash       = 0.0f;
		float m_MessageTime    = 0.0f; // For the center text, counts up
		float m_PickupFlash    = 0.0f;
		int   m_PickupFlashKind = 0;

		float m_CameraRight    = 0.0f;
		float m_CameraHeight   = 0.0f;
		float m_CameraRoll     = 0.0f;

		std::array<SBullet,    s_NumPlayerBullets> m_PlayerBullets;
		std::array<SBullet,    s_NumEnemyBullets>  m_EnemyBullets;
		std::array<SEnemy,     s_NumEnemies>       m_Enemies;
		std::array<SPickup,    s_NumPickups>       m_Pickups;
		std::array<SExplosion, s_NumExplosions>    m_Explosions;
		SBoss m_Boss;

		// --- Input, filled by ReadInput ---
		float m_SteerRight = 0.0f; // -1 left, 1 right
		float m_SteerUp    = 0.0f;
		bool  m_Fire       = false;

		// --- Options ---
		float m_StartTime  = 0.0f;
		bool  m_God        = false;
		bool  m_FreeCamera = false;
		bool  m_Started    = false;

		uint32_t m_RandomCounter = 1; // For things that do not need to be the same every time, like where shots miss
		float RandomFloat();
		float RandomRange(float minimum, float maximum) { return minimum + (maximum - minimum) * RandomFloat(); }
	};
};
