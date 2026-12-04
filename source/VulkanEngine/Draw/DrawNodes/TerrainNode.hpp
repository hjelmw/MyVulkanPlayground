#pragma once

#include <Draw/DrawNodes/DrawNode.hpp>

/*
	Draw heightmap terrain into g-buffers
*/

namespace NVulkanEngine
{
	class CPipeline;

	class CTerrainNode : public CDrawNode
	{
	public:
		DRAW_NODE(CTerrainNode)
		CTerrainNode() = default;
		~CTerrainNode() = default;

		virtual void Init(SRuntimeContext* context, SGraphicsManagers* managers)  override;
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer) override;
		virtual void Cleanup(SRuntimeContext* context) override;

		static size_t GetVertexStride();

	private:
		void CreateTerrainVertices(SRuntimeContext* context);

		VkBuffer        m_TerrainVertexBuffer       = VK_NULL_HANDLE;
		VkDeviceMemory  m_TerrainVertexBufferMemory = VK_NULL_HANDLE;

		VkBuffer        m_TerrainIndexBuffer        = VK_NULL_HANDLE;
		VkDeviceMemory  m_TerrainIndexBufferMemory  = VK_NULL_HANDLE;

		// Pipeline & shader binding
		CPipeline* m_TerrainPipeline = nullptr;

		int m_TerrainTextureWidth       = -1;
		int m_TerrainTextureHeight      = -1;
		uint32_t m_NumTerrainVertices   = 0;
		uint32_t m_NumTerrainIndices    = 0;

		// Object space bounds and world transform of the terrain
		glm::AABB m_TerrainBounds       = {};
		glm::mat4 m_TerrainTransform    = glm::identity<glm::mat4>();

		// Registered with the model manager so the shadow pass can draw the terrain
		CModelManager* m_ModelManager   = nullptr;
		CModel*        m_TerrainModel   = nullptr;
	};
}