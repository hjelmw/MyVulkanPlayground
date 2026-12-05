#include <Core/VulkanGraphicsEngine.hpp>
#include <Core/VulkanGraphicsEngineConfig.hpp>
#include "SceneSetup.hpp" // Has to be included last

int main(int argc, char** argv)
{
	ParseCommandLine(argc, argv);

	NVulkanEngine::CVulkanGraphicsEngine gfxEngine;

	gfxEngine.Initialize();
	SetupScene(gfxEngine);
	gfxEngine.CreateScene();

	while (gfxEngine.IsRunning())
	{
		gfxEngine.DrawFrame();
	}

	gfxEngine.Cleanup();
}