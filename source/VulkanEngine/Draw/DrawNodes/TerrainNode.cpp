#include "TerrainNode.hpp"
#include "Utils/Pipeline.hpp"
#include "ShaderConstants.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/gtc/constants.hpp>

namespace NVulkanEngine
{
	namespace
	{
		// The tile is a square of kTileCells x kTileCells quads
		constexpr uint32_t kTileCells      = 512;
		constexpr float    kCellSize       = 150.0f;
		constexpr float    kTileSize       = kTileCells * kCellSize;
		constexpr float    kViewRadius     = 32000.0f; // Beyond this the fog has swallowed the ground. Has to stay below half a tile

		static_assert(kViewRadius < kTileSize * 0.5f, "More than 2x2 tiles could be in view");

		// Heightmap texel (0 to 255) to world height. Sea level is texel 0
		constexpr float kHeightPerTexel = 10.0f;
		constexpr float kSeaShoreTexels = 2.0f; // Texels below this are flattened into the sea so the coast is not a staircase
	}

	struct STerrainVertex
	{
		glm::vec3 m_Position;
		glm::vec3 m_Normal;
	};

	size_t CTerrainNode::GetVertexStride()
	{
		return sizeof(STerrainVertex);
	}

	void CTerrainNode::CreateTerrainVertices(SRuntimeContext* context)
	{
		int textureWidth    = 0;
		int textureHeight   = 0;
		int textureChannels = 0;
		stbi_uc* pixelData = stbi_load("./assets/terrain/iceland_heightmap.png", &textureWidth, &textureHeight, &textureChannels, STBI_rgb_alpha);

		if (!pixelData)
		{
			throw std::runtime_error("failed to load terrain texture image!");
		}

		auto texel = [&](int column, int row)
		{
			column = glm::clamp(column, 0, textureWidth  - 1);
			row    = glm::clamp(row,    0, textureHeight - 1);
			return (float)pixelData[(column + textureWidth * row) * 4];
		};

		auto bilinear = [&](float x, float y)
		{
			x = glm::clamp(x, 0.0f, (float)(textureWidth  - 1));
			y = glm::clamp(y, 0.0f, (float)(textureHeight - 1));
			const int   x0 = (int)std::floor(x);
			const int   y0 = (int)std::floor(y);
			const float fx = x - x0;
			const float fy = y - y0;
			return glm::mix(glm::mix(texel(x0, y0),     texel(x0 + 1, y0),     fx),
			                glm::mix(texel(x0, y0 + 1), texel(x0 + 1, y0 + 1), fx), fy);
		};

		// The heightmap is not square so crop a square out of the middle of it
		const float cropSize    = (float)std::min(textureWidth, textureHeight) - 1.0f;
		const float cropOriginX = ((float)textureWidth  - 1.0f - cropSize) * 0.5f;
		const float cropOriginY = ((float)textureHeight - 1.0f - cropSize) * 0.5f;

		auto cropped = [&](float u, float v)
		{
			return bilinear(cropOriginX + u * cropSize, cropOriginY + v * cropSize);
		};

		// A heightmap does not match up with itself at its edges, so repeating it leaves seams. Blend each point with a copy of the map
		// that is shifted by half a tile. The weight of the unshifted one is 0 on all four edges and the shifted copy has its own
		// edges in the middle where it is weighted out, so the result wraps around without a seam
		auto wrappedHeight = [&](float u, float v)
		{
			u -= std::floor(u);
			v -= std::floor(v);

			const float weightU = 0.5f - 0.5f * std::cos(u * glm::two_pi<float>());
			const float weightV = 0.5f - 0.5f * std::cos(v * glm::two_pi<float>());
			const float weight  = weightU * weightV;

			const float shiftedU = (u + 0.5f) - std::floor(u + 0.5f);
			const float shiftedV = (v + 0.5f) - std::floor(v + 0.5f);

			float texels = glm::mix(cropped(shiftedU, shiftedV), cropped(u, v), weight);
			texels       = std::max(texels - kSeaShoreTexels, 0.0f) * (255.0f / (255.0f - kSeaShoreTexels));

			return s_SeaLevel + texels * kHeightPerTexel;
		};

		const uint32_t verticesPerRow = kTileCells + 1; // The last row and column repeat the first so neighboring tiles meet exactly
		const float    cellInTiles    = 1.0f / (float)kTileCells;

		std::vector<STerrainVertex> terrainVertices;
		std::vector<uint32_t>       terrainIndices;
		terrainVertices.reserve(verticesPerRow * verticesPerRow);
		terrainIndices.reserve(kTileCells * kTileCells * 6);

		for (uint32_t row = 0; row < verticesPerRow; row++)
		{
			for (uint32_t column = 0; column < verticesPerRow; column++)
			{
				const float u = column * cellInTiles;
				const float v = row    * cellInTiles;

				STerrainVertex terrainVertex{};
				terrainVertex.m_Position = glm::vec3(column * kCellSize, wrappedHeight(u, v), row * kCellSize);

				// Slope from the height function itself and not from the neighbors in the array, that way the normals match across tiles as well
				const float slopeX = wrappedHeight(u - cellInTiles, v) - wrappedHeight(u + cellInTiles, v);
				const float slopeZ = wrappedHeight(u, v - cellInTiles) - wrappedHeight(u, v + cellInTiles);
				terrainVertex.m_Normal = glm::normalize(glm::vec3(slopeX, 2.0f * kCellSize, slopeZ));

				terrainVertices.push_back(terrainVertex);
			}
		}

		for (uint32_t row = 0; row < kTileCells; row++)
		{
			for (uint32_t column = 0; column < kTileCells; column++)
			{
				const uint32_t a = column + verticesPerRow * row;
				const uint32_t b = a + verticesPerRow;
				const uint32_t c = a + 1;
				const uint32_t d = b + 1;

				terrainIndices.push_back(a);
				terrainIndices.push_back(b);
				terrainIndices.push_back(c);

				terrainIndices.push_back(c);
				terrainIndices.push_back(b);
				terrainIndices.push_back(d);
			}
		}

		stbi_image_free(pixelData);

		m_NumTerrainVertices = (uint32_t)terrainVertices.size();
		m_NumTerrainIndices  = (uint32_t)terrainIndices.size();

		VkDeviceSize terrainVertexBufferSize = (VkDeviceSize)m_NumTerrainVertices * sizeof(STerrainVertex);
		VkDeviceSize terrainIndexBufferSize  = (VkDeviceSize)m_NumTerrainIndices  * sizeof(uint32_t);

		CreateBufferAndCopyData(
			context,
			m_TerrainVertexBuffer,
			m_TerrainVertexBufferMemory,
			terrainVertices.data(),
			terrainVertexBufferSize,
			VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
		);

		CreateBufferAndCopyData(
			context,
			m_TerrainIndexBuffer,
			m_TerrainIndexBufferMemory,
			terrainIndices.data(),
			terrainIndexBufferSize,
			VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
		);
	}

