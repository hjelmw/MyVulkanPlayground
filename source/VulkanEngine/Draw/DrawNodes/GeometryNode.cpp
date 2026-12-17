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
			model->RegisterGeometryBindless(context, managers->m_ResourceManager->GetBindlessTable());
		}

		VkFormat positionsFormat = managers->m_ResourceManager->GetRenderResource<SGBufferPositions>().m_Format;
		VkFormat normalsFormat   = managers->m_ResourceManager->GetRenderResource<SGBufferNormals>().m_Format;
		VkFormat albedoFormat    = managers->m_ResourceManager->GetRenderResource<SGBufferAlbedo>().m_Format;
		VkFormat depthFormat     = managers->m_ResourceManager->GetRenderResource<SGBufferDepth>().m_Format;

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
		m_GeometryPipeline->CreatePipeline(context, managers->m_ResourceManager->GetBindlessTable());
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

		m_GeometryPipeline->BindPipeline(commandBuffer);
		m_GeometryPipeline->PushBindlessConstants(commandBuffer, resourceManager->GetBindlessConstants());

		for (uint32_t i = 0; i < managers->m_Modelmanager->GetNumModels(); i++)
		{
			CModel* model = managers->m_Modelmanager->GetModel(i);
			if (!model->IsVisible())
				continue;

			//managers->m_DebugManager->DrawDebugAABB(model->GetAABB(), glm::vec3(1.0f, 1.0f, 0.0f));

			model->BindVertexAndIndexBuffers(commandBuffer);
			for (uint32_t j = 0; j < model->GetNumMeshes(); j++)
			{
				SMaterialMesh modelMesh = model->GetMesh(j);
				SGeometryPushConstants material     = model->GetMaterial(modelMesh.m_MaterialId);
				material.m_UseAlbedoTexture = model->GetModelTexture() != nullptr;
				material.m_GeometryBufferIndex = model->GetGeometryBufferIndex();
				material.m_AlbedoTextureIndex  = model->GetAlbedoTextureIndex();

				m_GeometryPipeline->PushNodeConstants(commandBuffer, &material, sizeof(material));
				vkCmdDrawIndexed(commandBuffer, modelMesh.m_NumVertices, 1, modelMesh.m_StartIndex, 0, 0);
			}
		}
	}

	void CGeometryNode::Cleanup(SRuntimeContext* context)
	{
		m_GeometryPipeline->Cleanup(context);
	}
};
