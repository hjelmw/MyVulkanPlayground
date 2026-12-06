#include "DebugNode.hpp"
#include "Utils/Pipeline.hpp"
#include "Managers/DebugManager.hpp"
#include "ShaderConstants.hpp"


namespace NVulkanEngine
{
	void CDebugNode::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		VkFormat sceneColorFormat = managers->m_ResourceManager->GetRenderResource<NRenderResources::SSceneColor>().m_Format;

		m_DebugPipeline = new CPipeline(EPipelineType::GRAPHICS);
		m_DebugPipeline->SetDebugName("Debug Lines");
		m_DebugPipeline->SetVertexShader("shaders/debug.vert.spv");
		m_DebugPipeline->SetFragmentShader("shaders/debug.frag.spv");
		m_DebugPipeline->SetPrimitiveTopology(VK_PRIMITIVE_TOPOLOGY_LINE_LIST);
		m_DebugPipeline->SetCullingMode(VK_CULL_MODE_NONE);
		m_DebugPipeline->SetVertexInput(sizeof(SDebugVertexLine), VK_VERTEX_INPUT_RATE_VERTEX);
		m_DebugPipeline->AddVertexAttribute(0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SDebugVertexLine, m_Position));
		m_DebugPipeline->AddVertexAttribute(1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SDebugVertexLine, m_Color));
		m_DebugPipeline->AddColorAttachment(sceneColorFormat);
		m_DebugPipeline->CreatePipeline(context, managers->m_ResourceManager->GetBindlessTable());
	}

	void CDebugNode::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		glm::mat4 cameraLookAt = managers->m_InputManager->GetCamera()->GetLookAtMatrix();
		glm::mat4 cameraProj = managers->m_InputManager->GetCamera()->GetProjectionMatrix();
		glm::mat4 cameraViewProj = cameraProj * cameraLookAt;

		SDebugVertexUniforms debugUniformConstants{};
		debugUniformConstants.m_ViewProjectionMatrix = cameraViewProj;

		managers->m_ResourceManager->CopyUniformData(debugUniformConstants);
	}

	void CDebugNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		CDebugManager* debugManager = managers->m_DebugManager;
		const uint32_t numDebugLines = debugManager->GetNumDebugLines();

		if (numDebugLines == 0)
			return;

		CResourceManager* resourceManager = managers->m_ResourceManager;

		m_DebugPipeline->BindPipeline(commandBuffer);

		SDebugPushConstants constants{};
		constants.m_DebugBufferIndex = resourceManager->GetUniformBuffer<SDebugVertexUniforms>().m_BindlessHandle.m_Index;
		m_DebugPipeline->PushBindlessConstants(commandBuffer, resourceManager->GetBindlessConstants());
		m_DebugPipeline->PushNodeConstants(commandBuffer, &constants, sizeof(constants));

		VkBuffer debugLinesVertexBuffers[] = { debugManager->GetDebugLinesVertexBuffer() };
		VkDeviceSize vertexOffsets[] = { 0 };
		vkCmdBindVertexBuffers(commandBuffer, 0, 1, debugLinesVertexBuffers, vertexOffsets);

		vkCmdSetLineWidth(commandBuffer, 4.0f);
		vkCmdDraw(commandBuffer, numDebugLines, 1, 0, 0);
	}

	void CDebugNode::Cleanup(SRuntimeContext* context)
	{
		m_DebugPipeline->Cleanup(context);

		delete m_DebugPipeline;
	}

};