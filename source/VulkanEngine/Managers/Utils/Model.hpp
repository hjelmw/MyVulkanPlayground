#pragma once

#include <Core/VulkanGraphicsEngineUtils.hpp>
#include <Core/GraphicsContext.hpp>
#include <Managers/Utils/Texture.hpp>
#include <ShaderConstants.hpp>

#include <glm/glm.hpp>
#include <glm/gtx/hash.hpp>
#include <glm-aabb/AABB.hpp>

#include <vector>

/* 
	A model is a collection of meshes with vertices to be rendered. One material per mesh
	Right now either loaded from disk or created from heightmap data.
*/

struct SModelVertex
{
	glm::vec3 m_Position = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec3 m_Color    = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec2 m_TexCoord = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec3 m_Normal   = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec3 m_Tangent  = glm::vec3(0.0f, 0.0f, 0.0f);

	bool operator==(const SModelVertex& other) const {
		return m_Position == other.m_Position &&
		m_Color == other.m_Color              &&
		m_TexCoord == other.m_TexCoord        &&
		m_Normal == other.m_Normal;
	}
};

// Hash function for storing unique vertices in unordered_map
namespace std {
	template<> struct hash<SModelVertex> {
		size_t operator()(SModelVertex const& vertex) const {
			return ((hash<glm::vec3>()(vertex.m_Position + vertex.m_Color + vertex.m_Normal)));
		}
	};
};

struct SDescriptorSets
{
	std::vector<VkDescriptorSet>      m_DescriptorSets   = { VK_NULL_HANDLE };
	std::vector<VkWriteDescriptorSet> m_WriteDescriptors = { };
};

// Unifom buffer object and its device memory
struct SUniformMemoryBuffer
{
	VkBuffer       m_Buffer = VK_NULL_HANDLE;
	VkDeviceMemory m_Memory = VK_NULL_HANDLE;

};

// A mesh is a subset of polygons inside the model. Model is split up this way to handle multiple materials per mdel
struct SMaterialMesh
{
	int      m_MaterialId = -1;
	uint32_t m_StartIndex = 0;
	uint32_t m_NumVertices = 0;
};

namespace NVulkanEngine
{
	class CModel
	{
	public:
		CModel() = default;
		~CModel() = default;

		// Loads the model and creates meshes. Initializes vertex and index buffers and assigns materials for them
		void               CreateModelMeshes(SRuntimeContext* context);
		void               SetModelFilepath(const std::string& modelFilepath, const std::string materialSearchPath);
		void               SetModelTexturePath(const std::string& modeTexturePath);

		void               SetModelFromVertexAndIndexBuffers(VkBuffer terrainVertexBuffer, VkBuffer terrainIndexBuffer, uint32_t numTerrainVertices, uint32_t numTerrainIndices);
		void               AddMesh(const SMaterialMesh& mesh);

		std::string        GetModelTexturePath();

		SDescriptorSets&   GetDescriptorSetsRef();
		SDescriptorSets    GetDescriptorSets();

		glm::mat4          GetTransform();
		void               SetTransform(glm::mat4 transform);

		// Invisible models are skipped by the geometry and shadow passes. The game pools its dynamic objects this way
		bool               IsVisible() const { return m_Visible; }
		void               SetVisible(bool visible) { m_Visible = visible; }

		glm::AABB          GetAABB();
		void               SetAABB(const glm::AABB& aabb);

		void               SetUsesModelTexture(bool uses_texture);
		bool               UsesModelTexture();

		CTexture*          GetModelTexture();
		void               SetModelTexture(CTexture* texture);

		// Registers the geometry UBO and the model texture (if there is one) in the bindless table. Needs the buffer from CreateGeometryMemoryBuffer
		void               RegisterGeometryBindless(SRuntimeContext* context, CBindlessTable* bindlessTable);
		// Registers the shadow UBO in the bindless table. Needs the buffer from CreateShadowMemoryBuffer
		void               RegisterShadowBindless(SRuntimeContext* context, CBindlessTable* bindlessTable);

		// Slots in the bindless arrays to hand to the shaders
		uint32_t           GetGeometryBufferIndex() const { return m_GeometryBufferHandle.m_Index; }
		uint32_t           GetAlbedoTextureIndex() const  { return m_AlbedoTextureHandle.m_Index; } // Invalid if the model has no texture
		uint32_t           GetShadowBufferIndex() const   { return m_ShadowBufferHandle.m_Index; }

		// Creates the geometry and shadow UBOs. Fetch with functions just below this
		void               CreateGeometryMemoryBuffer(SRuntimeContext* context, const VkDeviceSize size);
		void               CreateShadowMemoryBuffer(SRuntimeContext* context, const VkDeviceSize size);

		SUniformMemoryBuffer GetGeometryMemoryBuffer();
		SUniformMemoryBuffer GetShadowMemoryBuffer();

		uint32_t           GetNumMeshes();
		SMaterialMesh      GetMesh(const uint32_t index);
		
		uint32_t           GetTotalNumIndices();

		// Get number of indices of model
		SGeometryPushConstants     GetMaterial(uint32_t materialId);

		// Bind vertex and index buffers for a mesh
		void               BindVertexAndIndexBuffers(VkCommandBuffer commandBuffer);

		// Cleanup model and meshes
		void               Cleanup(SRuntimeContext* context);
	private:
		std::string            m_ModelFilepath      = "Uninitialized";
		std::string            m_MaterialFilepath   = "Uninitialized";
		std::string            m_ModelTexturePath   = "Uninitialized";

		std::vector<SMaterialMesh>          m_Meshes        = {};
		std::vector<SGeometryPushConstants>         m_Materials     = {};
			
		std::vector<SModelVertex>   m_Vertices      = {};
		std::vector<uint32_t>       m_Indices       = {};

		glm::mat4              m_Transform          = glm::identity<glm::mat4>();
		glm::AABB              m_ModelAABB          = {};

		SDescriptorSets        m_DescriptorSets     = {};

		VkBuffer               m_VertexBuffer       = VK_NULL_HANDLE;
		VkDeviceMemory         m_VertexBufferMemory = VK_NULL_HANDLE;

		uint32_t               m_NumVertices        = 0;
		uint32_t               m_NumIndices         = 0;

		VkBuffer               m_IndexBuffer        = VK_NULL_HANDLE;
		VkDeviceMemory         m_IndexBufferMemory  = VK_NULL_HANDLE;

		// UBOs
		SUniformMemoryBuffer   m_GeometryBuffer     = {};
		SUniformMemoryBuffer   m_ShadowBuffer       = {};

		uint32_t               m_GeometryBufferSize = 0;
		uint32_t               m_ShadowBufferSize   = 0;

		bool                   m_UsesModelTexture   = false;
		CTexture*              m_ModelTexture       = nullptr;

		bool                   m_IsTerrainModel     = false;
		bool                   m_Visible            = true;

		// Slots in the bindless table. Cleanup doesn't get the table so the model remembers it
		CBindlessTable*        m_BindlessTable      = nullptr;
		SBindlessHandle        m_GeometryBufferHandle = {};
		SBindlessHandle        m_AlbedoTextureHandle  = {};
		SBindlessHandle        m_ShadowBufferHandle   = {};

		// Load a model .obj file using relative path
		bool LoadModel(const std::string modelFilepath, const std::string materialSearchPath);
		void CreateVertexBuffer(SRuntimeContext* context);
		void CreateIndexBuffer(SRuntimeContext* context);

		// Generate a normal vector given 3 points (vertices)
		glm::vec3 GenerateNormal(glm::vec3 v0, glm::vec3 v1, glm::vec3 v2);
	};
}
