#include "Pipeline.hpp"
#include "BindlessTable.hpp"

#include <Core/GraphicsContext.hpp>
#include <Core/VulkanGraphicsEngineUtils.hpp>

#include <array>
#include <string>
#include <cassert>

namespace NVulkanEngine
{
	CPipeline::CPipeline(EPipelineType type)
	{
		m_Type = type;
	}

	void CPipeline::SetDebugName(const std::string& debugName)
	{
		m_DebugName = debugName;
	}

	void CPipeline::SetVertexShader(const std::string& vertexShaderPath)
	{
		m_VertexShaderPath = vertexShaderPath;
	}
	void CPipeline::SetFragmentShader(const std::string& fragmentShaderPath)
	{
		m_FragmentShaderPath = fragmentShaderPath;
	}
	void CPipeline::SetComputeShader(const std::string& computeShaderPath)
	{
		m_ComputeShaderPath = computeShaderPath;
	}

	void CPipeline::SetCullingMode(VkCullModeFlagBits cullMode)
	{
		m_CullMode = cullMode;
	}

	void CPipeline::SetDepthBias(float constantFactor, float slopeFactor)
	{
		m_DepthBiasEnable   = true;
		m_DepthBiasConstant = constantFactor;
		m_DepthBiasSlope    = slopeFactor;
	}

	void CPipeline::SetPremultipliedAlphaBlend(bool enable)
	{
		m_AlphaBlendEnable = enable;
	}

	void CPipeline::SetVertexInput(uint32_t stride, VkVertexInputRate vertexInputRate)
	{
		VkVertexInputBindingDescription vertexInputBindingDescription{};
		vertexInputBindingDescription.binding   = 0;
		vertexInputBindingDescription.stride    = stride;
		vertexInputBindingDescription.inputRate = vertexInputRate;

		m_VertexInputBindingDescription = vertexInputBindingDescription;
	}

	void CPipeline::AddVertexAttribute(uint32_t locationSlot, VkFormat format, uint32_t offset)
	{
		VkVertexInputAttributeDescription vertexAttributeDescription{};
		vertexAttributeDescription.binding  = 0;
		vertexAttributeDescription.location = locationSlot;
		vertexAttributeDescription.format   = format;
		vertexAttributeDescription.offset   = offset;
		
		m_VertexAttributeDescriptions.push_back(vertexAttributeDescription);
	}

	void CPipeline::SetPrimitiveTopology(VkPrimitiveTopology primitiveTopology)
	{
		m_PrimitiveTopology = primitiveTopology; // VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST by default
	}

	void CPipeline::AddColorAttachment(VkFormat colorFormat)
	{
		m_ColorAttachmentFormats.push_back(colorFormat);
	}

	void CPipeline::AddDepthAttachment(VkFormat depthFormat)
	{
		m_DepthAttachmentFormat = depthFormat;
	}

	void CPipeline::CreatePipeline(SRuntimeContext* context, CBindlessTable* bindlessTable)
	{
		// Every pipeline uses the layout of the bindless table, so the table stays bound across pipeline binds. See CBindlessTable::Bind
		m_PipelineLayout = bindlessTable->GetPipelineLayout();

		// Same range as in the shared layout, the push helpers read it
		m_PushConstantsRanges.stageFlags = VK_SHADER_STAGE_ALL;
		m_PushConstantsRanges.offset     = 0;
		m_PushConstantsRanges.size       = g_BindlessPushConstantSize;

		switch (m_Type)
		{
		case EPipelineType::GRAPHICS:
			CreateGraphicsPipeline(context);
			break;
		case EPipelineType::COMPUTE:
			CreateComputePipeline(context);
			break;
		default:
			throw std::runtime_error("unknown pipeline type!");
		}
	}

	void CPipeline::CreateGraphicsPipeline(SRuntimeContext* context)
	{
#if defined(_DEBUG)
		std::cout << "\n --- Creating Graphics pipeline ---" << "\n" << std::endl;
#endif

		VkShaderModule vertexShaderModule   = CreateShaderModule(context->m_VulkanDevice, m_VertexShaderPath);
		VkShaderModule fragmentShaderModule = CreateShaderModule(context->m_VulkanDevice, m_FragmentShaderPath);

		VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
		vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
		vertShaderStageInfo.module = vertexShaderModule;
		vertShaderStageInfo.pName = "main";

		VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
		fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		fragShaderStageInfo.module = fragmentShaderModule;
		fragShaderStageInfo.pName = "main";

		VkPipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageInfo, fragShaderStageInfo };

