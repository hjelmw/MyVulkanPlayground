#include "GeometryNode.hpp"
#include "Utils/Pipeline.hpp"
#include "ShaderConstants.hpp"
#include <imgui.h>

namespace NVulkanEngine
{
	void CGeometryNode::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		using namespace NRenderResources;

		for (uint32_t i = 0; i < managers->m_Modelmanager->GetNumModels(); i++)
		{
			CModel* model = managers->m_Modelmanager->GetModel(i);
			model->CreateGeometryMemoryBuffer(context, (VkDeviceSize)sizeof(SGeometryVertexUniforms));
			model->RegisterGeometryBindless(context, managers->m_BindlessTable);
		}

		VkFormat positionsFormat = managers->m_ResourceManager->Get<SGBufferPositions>().m_Format;
		VkFormat normalsFormat   = managers->m_ResourceManager->Get<SGBufferNormals>().m_Format;
		VkFormat albedoFormat    = managers->m_ResourceManager->Get<SGBufferAlbedo>().m_Format;
		VkFormat depthFormat     = managers->m_ResourceManager->Get<SGBufferDepth>().m_Format;

		m_GeometryPipeline = new CPipeline(EPipelineType::GRAPHICS);
		m_GeometryPipeline->SetVertexShader("shaders/geometry.vert.spv");
		m_GeometryPipeline->SetFragmentShader("shaders/geometry.frag.spv");
		m_GeometryPipeline->SetCullingMode(VK_CULL_MODE_BACK_BIT);
		m_GeometryPipeline->SetVertexInput(sizeof(SModelVertex), VK_VERTEX_INPUT_RATE_VERTEX);
		m_GeometryPipeline->AddVertexAttribute(0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SModelVertex, m_Position));
		m_GeometryPipeline->AddVertexAttribute(1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SModelVertex, m_Color));
		m_GeometryPipeline->AddVertexAttribute(2, VK_FORMAT_R32G32_SFLOAT,    offsetof(SModelVertex, m_TexCoord));
		m_GeometryPipeline->AddVertexAttribute(3, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SModelVertex, m_Normal));
		m_GeometryPipeline->AddVertexAttribute(4, VK_FORMAT_R32G32B32_SFLOAT, offsetof(SModelVertex, m_Tangent));
		m_GeometryPipeline->AddColorAttachment(positionsFormat);
		m_GeometryPipeline->AddColorAttachment(normalsFormat);
		m_GeometryPipeline->AddColorAttachment(albedoFormat);
		m_GeometryPipeline->AddDepthAttachment(depthFormat);
		m_GeometryPipeline->AddPushConstantSlot(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(SGeometryPushConstants), 0);
		m_GeometryPipeline->CreatePipeline(context, managers->m_BindlessTable->GetDescriptorSetLayout());
	}

	void CGeometryNode::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		CCamera* camera = managers->m_InputManager->GetCamera();

		for (uint32_t i = 0; i < managers->m_Modelmanager->GetNumModels(); i++)
		{
			CModel* model = managers->m_Modelmanager->GetModel(i);

			SGeometryVertexUniforms uboModel{};
			uboModel.m_ModelMatrix      = model->GetTransform();
			uboModel.m_ViewMatrix       = camera->GetLookAtMatrix();
			uboModel.m_ProjectionMatrix = camera->GetProjectionMatrix();

			void* data;
			vkMapMemory(logicalDevice, model->GetGeometryMemoryBuffer().m_Memory, 0, sizeof(SGeometryVertexUniforms), 0, &data);
			memcpy(data, &uboModel, sizeof(uboModel));
			vkUnmapMemory(logicalDevice, model->GetGeometryMemoryBuffer().m_Memory);
		}
	}

	void CGeometryNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		CResourceManager* resourceManager = managers->m_ResourceManager;

		SRenderResource positionsAttachment = resourceManager->TransitionResource<NRenderResources::SGBufferPositions>(commandBuffer, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		SRenderResource normalsAttachment   = resourceManager->TransitionResource<NRenderResources::SGBufferNormals>(commandBuffer, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		SRenderResource albedoAttachment    = resourceManager->TransitionResource<NRenderResources::SGBufferAlbedo>(commandBuffer, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		SRenderResource depthAttachment     = resourceManager->TransitionResource<NRenderResources::SGBufferDepth>(commandBuffer, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
		
		std::vector<SRenderResource> renderAttachments = { positionsAttachment, normalsAttachment, albedoAttachment, depthAttachment };

		BeginRendering("GBuffers", context, commandBuffer, renderAttachments);

		m_GeometryPipeline->BindPipeline(commandBuffer);
		managers->m_BindlessTable->Bind(commandBuffer, m_GeometryPipeline->GetPipelineLayout(), m_GeometryPipeline->GetBindPoint());

		for (uint32_t i = 0; i < managers->m_Modelmanager->GetNumModels(); i++)
		{
			CModel* model = managers->m_Modelmanager->GetModel(i);

			//managers->m_DebugManager->DrawDebugAABB(model->GetAABB(), glm::vec3(1.0f, 1.0f, 0.0f));

			model->BindVertexAndIndexBuffers(commandBuffer);
			for (uint32_t j = 0; j < model->GetNumMeshes(); j++)
			{
				SMaterialMesh modelMesh = model->GetMesh(j);
				SGeometryPushConstants material     = model->GetMaterial(modelMesh.m_MaterialId);
				material.m_UseAlbedoTexture = model->GetModelTexture() != nullptr;
				material.m_GeometryBufferIndex = model->GetGeometryBufferIndex();
				material.m_AlbedoTextureIndex  = model->GetAlbedoTextureIndex();

				m_GeometryPipeline->PushConstants(commandBuffer, (void*)&material);
				vkCmdDrawIndexed(commandBuffer, modelMesh.m_NumVertices, 1, modelMesh.m_StartIndex, 0, 0);
			}
		}

		EndRendering(context, commandBuffer);
	}

	void CGeometryNode::Cleanup(SRuntimeContext* context)
	{
		m_GeometryPipeline->Cleanup(context);
	}
};
