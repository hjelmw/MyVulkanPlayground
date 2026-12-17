#pragma once

#include <Draw/DrawNodes/DrawNode.hpp>

/*
	Raymarched volumetric clouds. Blended over the lit scene, see cloud.frag.
	Where the clouds are comes from the environment, so the game decides what the player flies through
*/

namespace NVulkanEngine
{
	class CPipeline;

	class CCloudNode : public CDrawNode
	{
	public:
		DRAW_NODE(CCloudNode)
		CCloudNode() = default;
		~CCloudNode() = default;

		virtual void Init(SRuntimeContext* context, SGraphicsManagers* managers) override;
		virtual void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers) override;
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer) override;
		virtual void Cleanup(SRuntimeContext* context) override;

	private:
		CPipeline* m_CloudPipeline = nullptr;
	};
}