		VkPipelineVertexInputStateCreateInfo vertexInputInfo{};

		vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		vertexInputInfo.vertexBindingDescriptionCount = 1; // single binding descriptor for now
		vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(m_VertexAttributeDescriptions.size());
		vertexInputInfo.pVertexBindingDescriptions = &m_VertexInputBindingDescription;
		vertexInputInfo.pVertexAttributeDescriptions = m_VertexAttributeDescriptions.data();

		VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
		inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		inputAssembly.topology = m_PrimitiveTopology;
		inputAssembly.primitiveRestartEnable = VK_FALSE;

		VkPipelineViewportStateCreateInfo viewportState{};
		viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		viewportState.viewportCount = 1;
		viewportState.scissorCount = 1;

		VkPipelineRasterizationStateCreateInfo rasterizer{};
		rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterizer.depthClampEnable = VK_FALSE;
		rasterizer.rasterizerDiscardEnable = VK_FALSE;
		rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
		rasterizer.lineWidth = 1.0f;
		rasterizer.depthBiasEnable = m_DepthBiasEnable ? VK_TRUE : VK_FALSE;
		rasterizer.depthBiasConstantFactor = m_DepthBiasConstant;
		rasterizer.depthBiasSlopeFactor = m_DepthBiasSlope;
		rasterizer.depthBiasClamp = 0.0f;

		switch(m_CullMode)
		{
		case VK_CULL_MODE_FRONT_BIT:
			break;
		case VK_CULL_MODE_BACK_BIT:
			break;
		}
		rasterizer.cullMode = m_CullMode;

		rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;

		VkPipelineMultisampleStateCreateInfo multisampling{};
		multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		multisampling.sampleShadingEnable = VK_FALSE;
		multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

		std::vector<VkPipelineColorBlendAttachmentState> colorBlendAttachments(m_ColorAttachmentFormats.size());

		for (uint32_t i = 0; i < m_ColorAttachmentFormats.size(); i++)
		{
			colorBlendAttachments[i].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
			colorBlendAttachments[i].blendEnable = m_AlphaBlendEnable ? VK_TRUE : VK_FALSE;
			colorBlendAttachments[i].srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
			colorBlendAttachments[i].dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			colorBlendAttachments[i].colorBlendOp        = VK_BLEND_OP_ADD;
			colorBlendAttachments[i].srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			colorBlendAttachments[i].dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			colorBlendAttachments[i].alphaBlendOp        = VK_BLEND_OP_ADD;
		}

		VkPipelineColorBlendStateCreateInfo colorBlending{};
		colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		colorBlending.logicOpEnable = VK_FALSE;
		colorBlending.logicOp = VK_LOGIC_OP_COPY;
		colorBlending.attachmentCount = static_cast<uint32_t>(colorBlendAttachments.size());
		colorBlending.pAttachments = colorBlendAttachments.data();
		colorBlending.blendConstants[0] = 0.0f;
		colorBlending.blendConstants[1] = 0.0f;
		colorBlending.blendConstants[2] = 0.0f;
		colorBlending.blendConstants[3] = 0.0f;

		std::array<VkDynamicState, 3> dynamicStates =
		{
			VK_DYNAMIC_STATE_VIEWPORT,
			VK_DYNAMIC_STATE_SCISSOR,
			VK_DYNAMIC_STATE_LINE_WIDTH
		};

		VkPipelineDynamicStateCreateInfo dynamicState{};
		dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
		dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
		dynamicState.pDynamicStates = dynamicStates.data();

		VkPipelineDepthStencilStateCreateInfo depthStencil{};
		depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depthStencil.depthTestEnable = VK_TRUE;
		depthStencil.depthWriteEnable = VK_TRUE;
		depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
		depthStencil.depthBoundsTestEnable = VK_FALSE;
		depthStencil.minDepthBounds = 0.0f; // Optional
		depthStencil.maxDepthBounds = 1.0f; // Optional
		depthStencil.stencilTestEnable = VK_FALSE;
		depthStencil.front = {}; // Optional
		depthStencil.back = {}; // Optional

