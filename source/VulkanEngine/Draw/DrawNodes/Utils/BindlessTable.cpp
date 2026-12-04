#include "BindlessTable.hpp"

#include <array>
#include <cassert>
#include <stdexcept>

namespace NVulkanEngine
{
	namespace
	{
		constexpr std::array<VkDescriptorType, (uint32_t)EBindlessType::Count> g_DescriptorTypes =
		{
			VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
		};

		constexpr std::array<uint32_t, (uint32_t)EBindlessType::Count> g_DescriptorCounts =
		{
			g_MaxBindlessStorageImages,
			g_MaxBindlessSampledImages,
			g_MaxBindlessUniformBuffers
		};
	}

	void CBindlessTable::Init(SRuntimeContext* context)
	{
		std::array<VkDescriptorSetLayoutBinding, (uint32_t)EBindlessType::Count> bindings{};
		std::array<VkDescriptorBindingFlags,     (uint32_t)EBindlessType::Count> bindingFlags{};
		std::array<VkDescriptorPoolSize,         (uint32_t)EBindlessType::Count> poolSizes{};

		for (uint32_t i = 0; i < (uint32_t)EBindlessType::Count; i++)
		{
			bindings[i].binding         = i;
			bindings[i].descriptorType  = g_DescriptorTypes[i];
			bindings[i].descriptorCount = g_DescriptorCounts[i];
			bindings[i].stageFlags      = VK_SHADER_STAGE_ALL;

			// Partially bound lets slots stay empty, update after bind lets us write slots while frames are in flight
			bindingFlags[i] = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;

			poolSizes[i] = { g_DescriptorTypes[i], g_DescriptorCounts[i] };
		}

		VkDescriptorSetLayoutBindingFlagsCreateInfo flagsInfo{};
		flagsInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
		flagsInfo.bindingCount  = (uint32_t)bindingFlags.size();
		flagsInfo.pBindingFlags = bindingFlags.data();

		VkDescriptorSetLayoutCreateInfo layoutInfo{};
		layoutInfo.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		layoutInfo.pNext        = &flagsInfo;
		layoutInfo.flags        = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
		layoutInfo.bindingCount = (uint32_t)bindings.size();
		layoutInfo.pBindings    = bindings.data();

		if (vkCreateDescriptorSetLayout(context->m_VulkanDevice, &layoutInfo, nullptr, &m_DescriptorSetLayout) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create bindless descriptor set layout!");
		}

		VkDescriptorPoolCreateInfo poolInfo{};
		poolInfo.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
		poolInfo.flags         = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
		poolInfo.maxSets       = 1;
		poolInfo.poolSizeCount = (uint32_t)poolSizes.size();
		poolInfo.pPoolSizes    = poolSizes.data();

		if (vkCreateDescriptorPool(context->m_VulkanDevice, &poolInfo, nullptr, &m_DescriptorPool) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create bindless descriptor pool!");
		}

		VkDescriptorSetAllocateInfo allocInfo{};
		allocInfo.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		allocInfo.descriptorPool     = m_DescriptorPool;
		allocInfo.descriptorSetCount = 1;
		allocInfo.pSetLayouts        = &m_DescriptorSetLayout;

		if (vkAllocateDescriptorSets(context->m_VulkanDevice, &allocInfo, &m_DescriptorSet) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to allocate bindless descriptor set!");
		}

		VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
		pipelineLayoutInfo.sType          = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		pipelineLayoutInfo.setLayoutCount = 1;
		pipelineLayoutInfo.pSetLayouts    = &m_DescriptorSetLayout;

		VkPushConstantRange pushConstantRange{};
		pushConstantRange.stageFlags = VK_SHADER_STAGE_ALL;
		pushConstantRange.offset     = 0;
		pushConstantRange.size       = g_BindlessPushConstantSize;
		pipelineLayoutInfo.pushConstantRangeCount = 1;
		pipelineLayoutInfo.pPushConstantRanges    = &pushConstantRange;

		if (vkCreatePipelineLayout(context->m_VulkanDevice, &pipelineLayoutInfo, nullptr, &m_PipelineLayout) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create bindless pipeline layout!");
		}
	}

