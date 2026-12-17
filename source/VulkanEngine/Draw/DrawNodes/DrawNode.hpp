#pragma once

#include <typeindex>
#include <vector>

#include <Core/GraphicsContext.hpp>
#include <Core/VulkanGraphicsEngineUtils.hpp>

#include <Managers/InputManager.hpp>
#include <Managers/ModelManager.hpp>
#include <Managers/LightManager.hpp>
#include <Managers/DebugManager.hpp>
#include <Managers/ResourceManager.hpp>
#include <RenderResources.hpp>

/*
	Draw nodes. Used for drawing everything in this engine.
	See all the other *Node.hpp files
*/

namespace NVulkanEngine
{
	enum class EDrawNodes : uint32_t
	{
		Geometry     = 0,
		Terrain      = 1,
		Shadows      = 2,
		Skybox       = 3,
		Lighting     = 4,
		Clouds       = 5,
		PostProcess  = 6,
		Debug        = 7,
		Count
	};

	// How a node uses a resource. I try to infer layout and LoadOp from this
	enum class EResourceAccess : uint8_t
	{
		Read,
		Write,
		WriteCompute,
		ReadWrite,
		ReadWriteCompute,
		Invalid
	};

	struct SRenderResourceUse
	{
		uint32_t        m_ResourceId = UINT32_MAX;
		EResourceAccess m_Access     = EResourceAccess::Invalid;
	};

	struct SGraphicsManagers
	{
		CInputManager*      m_InputManager      = nullptr;
		CModelManager*      m_Modelmanager      = nullptr;
		CLightManager*      m_LightManager      = nullptr;
		CDebugManager*      m_DebugManager      = nullptr;
		CResourceManager*   m_ResourceManager   = nullptr;
	};

	// Put in the body of every node. Gives the debug marker around the node's pass the class name
#define DRAW_NODE(ClassName) 	virtual const char* GetDebugName() const override { return #ClassName; }

	class CDrawNode
	{
	public:
		virtual ~CDrawNode() = default; // Nodes are owned and deleted through CDrawNode pointers by CDrawGraph

		virtual void Init(SRuntimeContext* context, SGraphicsManagers* managers);
		virtual void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers);
		virtual void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer);
		virtual void Cleanup(SRuntimeContext* context);

		virtual const char* GetDebugName() const { return "CDrawNode"; }

		// Render area of the node's pass. The draw graph begins and ends the rendering. Compute nodes get no pass
		virtual VkExtent2D GetRenderExtent(const SRuntimeContext* context) const { return context->m_RenderResolution; }

		template<class TRenderResource>
		void Read()
		{
			SRenderResourceUse resourceUse;
			resourceUse.m_ResourceId = CResourceManager::GetRenderResourceId<TRenderResource>();
			resourceUse.m_Access     = EResourceAccess::Read;
			m_ResourceUses.push_back(resourceUse);
		}

		template<class TRenderResource>
		void Write()
		{
			SRenderResourceUse resourceUse;
			resourceUse.m_ResourceId = CResourceManager::GetRenderResourceId<TRenderResource>();
			resourceUse.m_Access     = EResourceAccess::Write;
			m_ResourceUses.push_back(resourceUse);
		}

		template<class TRenderResource>
		void WriteCompute()
		{
			SRenderResourceUse resourceUse;
			resourceUse.m_ResourceId = CResourceManager::GetRenderResourceId<TRenderResource>();
			resourceUse.m_Access     = EResourceAccess::WriteCompute;
			m_ResourceUses.push_back(resourceUse);
		}

		template<class TRenderResource>
		void ReadWrite()
		{
			SRenderResourceUse resourceUse;
			resourceUse.m_ResourceId = CResourceManager::GetRenderResourceId<TRenderResource>();
			resourceUse.m_Access     = EResourceAccess::ReadWrite;
			m_ResourceUses.push_back(resourceUse);
		}

		template<class TRenderResource>
		void ReadWriteCompute()
		{
			SRenderResourceUse resourceUse;
			resourceUse.m_ResourceId = CResourceManager::GetRenderResourceId<TRenderResource>();
			resourceUse.m_Access     = EResourceAccess::ReadWriteCompute;
			m_ResourceUses.push_back(resourceUse);
		}

		// For ordering that no resource expresses, e.g. this node's Init needs something another node's Init creates
		template<class TNode>
		void RunsAfter()
		{
			m_RunsAfter.push_back(std::type_index(typeid(TNode)));
		}

		const std::vector<SRenderResourceUse>& GetResourceUses() const { return m_ResourceUses; }
		const std::vector<std::type_index>&    GetRunsAfter() const    { return m_RunsAfter; }

	protected:
		void GenerateMipmaps(
			SRuntimeContext* context, 
			VkImage           image, 
			VkFormat          imageFormat, 
			int32_t           texWidth, 
			int32_t           texHeight, 
			uint32_t          mipLevels);

	private:
		std::vector<SRenderResourceUse> m_ResourceUses;
		std::vector<std::type_index>    m_RunsAfter; // Node types this node has to run after
	};
};