		VkPipelineRenderingCreateInfo renderingCreateInfo{};	
		renderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
		renderingCreateInfo.colorAttachmentCount = static_cast<uint32_t>(m_ColorAttachmentFormats.size());
		renderingCreateInfo.pColorAttachmentFormats = m_ColorAttachmentFormats.data();
		renderingCreateInfo.depthAttachmentFormat = m_DepthAttachmentFormat;

		VkGraphicsPipelineCreateInfo pipelineInfo{};
		pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
		pipelineInfo.stageCount = 2;
		pipelineInfo.pStages = shaderStages;
		pipelineInfo.pVertexInputState = &vertexInputInfo;
		pipelineInfo.pInputAssemblyState = &inputAssembly;
		pipelineInfo.pViewportState = &viewportState;
		pipelineInfo.pRasterizationState = &rasterizer;
		pipelineInfo.pMultisampleState = &multisampling;
		pipelineInfo.pColorBlendState = &colorBlending;
		pipelineInfo.pDynamicState = &dynamicState;
		pipelineInfo.pDepthStencilState = &depthStencil;
		pipelineInfo.layout = m_PipelineLayout;
		pipelineInfo.renderPass = VK_NULL_HANDLE;  // Don't need this since we are using dynamic rendering :)
		pipelineInfo.pNext = &renderingCreateInfo; // Set this instead!
		pipelineInfo.subpass = 0;
		pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

		if (vkCreateGraphicsPipelines(context->m_VulkanDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_Pipeline) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create graphics pipeline!");
		}

		PFN_vkSetDebugUtilsObjectNameEXT vkSetDebugUtilsObjectNameEXT = (PFN_vkSetDebugUtilsObjectNameEXT)vkGetInstanceProcAddr(context->m_VulkanInstance, "vkSetDebugUtilsObjectNameEXT");
		if (vkSetDebugUtilsObjectNameEXT)
		{
			// Get the file name
			const std::string vertexShaderBase   = m_VertexShaderPath.substr(m_VertexShaderPath.find_last_of("/\\") + 1);
			const std::string fragmentShaderBase = m_FragmentShaderPath.substr(m_FragmentShaderPath.find_last_of("/\\") + 1);
			const std::string vertexShaderName   = "Vertex Shader - "   + vertexShaderBase;
			const std::string fragmentShaderName = "Fragment Shader - " + fragmentShaderBase;
			const std::string pipelineName       = "Pipeline - " + m_DebugName;
			const std::string pipelineLayoutName = "Pipeline Layout - " + m_DebugName;

			VkDebugUtilsObjectNameInfoEXT nameInfo = { VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT };
			nameInfo.objectType   = VK_OBJECT_TYPE_SHADER_MODULE;
			nameInfo.objectHandle = (uint64_t)vertexShaderModule;
			nameInfo.pObjectName  = vertexShaderName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
			nameInfo.objectHandle = (uint64_t)fragmentShaderModule;
			nameInfo.pObjectName  = fragmentShaderName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
			nameInfo.objectType   = VK_OBJECT_TYPE_PIPELINE;
			nameInfo.objectHandle = (uint64_t)m_Pipeline;
			nameInfo.pObjectName  = pipelineName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
			nameInfo.objectType   = VK_OBJECT_TYPE_PIPELINE_LAYOUT;
			nameInfo.objectHandle = (uint64_t)m_PipelineLayout;
			nameInfo.pObjectName  = pipelineLayoutName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
		}

