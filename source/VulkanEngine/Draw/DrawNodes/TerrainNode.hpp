#pragma once

#include <array>

#include <Draw/DrawNodes/DrawNode.hpp>

/*
	Draw heightmap terrain into g-buffers.
	The heightmap is turned into one square tile that wraps around on all four sides, so the same tile can be repeated forever.
	Every frame the (up to) four tiles around the camera are placed, which is what makes the ground endless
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
		virtual void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers) override;
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer) override;
		virtual void Cleanup(SRuntimeContext* context) override;

		static size_t GetVertexStride();

		// Y of the sea surface. Terrain at this height is water
		static constexpr float s_SeaLevel = -640.0f;

	private:
		void CreateTerrainVertices(SRuntimeContext* context);

		static constexpr uint32_t s_MaxTiles = 4; // A view radius smaller than half a tile never sees more than 2x2 tiles

		VkBuffer        m_TerrainVertexBuffer       = VK_NULL_HANDLE;
		VkDeviceMemory  m_TerrainVertexBufferMemory = VK_NULL_HANDLE;

		VkBuffer        m_TerrainIndexBuffer        = VK_NULL_HANDLE;
		VkDeviceMemory  m_TerrainIndexBufferMemory  = VK_NULL_HANDLE;

		// Pipeline & shader binding
		CPipeline* m_TerrainPipeline = nullptr;

		uint32_t m_NumTerrainVertices   = 0;
		uint32_t m_NumTerrainIndices    = 0;

		// Each tile is a model so the shadow pass can draw it. They all share the vertex and index buffers
		CModelManager*                      m_ModelManager = nullptr;
		std::array<CModel*, s_MaxTiles>     m_TileModels   = {};
	};
}
