#pragma once

#include <memory>

#include <vulkan/vulkan.h>

#include "DrawNodes/DrawNode.hpp"

/*
	Sets up the draw order and manages the draw graph
*/

namespace NVulkanEngine
{
	class CDrawGraph;

	class CSceneRenderer
	{
	public:
		CSceneRenderer();
		~CSceneRenderer(); // Defined in the cpp, CDrawGraph is incomplete here

		// Builds, compiles and initializes the draw graph. The resources the nodes use must already exist
		void Init(SRuntimeContext* context, SGraphicsManagers* managers);
		void Record(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer);
		void Cleanup(SRuntimeContext* context);

	private:
		void ConfigureDrawOrder();

		std::unique_ptr<CDrawGraph> m_DrawGraph;
	};
};
