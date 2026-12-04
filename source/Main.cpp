#include <Core/VulkanGraphicsEngine.hpp>
#include "SceneSetup.hpp" // Has to be included last

int main()
{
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