#pragma once


#include <array>
#include <cstring>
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

namespace NVulkanEngine
{
	class CResourceManager
	{
	public:
		template<class TRenderResource>
		static uint32_t GetRenderResourceId()
		{
			static const uint32_t id = m_NextRenderResourceId++;
			return id;
		}

		template<class TRenderResource>
		static uint32_t GetUniformBufferId()
		{
			static const uint32_t id = m_NextUniformBufferId++;
			return id;
		}

		CResourceManager(VkInstance vulkanInstance);
		~CResourceManager() = default;

		// Creates the bindless table, so it needs the logical device
		void Init(SRuntimeContext* context);

		// The global descriptor table. Every render resource and uniform buffer made here gets a slot in it
		CBindlessTable* GetBindlessTable() { return &m_BindlessTable; }

		template<class TRenderResource>
		SRenderResource AddRenderResource(SRuntimeContext* context,VkSampler sampler,uint32_t width,uint32_t height,VkFormat formatOverride = VK_FORMAT_UNDEFINED)
		{
			static_assert(CRenderResourceTag<TRenderResource>, "Resource tag needs m_DebugName, m_Format, m_Usage and m_InitialState, see RenderResources.hpp");

			const VkFormat format = formatOverride != VK_FORMAT_UNDEFINED ? formatOverride : TRenderResource::m_Format;
			return AddRenderResource(context, GetRenderResourceId<TRenderResource>(), TRenderResource::m_DebugName, sampler, VK_SHADER_STAGE_FRAGMENT_BIT, format, TRenderResource::m_Usage, TRenderResource::m_InitialState, width, height);
		}

		// One buffer per uniform struct type. Persistently mapped, fill it with CopyUniformData
		template<class TUniformBuffer>
		SUniformBufferResource AddUniformBuffer(SRuntimeContext* context, const std::string& debugName)
		{
			return AddUniformBuffer(context, GetUniformBufferId<TUniformBuffer>(), debugName, VkDeviceSize(sizeof(TUniformBuffer)));
		}

		// Returns the resource if it has been created. You cannot modify this
		template<class TRenderResource>
		const SRenderResource& GetRenderResource() const
		{
			return GetRenderResource(GetRenderResourceId<TRenderResource>());
		}

		template<class TUniformBuffer>
		const SUniformBufferResource& GetUniformBuffer() const
		{
			return GetUniformBuffer(GetUniformBufferId<TUniformBuffer>());
		}

		// The size comes from the type so it can't be given a mismatched size
		template<class TUniformBuffer>
		void CopyUniformData(const TUniformBuffer& data)
		{
			const SUniformBufferResource& buffer = GetUniformBuffer(GetUniformBufferId<TUniformBuffer>());
			assert(buffer.m_Mapped && buffer.m_Size == sizeof(TUniformBuffer) && "Uniform buffer was never added. Forgot to call AddUniformBuffer()?");
			memcpy(buffer.m_Mapped, &data, sizeof(TUniformBuffer));
		}

		// Records a barrier and returns the resource in requested state
		template<class TRenderResource>
		SRenderResource TransitionResource(VkCommandBuffer commandBuffer, VkAttachmentLoadOp loadOperation, VkImageLayout wantedState)
		{
			return TransitionResource(commandBuffer, GetRenderResourceId<TRenderResource>(), loadOperation, wantedState);
		}

		SRenderResource AddRenderResource(
			SRuntimeContext*      context,
			uint32_t              resourceId,
			const std::string&    debugName,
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
			SRuntimeContext*   context,
			uint32_t           uniformBufferId,
			const std::string& debugName,
			VkDeviceSize       uniformBufferSize);

		const SUniformBufferResource& GetUniformBuffer(uint32_t uniformBufferId) const;

		void Cleanup(SRuntimeContext* context);
	private:
		void DestroyRenderResource(SRuntimeContext* context, SRenderResource& resource);
		void DestroyUniformBuffer(SRuntimeContext* context, SUniformBufferResource& bufferResource);

		// Shared by every GetRenderResourceId<T>, a static inside the template would be one counter per type
		static inline uint32_t m_NextRenderResourceId = 0;
		static inline uint32_t m_NextUniformBufferId  = 0;

		std::vector<SRenderResource> m_RenderResources;
		std::vector<SUniformBufferResource> m_UniformBufferResources;

		// Hands out the bindless slots of the render resources and buffers
		CBindlessTable m_BindlessTable;

		// To mark attachments with debug names
		PFN_vkSetDebugUtilsObjectNameEXT m_VkSetDebugUtilsObjectNameEXT = nullptr;
	};
};
