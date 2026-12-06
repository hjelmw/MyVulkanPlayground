#include "ResourceManager.hpp"

#include <Core/VulkanGraphicsEngineUtils.hpp>
#include <backends/imgui_impl_vulkan.h>

#include <algorithm>

namespace NVulkanEngine
{
	CResourceManager::CResourceManager(VkInstance vulkanInstance)
	{
		m_VkSetDebugUtilsObjectNameEXT = (PFN_vkSetDebugUtilsObjectNameEXT)vkGetInstanceProcAddr(vulkanInstance, "vkSetDebugUtilsObjectNameEXT");
	}

	void CResourceManager::Init(SRuntimeContext* context)
	{
		// Create the pools, descriptor layout and main descriptor set
		m_BindlessTable.Init(context);
	}

	SRenderResource CResourceManager::AddRenderResource(
		SRuntimeContext*      context,
		uint32_t              resourceId,
		const std::string&    debugName,
		VkSampler             sampler,
		VkShaderStageFlagBits shaderStageUsageFlags,
		VkFormat              format,
		VkImageUsageFlags     usage,
		VkImageLayout         imageLayout,
		uint32_t              width,
		uint32_t              height)
	{
		SRenderResource renderResource  = CreateRenderResource(context, format, usage, imageLayout, width, height);

		// ImGui allocates a descriptor with VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER where there are some image layouts that are not allowed
		VkImageLayout imGuiImageLayout = renderResource.m_CurrentImageLayout;
		if (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
		{
			imGuiImageLayout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
		}
		else if (usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)
		{
			imGuiImageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		}

		renderResource.m_ImguiDescriptor  = ImGui_ImplVulkan_AddTexture(sampler, renderResource.m_ImageView, imGuiImageLayout);

		// Slots in the global bindless arrays. Which ones the resource gets follows from how the image was created
		if (usage & VK_IMAGE_USAGE_STORAGE_BIT)
		{
			renderResource.m_StorageHandle = m_BindlessTable.RegisterStorageImage(context, renderResource.m_ImageView);
		}
		if (usage & VK_IMAGE_USAGE_SAMPLED_BIT)
		{
			const VkImageLayout sampledLayout = (usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) ? VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			renderResource.m_SampledHandle = m_BindlessTable.RegisterSampledImage(context, renderResource.m_ImageView, sampler, sampledLayout);
		}

		// If no name is provided resource uses default name
		if (debugName.length() > 0)
		{
			memset(renderResource.m_DebugName, 0, 64);
			memcpy(renderResource.m_DebugName, debugName.c_str(), debugName.length());
		}
		if (m_VkSetDebugUtilsObjectNameEXT)
		{
			VkDebugUtilsObjectNameInfoEXT nameInfo = { VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT };
			nameInfo.objectType   = VK_OBJECT_TYPE_IMAGE;
			nameInfo.objectHandle = (uint64_t)renderResource.m_Image;
			nameInfo.pObjectName  = renderResource.m_DebugName;
			m_VkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
		}

		if (resourceId >= m_RenderResources.size())
			m_RenderResources.resize(resourceId + 1);

		m_RenderResources[resourceId] = renderResource;
		return renderResource;
	}

	SUniformBufferResource CResourceManager::AddUniformBuffer(
		SRuntimeContext*   context,
		uint32_t           uniformBufferId,
		const std::string& debugName,
		VkDeviceSize       uniformBufferSize)
	{
		SUniformBufferResource uniformBufferResource{};

		if (debugName.length() > 0)
		{
			memset(uniformBufferResource.m_DebugName, 0, 64);
			memcpy(uniformBufferResource.m_DebugName, debugName.c_str(), std::min<size_t>(debugName.length(), 63));
		}

		uniformBufferResource.m_Buffer = CreateUniformBuffer(context, uniformBufferResource.m_Memory, uniformBufferSize);
		uniformBufferResource.m_Size   = (uint32_t)uniformBufferSize;

		// Host coherent memory so it can stay mapped, CopyUniformData is then just a memcpy
		vkMapMemory(context->m_VulkanDevice, uniformBufferResource.m_Memory, 0, uniformBufferSize, 0, &uniformBufferResource.m_Mapped);

		uniformBufferResource.m_BindlessHandle = m_BindlessTable.RegisterUniformBuffer(context, uniformBufferResource.m_Buffer, (uint32_t)uniformBufferSize);

		if (uniformBufferId >= m_UniformBufferResources.size())
			m_UniformBufferResources.resize(uniformBufferId + 1);

		// Adding the same buffer again replaces it, so give the old slot back first
		SUniformBufferResource& storedResource = m_UniformBufferResources[uniformBufferId];
		m_BindlessTable.Release(storedResource.m_BindlessHandle);
		DestroyUniformBuffer(context, storedResource);

		storedResource = uniformBufferResource;
		return uniformBufferResource;
	}

	const SUniformBufferResource& CResourceManager::GetUniformBuffer(const uint32_t uniformBufferId) const
	{
		assert(uniformBufferId < m_UniformBufferResources.size() && "Uniform buffer was never added. Forgot to call AddUniformBuffer()?");
		return m_UniformBufferResources[uniformBufferId];
	}

	const SRenderResource& CResourceManager::GetRenderResource(const uint32_t resourceId) const
	{
		assert(resourceId < m_RenderResources.size() && "Resource was never added. Forgot to call Add()?");
		return m_RenderResources[resourceId];
	}

	SBindlessPushConstants CResourceManager::GetBindlessConstants() const
	{
		using namespace NRenderResources;

		// Looked up every call so the indices are never stale after the resources are recreated on resize
		SBindlessPushConstants constants{};
		constants.m_SceneColorStorageIndex = GetRenderResource<SSceneColor>().m_StorageHandle.m_Index;
		constants.m_SceneColorIndex        = GetRenderResource<SSceneColor>().m_SampledHandle.m_Index;
		constants.m_GBufferPositionsIndex  = GetRenderResource<SGBufferPositions>().m_SampledHandle.m_Index;
		constants.m_GBufferNormalsIndex    = GetRenderResource<SGBufferNormals>().m_SampledHandle.m_Index;
		constants.m_GBufferAlbedoIndex     = GetRenderResource<SGBufferAlbedo>().m_SampledHandle.m_Index;
		constants.m_GBufferDepthIndex      = GetRenderResource<SGBufferDepth>().m_SampledHandle.m_Index;
		constants.m_ShadowMapIndex         = GetRenderResource<SSunShadowMap>().m_SampledHandle.m_Index;
		constants.m_AtmosphericsIndex      = GetRenderResource<SAtmosphericsSkyBox>().m_SampledHandle.m_Index;
		return constants;
	}

	SRenderResource CResourceManager::TransitionResource(
		VkCommandBuffer    commandBuffer,
		const uint32_t     resourceId,
		VkAttachmentLoadOp loadOperation,
		VkImageLayout      wantedLayout)
	{
		assert(resourceId < m_RenderResources.size() && "Resource was never added");
		SRenderResource& attachment = m_RenderResources[resourceId];

		if (wantedLayout != VK_IMAGE_LAYOUT_UNDEFINED && wantedLayout != attachment.m_CurrentImageLayout)
			TransitionImageLayout(commandBuffer, attachment, wantedLayout, 1);

		attachment.m_RenderAttachmentInfo.loadOp = loadOperation;

		return attachment;
	}

	void CResourceManager::DestroyRenderResource(SRuntimeContext* context, SRenderResource& resource)
	{
		vkDestroyImageView(context->m_VulkanDevice, resource.m_ImageView, nullptr);
		vkDestroyImage(context->m_VulkanDevice, resource.m_Image, nullptr);
		vkFreeMemory(context->m_VulkanDevice, resource.m_Memory, nullptr);

		ImGui_ImplVulkan_RemoveTexture(resource.m_ImguiDescriptor);

		// Release does nothing for resources that never had a slot
		m_BindlessTable.Release(resource.m_StorageHandle);
		m_BindlessTable.Release(resource.m_SampledHandle);
		resource = {};
	}

	void CResourceManager::DestroyUniformBuffer(SRuntimeContext* context, SUniformBufferResource& bufferResource)
	{
		// Safe to call on an empty slot
		if (bufferResource.m_Mapped && bufferResource.m_Memory != VK_NULL_HANDLE)
		{
			vkUnmapMemory(context->m_VulkanDevice, bufferResource.m_Memory);
			bufferResource.m_Mapped = nullptr;
		}
		if (bufferResource.m_Buffer != VK_NULL_HANDLE)
		{
			vkDestroyBuffer(context->m_VulkanDevice, bufferResource.m_Buffer, nullptr);
		}
		if (bufferResource.m_Memory != VK_NULL_HANDLE)
		{
			vkFreeMemory(context->m_VulkanDevice, bufferResource.m_Memory, nullptr);
		}
		bufferResource.m_Buffer = VK_NULL_HANDLE;
		bufferResource.m_Memory = VK_NULL_HANDLE;
	}

	void CResourceManager::Cleanup(SRuntimeContext* context)
	{
		for (SRenderResource& resource : m_RenderResources)
			DestroyRenderResource(context, resource);

		for (SUniformBufferResource& bufferResource : m_UniformBufferResources)
		{
			m_BindlessTable.Release(bufferResource.m_BindlessHandle);
			DestroyUniformBuffer(context, bufferResource);
			bufferResource = {};
		}

		m_BindlessTable.Cleanup(context);
	}
};
