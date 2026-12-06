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

		const VkFormat sceneColorAttachmentFormat = managers->m_ResourceManager->GetRenderResource<SSceneColor>().m_Format;
		const VkFormat depthFormat = managers->m_ResourceManager->GetRenderResource<SGBufferDepth>().m_Format;

		m_DeferredPipeline = new CPipeline(EPipelineType::GRAPHICS);
		m_DeferredPipeline->SetVertexShader("shaders/deferred.vert.spv");
		m_DeferredPipeline->SetFragmentShader("shaders/deferred.frag.spv");
		m_DeferredPipeline->SetCullingMode(VK_CULL_MODE_FRONT_BIT);
		m_DeferredPipeline->AddColorAttachment(sceneColorAttachmentFormat);
		m_DeferredPipeline->AddDepthAttachment(depthFormat);
		m_DeferredPipeline->CreatePipeline(context, managers->m_ResourceManager->GetBindlessTable());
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

		managers->m_ResourceManager->CopyUniformData(deferredLightingUbo);
	}

	void CLightingNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		using namespace NRenderResources;

		CResourceManager* resourceManager = managers->m_ResourceManager;

		m_DeferredPipeline->BindPipeline(commandBuffer);

		SDeferredLightingPushConstants constants{};
		constants.m_LightingBufferIndex = resourceManager->GetUniformBuffer<SDeferredLightingFragmentUniforms>().m_BindlessHandle.m_Index;
		m_DeferredPipeline->PushBindlessConstants(commandBuffer, resourceManager->GetBindlessConstants());
		m_DeferredPipeline->PushNodeConstants(commandBuffer, &constants, sizeof(constants));

		// Draw single triangle covering entire screen. See deferred.vert
		vkCmdDraw(commandBuffer, 3, 1, 0, 0);
	}

	void CLightingNode::Cleanup(SRuntimeContext* context)
	{
		m_DeferredPipeline->Cleanup(context);

		delete m_DeferredPipeline;
	}
}