		vkDestroyShaderModule(context->m_VulkanDevice, vertexShaderModule, nullptr);
		vkDestroyShaderModule(context->m_VulkanDevice, fragmentShaderModule, nullptr);
	}

	void CPipeline::CreateComputePipeline(SRuntimeContext* context)
	{
#if defined(_DEBUG)
		std::cout << "\n --- Creating Compute pipeline ---" << "\n" << std::endl;
#endif

		VkShaderModule computeShaderModule = CreateShaderModule(context->m_VulkanDevice, m_ComputeShaderPath);

		VkPipelineShaderStageCreateInfo computeShaderStageInfo{};
		computeShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		computeShaderStageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
		computeShaderStageInfo.module = computeShaderModule;
		computeShaderStageInfo.pName = "main";

		VkComputePipelineCreateInfo pipelineInfo{};
		pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
		pipelineInfo.stage = computeShaderStageInfo;
		pipelineInfo.layout = m_PipelineLayout;
		pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

		if (vkCreateComputePipelines(context->m_VulkanDevice, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &m_Pipeline) != VK_SUCCESS)
		{
			throw std::runtime_error("failed to create compute pipeline!");
		}

		PFN_vkSetDebugUtilsObjectNameEXT vkSetDebugUtilsObjectNameEXT = (PFN_vkSetDebugUtilsObjectNameEXT)vkGetInstanceProcAddr(context->m_VulkanInstance, "vkSetDebugUtilsObjectNameEXT");
		if (vkSetDebugUtilsObjectNameEXT)
		{
			// Get the file name
			const std::string computeShaderBase  = m_ComputeShaderPath.substr(m_ComputeShaderPath.find_last_of("/\\") + 1);
			const std::string computeShaderName  = "Compute Shader - " + computeShaderBase;
			const std::string pipelineName       = "Pipeline - " + m_DebugName;
			const std::string pipelineLayoutName = "Pipeline Layout - " + m_DebugName;

			VkDebugUtilsObjectNameInfoEXT nameInfo = { VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT };
			nameInfo.objectType   = VK_OBJECT_TYPE_SHADER_MODULE;
			nameInfo.objectHandle = (uint64_t)computeShaderModule;
			nameInfo.pObjectName  = computeShaderName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
			nameInfo.objectType   = VK_OBJECT_TYPE_PIPELINE;
			nameInfo.objectHandle = (uint64_t)m_Pipeline;
			nameInfo.pObjectName  = pipelineName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
			nameInfo.objectType   = VK_OBJECT_TYPE_PIPELINE_LAYOUT;
			nameInfo.objectHandle = (uint64_t)m_PipelineLayout;
			nameInfo.pObjectName  = pipelineLayoutName.c_str();
			vkSetDebugUtilsObjectNameEXT(context->m_VulkanDevice, &nameInfo);
		}

		vkDestroyShaderModule(context->m_VulkanDevice, computeShaderModule, nullptr);
	}

	VkPipelineBindPoint CPipeline::GetBindPoint() const
	{
		return m_Type == EPipelineType::COMPUTE ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
	}

	void CPipeline::BindPipeline(SRuntimeContext* context, VkCommandBuffer commandBuffer)
	{
		vkCmdBindPipeline(commandBuffer, GetBindPoint(), m_Pipeline);
	}

	void CPipeline::BindPipeline(VkCommandBuffer commandBuffer)
	{
		vkCmdBindPipeline(commandBuffer, GetBindPoint(), m_Pipeline);
	}

	void CPipeline::PushConstants(VkCommandBuffer commandBuffer, void* data)
	{
		vkCmdPushConstants(commandBuffer, m_PipelineLayout, m_PushConstantsRanges.stageFlags, m_PushConstantsRanges.offset, m_PushConstantsRanges.size, { data });
	}

	void CPipeline::PushBindlessConstants(VkCommandBuffer commandBuffer, const SBindlessPushConstants& bindlessConstants)
	{
		PushConstants(commandBuffer, &bindlessConstants, sizeof(SBindlessPushConstants), 0);
	}

	void CPipeline::PushNodeConstants(VkCommandBuffer commandBuffer, const void* nodeConstants, uint32_t size)
	{
		PushConstants(commandBuffer, nodeConstants, size, sizeof(SBindlessPushConstants));
	}

	void CPipeline::PushConstants(VkCommandBuffer commandBuffer, const void* data, uint32_t size, uint32_t offset)
	{
		assert(offset >= m_PushConstantsRanges.offset && offset + size <= m_PushConstantsRanges.offset + m_PushConstantsRanges.size);
		vkCmdPushConstants(commandBuffer, m_PipelineLayout, m_PushConstantsRanges.stageFlags, offset, size, data);
	}

	void CPipeline::Cleanup(SRuntimeContext* context)
	{
		vkDestroyPipeline(context->m_VulkanDevice, m_Pipeline, nullptr);
		// The pipeline layout belongs to the bindless table
	}
}