	void CTerrainNode::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		CreateTerrainVertices(context);

		// Register the tiles as models so the shadow pass can draw them as well. One mesh per tile, the whole index buffer
		m_ModelManager = managers->m_Modelmanager;
		for (uint32_t tile = 0; tile < s_MaxTiles; tile++)
		{
			m_TileModels[tile] = m_ModelManager->RegisterTerrainModel(m_TerrainVertexBuffer, m_TerrainIndexBuffer, m_NumTerrainVertices, m_NumTerrainIndices);
			if (!m_TileModels[tile])
				continue;

			SMaterialMesh tileMesh{};
			tileMesh.m_StartIndex  = 0;
			tileMesh.m_NumVertices = m_NumTerrainIndices;
			m_TileModels[tile]->AddMesh(tileMesh);
			m_TileModels[tile]->SetVisible(false); // UpdateBeforeDraw places the tiles
		}

		// Same render targets as the geometry node so the deferred lighting pass shades the terrain
		const VkFormat positionsFormat = managers->m_ResourceManager->GetRenderResource<NRenderResources::SGBufferPositions>().m_Format;
		const VkFormat normalsFormat   = managers->m_ResourceManager->GetRenderResource<NRenderResources::SGBufferNormals>().m_Format;
		const VkFormat albedoFormat    = managers->m_ResourceManager->GetRenderResource<NRenderResources::SGBufferAlbedo>().m_Format;
		const VkFormat depthFormat     = managers->m_ResourceManager->GetRenderResource<NRenderResources::SGBufferDepth>().m_Format;

