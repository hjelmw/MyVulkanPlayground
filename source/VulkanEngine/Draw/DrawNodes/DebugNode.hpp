#pragma once

#include <vulkan/vulkan.h>

#include <Draw/DrawNodes/DrawNode.hpp>

/*
	Draw debug lines
*/

namespace NVulkanEngine
{
	class CPipeline;

	class CDebugNode : public CDrawNode
	{
	public:
		DRAW_NODE(CDebugNode)
		CDebugNode() = default;
		~CDebugNode() = default;

		virtual void Init(SRuntimeContext* context, SGraphicsManagers* managers)  override;
		virtual void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers) override;
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer) override;
		virtual void Cleanup(SRuntimeContext* context) override;

	private:

		CPipeline* m_DebugPipeline = nullptr;
	};
}