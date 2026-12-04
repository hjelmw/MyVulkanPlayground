#pragma once

#include <Draw/DrawNodes/DrawNode.hpp>

/*
	Reads G-buffers and does deferred lighting
*/

namespace NVulkanEngine
{
	class CPipeline;

	class CLightingNode : public CDrawNode
	{
	public:
		DRAW_NODE(CLightingNode)
		CLightingNode() = default;
		~CLightingNode() = default;

		virtual void Init(SRuntimeContext * context, SGraphicsManagers * managers)  override;
		virtual void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers) override;
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer) override;
		virtual void Cleanup(SRuntimeContext* context) override;

	private:

		VkBuffer       m_DeferredUniformBuffer       = VK_NULL_HANDLE;
		VkDeviceMemory m_DeferredLightBufferMemory   = VK_NULL_HANDLE;

		// The uniform buffer is ours so we register it, and release it again in Cleanup which doesn't get the managers
		CBindlessTable* m_BindlessTable              = nullptr;
		SBindlessHandle m_DeferredUniformHandle      = {};

		CPipeline*      m_DeferredPipeline           = nullptr;
	};
}