		m_TerrainPipeline = new CPipeline(EPipelineType::GRAPHICS);
		m_TerrainPipeline->SetDebugName("Terrain");
		m_TerrainPipeline->SetVertexShader("shaders/terrain.vert.spv");
		m_TerrainPipeline->SetFragmentShader("shaders/terrain.frag.spv");
		m_TerrainPipeline->SetCullingMode(VK_CULL_MODE_BACK_BIT);
		m_TerrainPipeline->SetPrimitiveTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);
		m_TerrainPipeline->SetVertexInput(sizeof(STerrainVertex), VK_VERTEX_INPUT_RATE_VERTEX);
		m_TerrainPipeline->AddVertexAttribute(0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(STerrainVertex, m_Position));
		m_TerrainPipeline->AddVertexAttribute(1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(STerrainVertex, m_Normal));
		m_TerrainPipeline->AddColorAttachment(positionsFormat);
		m_TerrainPipeline->AddColorAttachment(normalsFormat);
		m_TerrainPipeline->AddColorAttachment(albedoFormat);
		m_TerrainPipeline->AddDepthAttachment(depthFormat);
		m_TerrainPipeline->CreatePipeline(context, managers->m_ResourceManager->GetBindlessTable());
	}

	void CTerrainNode::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		const glm::vec3 cameraPosition = managers->m_InputManager->GetCamera()->GetPosition();

		const int firstTileX = (int)std::floor((cameraPosition.x - kViewRadius) / kTileSize);
		const int lastTileX  = (int)std::floor((cameraPosition.x + kViewRadius) / kTileSize);
		const int firstTileZ = (int)std::floor((cameraPosition.z - kViewRadius) / kTileSize);
		const int lastTileZ  = (int)std::floor((cameraPosition.z + kViewRadius) / kTileSize);

		uint32_t numPlacedTiles = 0;
		for (int tileZ = firstTileZ; tileZ <= lastTileZ; tileZ++)
		{
			for (int tileX = firstTileX; tileX <= lastTileX; tileX++)
			{
				if (numPlacedTiles >= s_MaxTiles || !m_TileModels[numPlacedTiles])
					continue;

				CModel* tile = m_TileModels[numPlacedTiles++];
				tile->SetTransform(glm::translate(glm::identity<glm::mat4>(), glm::vec3(tileX * kTileSize, 0.0f, tileZ * kTileSize)));
				tile->SetVisible(true);
			}
		}

		for (uint32_t unused = numPlacedTiles; unused < s_MaxTiles; unused++)
		{
			if (m_TileModels[unused])
				m_TileModels[unused]->SetVisible(false);
		}
	}

	void CTerrainNode::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		CCamera* camera = managers->m_InputManager->GetCamera();
		glm::mat4 cameraViewProjectionMatrix = camera->GetProjectionMatrix() * camera->GetLookAtMatrix();

		m_TerrainPipeline->BindPipeline(commandBuffer);

		VkBuffer vertexBuffer[] = { m_TerrainVertexBuffer };
		VkDeviceSize vertexOffsets[] = { 0 };
		vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffer, vertexOffsets);
		vkCmdBindIndexBuffer(commandBuffer, m_TerrainIndexBuffer, 0, VK_INDEX_TYPE_UINT32);

		for (CModel* tile : m_TileModels)
		{
			if (!tile || !tile->IsVisible())
				continue;

			// Model matrix is separate so the GBuffer gets world space positions for lighting and shadows
			STerrainVertexPushConstants terrainPushConstants{};
			terrainPushConstants.m_ViewProjectionMatrix = cameraViewProjectionMatrix;
			terrainPushConstants.m_ModelMatrix          = tile->GetTransform();
			m_TerrainPipeline->PushConstants(commandBuffer, &terrainPushConstants, sizeof(terrainPushConstants), 0);

			vkCmdDrawIndexed(commandBuffer, m_NumTerrainIndices, 1, 0, 0, 0);
		}
	}

	void CTerrainNode::Cleanup(SRuntimeContext* context)
	{
		// Draw nodes are recreated on resize, so don't leave terrain models with destroyed buffers behind
		for (CModel*& tile : m_TileModels)
		{
			if (tile)
			{
				m_ModelManager->UnregisterTerrainModel(context, tile);
				tile = nullptr;
			}
		}

		vkDestroyBuffer(context->m_VulkanDevice, m_TerrainVertexBuffer, nullptr);
		vkFreeMemory(context->m_VulkanDevice, m_TerrainVertexBufferMemory, nullptr);

		vkDestroyBuffer(context->m_VulkanDevice, m_TerrainIndexBuffer, nullptr);
		vkFreeMemory(context->m_VulkanDevice, m_TerrainIndexBufferMemory, nullptr);

		m_TerrainPipeline->Cleanup(context);
	}

};
