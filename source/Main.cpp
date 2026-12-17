#include <chrono>

#include <Core/VulkanGraphicsEngine.hpp>
#include <Core/VulkanGraphicsEngineConfig.hpp>

#include "Game/Game.hpp"

int main(int argc, char** argv)
{
	ParseCommandLine(argc, argv);

	NVulkanEngine::CVulkanGraphicsEngine gfxEngine;

	NGame::CGame game;
	game.ParseCommandLine(argc, argv);

	gfxEngine.Initialize();
	game.RegisterModels(gfxEngine); // The models of the game have to be queued before the scene is created
	gfxEngine.CreateScene();
	game.Start(gfxEngine);

	// The HUD is drawn with ImGui, which has to happen while the engine has a frame open
	gfxEngine.SetImGuiCallback([&]() { game.DrawHud(gfxEngine.GetViewportRect()); });

	auto lastTime = std::chrono::steady_clock::now();
	while (gfxEngine.IsRunning())
	{
		const auto  now       = std::chrono::steady_clock::now();
		const float deltaTime = std::chrono::duration<float>(now - lastTime).count();
		lastTime = now;

		game.Update(deltaTime);
		gfxEngine.DrawFrame();
	}

	gfxEngine.Cleanup();
}