	SBindlessHandle CBindlessTable::Allocate(EBindlessType type)
	{
		const uint32_t typeIndex = (uint32_t)type;

		SBindlessHandle handle;
		handle.m_Type = type;

		if (!m_FreeIndices[typeIndex].empty())
		{
			handle.m_Index = m_FreeIndices[typeIndex].back();
			m_FreeIndices[typeIndex].pop_back();
		}
		else
		{
			handle.m_Index = m_NextFreeIndex[typeIndex]++;
		}

		assert(handle.m_Index < g_DescriptorCounts[typeIndex] && "Out of bindless slots, raise the g_MaxBindless* constants");
		return handle;
	}

	void CBindlessTable::WriteDescriptor(SRuntimeContext* context, SBindlessHandle handle, VkDescriptorType descriptorType, const VkDescriptorImageInfo* imageInfo, const VkDescriptorBufferInfo* bufferInfo)
	{
		VkWriteDescriptorSet write{};
		write.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		write.dstSet          = m_DescriptorSet;
		write.dstBinding      = (uint32_t)handle.m_Type;
		write.dstArrayElement = handle.m_Index; // The slot in the shader array
		write.descriptorCount = 1;
		write.descriptorType  = descriptorType;
		write.pImageInfo      = imageInfo;  // Only one of these is set, depending on the descriptor type
		write.pBufferInfo     = bufferInfo;

		vkUpdateDescriptorSets(context->m_VulkanDevice, 1, &write, 0, nullptr);
	}

	SBindlessHandle CBindlessTable::RegisterStorageImage(SRuntimeContext* context, VkImageView imageView)
	{
		const SBindlessHandle handle = Allocate(EBindlessType::StorageImage);

		// Storage images are always accessed in the general layout and have no sampler
		VkDescriptorImageInfo imageInfo{};
		imageInfo.imageView   = imageView;
		imageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

		WriteDescriptor(context, handle, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &imageInfo, nullptr);
		return handle;
	}

	SBindlessHandle CBindlessTable::RegisterSampledImage(SRuntimeContext* context, VkImageView imageView, VkSampler sampler, VkImageLayout imageLayout)
	{
		const SBindlessHandle handle = Allocate(EBindlessType::SampledImage);

		VkDescriptorImageInfo imageInfo{};
		imageInfo.sampler     = sampler;
		imageInfo.imageView   = imageView;
		imageInfo.imageLayout = imageLayout; // Make sure to transition the resource into this layout before it's read

		WriteDescriptor(context, handle, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &imageInfo, nullptr);
		return handle;
	}

	SBindlessHandle CBindlessTable::RegisterUniformBuffer(SRuntimeContext* context, VkBuffer buffer, uint32_t bufferSize)
	{
		const SBindlessHandle handle = Allocate(EBindlessType::UniformBuffer);

		VkDescriptorBufferInfo bufferInfo{};
		bufferInfo.buffer = buffer;
		bufferInfo.offset = 0;
		bufferInfo.range  = bufferSize;

		WriteDescriptor(context, handle, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &bufferInfo);
		return handle;
	}

	void CBindlessTable::Release(SBindlessHandle handle)
	{
		if (handle.IsValid())
		{
			m_FreeIndices[(uint32_t)handle.m_Type].push_back(handle.m_Index);
		}
	}

	void CBindlessTable::Bind(VkCommandBuffer commandBuffer) const
	{
		vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_PipelineLayout, 0, 1, &m_DescriptorSet, 0, nullptr);
		vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,  m_PipelineLayout, 0, 1, &m_DescriptorSet, 0, nullptr);
	}

	void CBindlessTable::Cleanup(SRuntimeContext* context)
	{
		vkDestroyPipelineLayout(context->m_VulkanDevice, m_PipelineLayout, nullptr);
		vkDestroyDescriptorPool(context->m_VulkanDevice, m_DescriptorPool, nullptr);
		vkDestroyDescriptorSetLayout(context->m_VulkanDevice, m_DescriptorSetLayout, nullptr);

		m_DescriptorPool      = VK_NULL_HANDLE;
		m_DescriptorSetLayout = VK_NULL_HANDLE;
		m_DescriptorSet       = VK_NULL_HANDLE;
		m_PipelineLayout      = VK_NULL_HANDLE;
	}
};
