#include "SceneRenderer.hpp"

#include "DrawGraph.hpp"
#include "DrawNodes/GeometryNode.hpp"
#include "DrawNodes/LightingNode.hpp"
#include "DrawNodes/TerrainNode.hpp"
#include "DrawNodes/SkyNode.hpp"
#include "DrawNodes/CloudNode.hpp"
#include "DrawNodes/ShadowNode.hpp"
#include "DrawNodes/PostProcessNode.hpp"
#include "DrawNodes/DebugNode.hpp"

#include <Managers/ResourceManager.hpp>

#include <cassert>

namespace NVulkanEngine
{
	CSceneRenderer::CSceneRenderer()  = default;
	CSceneRenderer::~CSceneRenderer() = default;

	void CSceneRenderer::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		// A fresh graph every time, Cleanup destroys the old nodes when the resolution changes
		m_DrawGraph = std::make_unique<CDrawGraph>();

		ConfigureDrawOrder();

		m_DrawGraph->Compile(managers->m_ResourceManager);
		m_DrawGraph->Init(context, managers);
	}

	void CSceneRenderer::Record(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		assert(m_DrawGraph && "Init the scene renderer before recording");

		// One bind for the whole frame, every pipeline uses the table layout as set 0. See CPipeline::CreatePipeline
		managers->m_ResourceManager->GetBindlessTable()->Bind(commandBuffer);

		m_DrawGraph->UpdateBeforeDraw(context->m_VulkanDevice, managers);
		m_DrawGraph->Draw(context, managers, commandBuffer);
	}

	void CSceneRenderer::Cleanup(SRuntimeContext* context)
	{
		if (!m_DrawGraph)
			return;

		m_DrawGraph->Cleanup(context);
		m_DrawGraph.reset();
	}

	void CSceneRenderer::ConfigureDrawOrder()
	{
		using namespace NRenderResources;

		auto geometryNode = std::make_unique<CGeometryNode>();
		geometryNode->Write<SGBufferPositions>();
		geometryNode->Write<SGBufferNormals>();
		geometryNode->Write<SGBufferAlbedo>();
		geometryNode->Write<SGBufferDepth>();

		auto terrainNode = std::make_unique<CTerrainNode>();
		terrainNode->Write<SGBufferPositions>();
		terrainNode->Write<SGBufferNormals>();
		terrainNode->Write<SGBufferAlbedo>();
		terrainNode->Write<SGBufferDepth>();

		auto shadowNode = std::make_unique<CShadowNode>();
		shadowNode->Write<SSunShadowMap>();
		shadowNode->RunsAfter<CTerrainNode>(); // Shadow node needs the terrain model that the terrain node creates

		auto skyNode = std::make_unique<CSkyNode>();
		skyNode->Read<SGBufferDepth>();
		skyNode->Write<SAtmosphericsSkyBox>();

		auto lightingNode = std::make_unique<CLightingNode>();
		lightingNode->Read<SGBufferPositions>();
		lightingNode->Read<SGBufferNormals>();
		lightingNode->Read<SGBufferAlbedo>();
		lightingNode->Read<SGBufferDepth>();
		lightingNode->Read<SSunShadowMap>();
		lightingNode->Read<SAtmosphericsSkyBox>();
		lightingNode->Write<SSceneColor>();

		// Clouds are blended over the lit scene. They stop at what the g-buffer has in front of them
		auto cloudNode = std::make_unique<CCloudNode>();
		cloudNode->Read<SGBufferPositions>();
		cloudNode->Read<SGBufferDepth>();
		cloudNode->ReadWrite<SSceneColor>();

		auto postProcessNode = std::make_unique<CPostProcessNode>();
		postProcessNode->ReadWriteCompute<SSceneColor>();

		auto debugNode = std::make_unique<CDebugNode>();
		debugNode->ReadWrite<SSceneColor>();

		m_DrawGraph->Add(std::move(geometryNode));
		m_DrawGraph->Add(std::move(terrainNode));
		m_DrawGraph->Add(std::move(shadowNode));
		m_DrawGraph->Add(std::move(skyNode));
		m_DrawGraph->Add(std::move(lightingNode));
		m_DrawGraph->Add(std::move(cloudNode));
		m_DrawGraph->Add(std::move(postProcessNode));
		m_DrawGraph->Add(std::move(debugNode));
	}
};
