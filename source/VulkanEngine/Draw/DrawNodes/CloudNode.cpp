#include "CloudNode.hpp"
#include "Utils/Pipeline.hpp"
#include "Utils/BindlessTable.hpp"
#include "ShaderConstants.hpp"

#include <Scene/Environment.hpp>

#include <imgui.h>

static_assert(MAX_CLOUD_CLUSTERS == NVulkanEngine::g_MaxCloudClusters, "The shader and the environment disagree on the number of cloud volumes");

static float g_CloudDensity    = 0.0065f; // Extinction per world unit at the densest part
static int   g_CloudSteps      = 40;
static int   g_CloudLightSteps = 4;
static float g_CloudMaxDistance = 18000.0f;

namespace NVulkanEngine
{
	void CCloudNode::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		const VkFormat sceneColorFormat = managers->m_ResourceManager->GetRenderResource<NRenderResources::SSceneColor>().m_Format;

		m_CloudPipeline = new CPipeline(EPipelineType::GRAPHICS);
		m_CloudPipeline->SetDebugName("Volumetric Clouds");
		m_CloudPipeline->SetVertexShader("shaders/cloud.vert.spv");
		m_CloudPipeline->SetFragmentShader("shaders/cloud.frag.spv");
		m_CloudPipeline->SetCullingMode(VK_CULL_MODE_NONE);
		m_CloudPipeline->SetPremultipliedAlphaBlend(true);
		m_CloudPipeline->AddColorAttachment(sceneColorFormat);
		m_CloudPipeline->CreatePipeline(context, managers->m_ResourceManager->GetBindlessTable());
	}

	void CCloudNode::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		ImGui::Begin("Clouds");
		ImGui::SliderFloat("Density", &g_CloudDensity, 0.0f, 0.03f, "%.4f");
		ImGui::SliderInt("Steps", &g_CloudSteps, 4, 128);
		ImGui::SliderInt("Light Steps", &g_CloudLightSteps, 1, 6);
		ImGui::SliderFloat("Max Distance", &g_CloudMaxDistance, 2000.0f, 40000.0f);
		ImGui::End();

		const SEnvironment& environment = GetEnvironment();

		SCloudFragmentUniforms cloudUbo{};
		cloudUbo.m_CameraPosition   = managers->m_InputManager->GetCamera()->GetPosition();
		cloudUbo.m_Time             = environment.m_CloudTime;
		cloudUbo.m_LightDirection   = environment.m_LightDirection;
		cloudUbo.m_LightIntensity   = environment.m_LightIntensity;
		cloudUbo.m_LightColor       = environment.m_LightColor;
		cloudUbo.m_AmbientIntensity = environment.m_AmbientIntensity;
		cloudUbo.m_AmbientColor     = environment.m_AmbientColor;
		cloudUbo.m_FogDensity       = environment.m_FogDensity;
		cloudUbo.m_FogColor         = environment.m_FogColor;
		cloudUbo.m_MaxDistance      = g_CloudMaxDistance;
		cloudUbo.m_NumClusters      = (int)glm::min(environment.m_NumCloudClusters, g_MaxCloudClusters);
		cloudUbo.m_NumSteps         = g_CloudSteps;
		cloudUbo.m_NumLightSteps    = g_CloudLightSteps;
		cloudUbo.m_Density          = g_CloudDensity;

		for (int i = 0; i < cloudUbo.m_NumClusters; i++)
			cloudUbo.m_Clusters[i] = environment.m_CloudClusters[i];

		managers->m_ResourceManager->CopyUniformData(cloudUbo);
	}

	void CCloudNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		if (GetEnvironment().m_NumCloudClusters == 0)
			return;

		CCamera* camera = managers->m_InputManager->GetCamera();

		// Same trick as the sky, the rays only need the camera's rotation
		glm::mat4 viewMatrix = camera->GetLookAtMatrix();
		viewMatrix[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);

		SCloudPushConstants constants{};
		constants.m_InvViewProjectionMatrix = glm::inverse(camera->GetProjectionMatrix() * viewMatrix);
		constants.m_CloudBufferIndex        = managers->m_ResourceManager->GetUniformBuffer<SCloudFragmentUniforms>().m_BindlessHandle.m_Index;

		m_CloudPipeline->BindPipeline(commandBuffer);
		m_CloudPipeline->PushBindlessConstants(commandBuffer, managers->m_ResourceManager->GetBindlessConstants());
		m_CloudPipeline->PushNodeConstants(commandBuffer, &constants, sizeof(constants));

		vkCmdDraw(commandBuffer, 3, 1, 0, 0);
	}

	void CCloudNode::Cleanup(SRuntimeContext* context)
	{
		m_CloudPipeline->Cleanup(context);

		delete m_CloudPipeline;
	}
};
