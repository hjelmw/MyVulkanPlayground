#pragma once


#include <array>
#include <cassert>
#include <string>
#include <vector>

#include <Core/GraphicsContext.hpp>
#include <Core/VulkanGraphicsEngineUtils.hpp>

#include <RenderResources.hpp>
#include <ShaderConstants.hpp>

/*
	resource manager holds all the possible render to textures and keeps track of their states for you.
	Render resources are keyed by tag type, see RenderResources.hpp
*/

enum class EBufferIndices : uint32_t
{
	Geometry     = 0,
	Shadows      = 1,
	Atmospherics = 2,
	Terrain      = 3,
	DebugLines   = 4,
	Count        = 5,
};

namespace NVulkanEngine
{
	class CResourceManager
	{
	public:
		template<class TRenderResource>
		static uint32_t GetResourceId()
		{
			static const uint32_t id = m_NextRenderResourceId++;
			return id;
		}

		CResourceManager(VkInstance vulkanInstance);
		~CResourceManager() = default;

		// Creates the bindless table, so it needs the logical device
		void Init(SRuntimeContext* context);

		// The global descriptor table. Every render resource and uniform buffer made here gets a slot in it
		CBindlessTable* GetBindlessTable() { return &m_BindlessTable; }

		template<class TRenderResource>
		SRenderResource Add(SRuntimeContext* context,VkSampler sampler,uint32_t width,uint32_t height,VkFormat formatOverride = VK_FORMAT_UNDEFINED)
		{
			static_assert(CRenderResourceTag<TRenderResource>, "Resource tag needs m_DebugName, m_Format, m_Usage and m_InitialState, see RenderResources.hpp");

			const VkFormat format = formatOverride != VK_FORMAT_UNDEFINED ? formatOverride : TRenderResource::m_Format;
			return AddRenderResource(context, GetResourceId<TRenderResource>(), TRenderResource::m_DebugName, sampler, VK_SHADER_STAGE_FRAGMENT_BIT, format, TRenderResource::m_Usage, TRenderResource::m_InitialState, width, height);
		}

		// Returns the resource if it has been created. You cannot modify this
		template<class TRenderResource>
		const SRenderResource& Get() const
		{
			return GetRenderResource(GetResourceId<TRenderResource>());
		}

		// Records a barrier and returns the resource in requested state
		template<class TRenderResource>
		SRenderResource TransitionResource(VkCommandBuffer commandBuffer, VkAttachmentLoadOp loadOperation, VkImageLayout wantedState)
		{
			return TransitionResource(commandBuffer, GetResourceId<TRenderResource>(), loadOperation, wantedState);
		}

		SRenderResource AddRenderResource(
			SRuntimeContext*      context,
			uint32_t              resourceId,
			const std::string     debugName,
			VkSampler             sampler,
			VkShaderStageFlagBits shaderStageUsageFlags,
			VkFormat              format,
			VkImageUsageFlags     usage,
			VkImageLayout         imageLayout,
			uint32_t              width,
			uint32_t              height);

		const SRenderResource& GetRenderResource(uint32_t resourceId) const;
		const std::vector<SRenderResource>& GetRenderResources() const { return m_RenderResources; }

		// The bindless slots of all the render resources, for the push constants every bindless pipeline gets. Needs all of them to be added
		SBindlessPushConstants GetBindlessConstants() const;

		SRenderResource TransitionResource(VkCommandBuffer commandBuffer, uint32_t resourceId, VkAttachmentLoadOp loadOperation, VkImageLayout wantedState);

		SUniformBufferResource AddUniformBuffer(
			SRuntimeContext* context,
			const std::string& debugName,
			EBufferIndices     uniformBufferIndex,
			VkDeviceSize       uniformBufferSize);

		// Returns the buffer if it has been created. You cannot modify this
		const SUniformBufferResource GetBufferResource(EBufferIndices bufferIndex);

		const std::array<SUniformBufferResource, (uint32_t)EBufferIndices::Count> GetBufferResources();

		void Cleanup(SRuntimeContext* context);
	private:
		void DestroyRenderResource(SRuntimeContext* context, SRenderResource& resource);
		void DestroyUniformBuffer(SRuntimeContext* context, SUniformBufferResource& bufferResource);

		// Shared by every GetResourceId<T>, a static inside the template would be one counter per type
		static inline uint32_t m_NextRenderResourceId = 0;

		std::vector<SRenderResource> m_RenderResources;
		std::array<SUniformBufferResource, (uint32_t)EBufferIndices::Count>   m_BufferResources = {};

		// Hands out the bindless slots of the render resources and buffers
		CBindlessTable m_BindlessTable;

		// To mark attachments with debug names
		PFN_vkSetDebugUtilsObjectNameEXT m_VkSetDebugUtilsObjectNameEXT = nullptr;
	};
};
