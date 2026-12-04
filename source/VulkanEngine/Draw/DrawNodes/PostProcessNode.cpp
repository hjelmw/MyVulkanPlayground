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
		m_PostProcessPipeline->CreatePipeline(context, managers->m_ResourceManager->GetBindlessTable());
	}

	void CPostProcessNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		const float markerColor[4] = { 0.2f, 0.6f, 1.0f, 1.0f };
		BeginMarker(context->m_VulkanInstance, commandBuffer, "Post Process", markerColor);

		m_PostProcessPipeline->BindPipeline(commandBuffer);

		m_PostProcessPipeline->PushBindlessConstants(commandBuffer, managers->m_ResourceManager->GetBindlessConstants());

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
