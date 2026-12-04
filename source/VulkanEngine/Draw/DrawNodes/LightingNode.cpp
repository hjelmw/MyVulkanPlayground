#include "LightingNode.hpp"
#include "ShadowNode.hpp"
#include "Utils/Pipeline.hpp"
#include "Utils/BindlessTable.hpp"
#include "ShaderConstants.hpp"


#include <imgui.h>

static float g_LightRadius = 1500.0f;

// Sun is the main light. Direction comes from the shadow node so it matches the shadows and the sky
static float     g_SunIntensity     = 1.0f;
static glm::vec3 g_SunColor         = glm::vec3(1.0f, 1.0f, 1.0f);
static float     g_AmbientIntensity = 0.15f;

namespace NVulkanEngine
{
	void CLightingNode::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		using namespace NRenderResources;

		m_DeferredUniformBuffer = CreateUniformBuffer(context, m_DeferredLightBufferMemory, sizeof(SDeferredLightingFragmentUniforms));

		m_BindlessTable         = managers->m_BindlessTable;
		m_DeferredUniformHandle = m_BindlessTable->RegisterUniformBuffer(context, m_DeferredUniformBuffer, sizeof(SDeferredLightingFragmentUniforms));

		const VkFormat sceneColorAttachmentFormat = managers->m_ResourceManager->Get<SSceneColor>().m_Format;
		const VkFormat depthFormat = managers->m_ResourceManager->Get<SGBufferDepth>().m_Format;

		m_DeferredPipeline = new CPipeline(EPipelineType::GRAPHICS);
		m_DeferredPipeline->SetVertexShader("shaders/deferred.vert.spv");
		m_DeferredPipeline->SetFragmentShader("shaders/deferred.frag.spv");
		m_DeferredPipeline->SetCullingMode(VK_CULL_MODE_FRONT_BIT);
		m_DeferredPipeline->AddColorAttachment(sceneColorAttachmentFormat);
		m_DeferredPipeline->AddDepthAttachment(depthFormat);
		m_DeferredPipeline->AddPushConstantSlot(VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(SDeferredLightingPushConstants), 0);
		m_DeferredPipeline->CreatePipeline(context, managers->m_BindlessTable->GetDescriptorSetLayout());
	}

	void CLightingNode::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		ImGui::Begin("Lighting");
		ImGui::SliderFloat("Sun Intensity", &g_SunIntensity, 0.0f, 5.0f);
		ImGui::ColorEdit3("Sun Color", &g_SunColor.x);
		ImGui::SliderFloat("Ambient", &g_AmbientIntensity, 0.0f, 1.0f);
		ImGui::End();

		SDeferredLightingFragmentUniforms deferredLightingUbo{};
		deferredLightingUbo.m_Lights[0].m_LightColor     = glm::vec3(1.0f, 1.0f, 1.0f);
		deferredLightingUbo.m_Lights[0].m_LightPosition  = glm::vec3(0.0f, 1000.0f, 30.0f);
		deferredLightingUbo.m_Lights[0].m_LightRadius    = g_LightRadius;
		deferredLightingUbo.m_Lights[0].m_LightIntensity = 100.0f;
		deferredLightingUbo.m_Lights[0].m_LightMatrix    = CShadowNode::GetLightMatrix();
		deferredLightingUbo.m_ViewPos                    = managers->m_InputManager->GetCamera()->GetPosition();
		deferredLightingUbo.m_ShadowDepthBias            = CShadowNode::GetShadowDepthBias();
		deferredLightingUbo.m_SunDirection               = CShadowNode::GetSunlightDirection();
		deferredLightingUbo.m_SunIntensity               = g_SunIntensity;
		deferredLightingUbo.m_SunColor                   = g_SunColor;
		deferredLightingUbo.m_AmbientIntensity           = g_AmbientIntensity;

		void* data;
		vkMapMemory(logicalDevice, m_DeferredLightBufferMemory, 0, sizeof(SDeferredLightingFragmentUniforms), 0, &data);
		memcpy(data, &deferredLightingUbo, sizeof(SDeferredLightingFragmentUniforms));
		vkUnmapMemory(logicalDevice, m_DeferredLightBufferMemory);
	}

	void CLightingNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		using namespace NRenderResources;

		CResourceManager* resourceManager = managers->m_ResourceManager;
		resourceManager->TransitionResource<SGBufferPositions>(commandBuffer,   VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		resourceManager->TransitionResource<SGBufferNormals>(commandBuffer,     VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		resourceManager->TransitionResource<SGBufferAlbedo>(commandBuffer,      VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		resourceManager->TransitionResource<SGBufferDepth>(commandBuffer,       VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL);
		resourceManager->TransitionResource<SSunShadowMap>(commandBuffer,       VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL);
		resourceManager->TransitionResource<SAtmosphericsSkyBox>(commandBuffer, VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

		SRenderResource sceneColorAttachment = resourceManager->TransitionResource<SSceneColor>(commandBuffer, VK_ATTACHMENT_LOAD_OP_LOAD, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

		std::vector<SRenderResource> sceneColorAttachments = { sceneColorAttachment };
		BeginRendering("Deferred Lighting", context, commandBuffer, sceneColorAttachments);

		managers->m_BindlessTable->Bind(commandBuffer, m_DeferredPipeline->GetPipelineLayout(), m_DeferredPipeline->GetBindPoint());
		m_DeferredPipeline->BindPipeline(commandBuffer);

		// Looked up every frame so the indices are never stale after the resources are recreated on resize
		SDeferredLightingPushConstants constants{};
		constants.m_GBufferPositionsIndex = resourceManager->Get<SGBufferPositions>().m_SampledHandle.m_Index;
		constants.m_GBufferNormalsIndex   = resourceManager->Get<SGBufferNormals>().m_SampledHandle.m_Index;
		constants.m_GBufferAlbedoIndex    = resourceManager->Get<SGBufferAlbedo>().m_SampledHandle.m_Index;
		constants.m_GBufferDepthIndex     = resourceManager->Get<SGBufferDepth>().m_SampledHandle.m_Index;
		constants.m_ShadowMapIndex        = resourceManager->Get<SSunShadowMap>().m_SampledHandle.m_Index;
		constants.m_AtmosphericsIndex     = resourceManager->Get<SAtmosphericsSkyBox>().m_SampledHandle.m_Index;
		constants.m_LightingBufferIndex   = m_DeferredUniformHandle.m_Index;
		m_DeferredPipeline->PushConstants(commandBuffer, &constants);

		// Draw single triangle covering entire screen. See deferred.vert
		vkCmdDraw(commandBuffer, 3, 1, 0, 0);

		EndRendering(context, commandBuffer);
	}

	void CLightingNode::Cleanup(SRuntimeContext* context)
	{
		vkDestroyBuffer(context->m_VulkanDevice, m_DeferredUniformBuffer, nullptr);
		vkFreeMemory(context->m_VulkanDevice, m_DeferredLightBufferMemory, nullptr);

		m_BindlessTable->Release(m_DeferredUniformHandle);
		m_DeferredUniformHandle = {};

		m_DeferredPipeline->Cleanup(context);

		delete m_DeferredPipeline;
	}
}