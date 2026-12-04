#pragma once

#include <vulkan/vulkan.h>
#include <Core/GraphicsContext.hpp>

#include <vector>

/*
	One global descriptor set holding arrays of images. Every bindless pipeline uses it as set 0 and
	picks its resources by index, so draw nodes don't need descriptor sets of their own.
	Render resources get their slots from CResourceManager, see CResourceManager::AddRenderResource()
*/

namespace NVulkanEngine
{
	constexpr uint32_t g_MaxBindlessStorageImages = 256;
	constexpr uint32_t g_MaxBindlessSampledImages = 4096;
	constexpr uint32_t g_MaxBindlessUniformBuffers = 256;

	// The value is also the binding in the shader, see the arrays in the shaders
	enum class EBindlessType : uint32_t
	{
		StorageImage  = 0, // layout (set = 0, binding = 0) uniform image2D StorageImages[];
		SampledImage  = 1, // layout (set = 0, binding = 1) uniform sampler2D SampledImages[];
		UniformBuffer = 2, // layout (set = 0, binding = 2) uniform Block { ... } Blocks[];
		Count
	};

	struct SBindlessHandle
	{
		uint32_t      m_Index = UINT32_MAX; // The index to use in the shader
		EBindlessType m_Type  = EBindlessType::Count;

		bool IsValid() const { return m_Index != UINT32_MAX; }
	};

	class CBindlessTable
	{
	public:
		void Init(SRuntimeContext* context);

		SBindlessHandle RegisterStorageImage(SRuntimeContext* context, VkImageView imageView);
		SBindlessHandle RegisterSampledImage(SRuntimeContext* context, VkImageView imageView, VkSampler sampler, VkImageLayout imageLayout);
		SBindlessHandle RegisterUniformBuffer(SRuntimeContext* context, VkBuffer buffer, uint32_t bufferSize);

		// Gives the slot back so it can be reused. Does nothing for an invalid handle
		void Release(SBindlessHandle handle);

		void Bind(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout, VkPipelineBindPoint bindPoint) const;

		VkDescriptorSetLayout GetDescriptorSetLayout() const { return m_DescriptorSetLayout; }

		void Cleanup(SRuntimeContext* context);

	private:
		SBindlessHandle Allocate(EBindlessType type);
		void            WriteDescriptor(SRuntimeContext* context, SBindlessHandle handle, VkDescriptorType descriptorType, const VkDescriptorImageInfo* imageInfo, const VkDescriptorBufferInfo* bufferInfo);

		VkDescriptorPool      m_DescriptorPool      = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_DescriptorSetLayout = VK_NULL_HANDLE;
		VkDescriptorSet       m_DescriptorSet       = VK_NULL_HANDLE; // One set is enough, nothing in it is per frame in flight

		// Next never used slot and the slots that were released, per descriptor type
		uint32_t              m_NextFreeIndex[(uint32_t)EBindlessType::Count] = {};
		std::vector<uint32_t> m_FreeIndices[(uint32_t)EBindlessType::Count];
	};
};
