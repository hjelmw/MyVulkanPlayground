#pragma once

#include <vulkan/vulkan.h>

#include <Draw/DrawNodes/DrawNode.hpp>

/* 
	Draw geometry into shadow map depth buffer
*/

#define SHADOWMAP_RESOLUTION 4096

namespace NVulkanEngine
{
	class CPipeline;

	class CShadowNode : public CDrawNode
	{
	public:
		DRAW_NODE(CShadowNode)
		CShadowNode() = default;
		~CShadowNode() = default;

		virtual void Init(SRuntimeContext* context, SGraphicsManagers* managers)  override;
		virtual void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers) override;
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer) override;
		virtual void Cleanup(SRuntimeContext* context) override;

		virtual VkExtent2D GetRenderExtent(const SRuntimeContext*) const override { return { SHADOWMAP_RESOLUTION, SHADOWMAP_RESOLUTION }; }

		static glm::mat4 GetLightMatrix() { return s_LightMatrix; };
		static glm::vec3 GetSunlightDirection() { return s_SunlightDirection; };

		// Shadow bias in normalized shadow map depth. Computed from a world space bias since the light frustum depth changes with the scene bounds
		static float     GetShadowDepthBias() { return s_ShadowDepthBias; };

	private:

		std::vector<SDescriptorSets> m_DescriptorSetsShadow = { };

		// Shadow Uniform Buffer
		VkBuffer					  m_ShadowBuffer       = VK_NULL_HANDLE;
		VkDeviceMemory				  m_ShadowBufferMemory = VK_NULL_HANDLE;

		static glm::mat4              s_LightMatrix;
		static glm::vec3			  s_SunlightDirection;
		static float                  s_ShadowDepthBias;

		// Pipeline
		CPipeline* m_ShadowPipeline = nullptr;
		CPipeline* m_TerrainShadowPipeline = nullptr;
	};
}