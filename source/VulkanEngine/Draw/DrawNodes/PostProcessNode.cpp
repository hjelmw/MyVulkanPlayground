#include "PostProcessNode.hpp"
#include "Utils/Pipeline.hpp"
#include "Utils/BindlessTable.hpp"
#include "ShaderConstants.hpp"

namespace NVulkanEngine
{
	void CPostProcessNode::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		m_PostProcessPipeline = new CPipeline(EPipelineType::COMPUTE);
		m_PostProcessPipeline->SetDebugName("Post Process");
		m_PostProcessPipeline->SetComputeShader("shaders/postprocess.comp.spv");
		m_PostProcessPipeline->AddPushConstantSlot(VK_SHADER_STAGE_COMPUTE_BIT, sizeof(SPostProcessPushConstants), 0);
		m_PostProcessPipeline->CreatePipeline(context, managers->m_BindlessTable->GetDescriptorSetLayout());
	}

	void CPostProcessNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		// Writinh to storage images which have to be in the general layout
		managers->m_ResourceManager->TransitionResource<NRenderResources::SSceneColor>(commandBuffer, VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_GENERAL);

		const float markerColor[4] = { 0.2f, 0.6f, 1.0f, 1.0f };
		BeginMarker(context->m_VulkanInstance, commandBuffer, "Post Process", markerColor);

		m_PostProcessPipeline->BindPipeline(commandBuffer);
		managers->m_BindlessTable->Bind(commandBuffer, m_PostProcessPipeline->GetPipelineLayout(), m_PostProcessPipeline->GetBindPoint());

		// Looked up every frame so the index is never stale after the resources are recreated on resize
		SPostProcessPushConstants constants{};
		constants.m_SceneColorIndex = managers->m_ResourceManager->Get<NRenderResources::SSceneColor>().m_StorageHandle.m_Index;
		m_PostProcessPipeline->PushConstants(commandBuffer, &constants);

		// Round up so the work groups cover the entire image
		const VkExtent2D resolution = context->m_RenderResolution;
		const uint32_t groupCountX = (resolution.width  + s_WorkGroupSize - 1) / s_WorkGroupSize;
		const uint32_t groupCountY = (resolution.height + s_WorkGroupSize - 1) / s_WorkGroupSize;
		vkCmdDispatch(commandBuffer, groupCountX, groupCountY, 1);

		EndMarker(context->m_VulkanInstance, commandBuffer);
	}

	void CPostProcessNode::Cleanup(SRuntimeContext* context)
	{
		m_PostProcessPipeline->Cleanup(context);

		delete m_PostProcessPipeline;
	}
}
