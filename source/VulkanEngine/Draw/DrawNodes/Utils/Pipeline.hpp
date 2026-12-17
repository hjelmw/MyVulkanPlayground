#pragma once

#include <vulkan/vulkan.h>
#include <Core/GraphicsContext.hpp>
#include <ShaderConstants.hpp>

#include <array>
#include <string>
#include <vector>

/*
	A wrapper for VKPipeline and layout. Set shaders and attachments. Pretty basic right now
*/

enum class EPipelineType
{
	GRAPHICS = 0,
	COMPUTE = 1,
	COUNT = 2,
};

namespace NVulkanEngine
{
	class CBindlessTable;

	class CPipeline
	{
	public:
		CPipeline(EPipelineType type);
		~CPipeline() = default;

		// Not copyable
		CPipeline(const CPipeline&) = delete;
		CPipeline& operator=(const CPipeline&) = delete;

		void SetDebugName(const std::string& debugName);

		// Shaders
		void SetVertexShader(const std::string& vertexShaderPath);
		void SetFragmentShader(const std::string& fragmentShaderPath);
		void SetComputeShader(const std::string& computeShaderPath);

		// Vertex info
		void SetVertexInput(uint32_t stride, VkVertexInputRate vertexInputRate);
		void AddVertexAttribute(uint32_t locationSlot, VkFormat format, uint32_t offset);

		// Pipeline states
		void SetPrimitiveTopology(VkPrimitiveTopology primitiveTopology);
		void SetCullingMode(VkCullModeFlagBits cullMode);
		void SetDepthBias(float constantFactor, float slopeFactor);
		// Blends the color attachments over what is already in them. Output must be premultiplied (rgb already multiplied by alpha)
		void SetPremultipliedAlphaBlend(bool enable);

		// Shader outputs
		void AddColorAttachment(VkFormat colorFormat);
		void AddDepthAttachment(VkFormat depthFormat);

		void CreatePipeline(SRuntimeContext* context, CBindlessTable* bindlessTable);

		VkPipelineLayout GetPipelineLayout() { return m_PipelineLayout; };
		VkPipelineBindPoint GetBindPoint() const;

		void BindPipeline(SRuntimeContext* context, VkCommandBuffer commandBuffer);
		void BindPipeline(VkCommandBuffer commandBuffer);
		// Pushes the whole range
		void PushConstants(VkCommandBuffer, void* pushConstantData);
		// Pushes a part of the range, e.g. the bindless indices at offset 0 and the node constants after them
		void PushConstants(VkCommandBuffer, const void* pushConstantData, uint32_t size, uint32_t offset);
		// Push the bindless indices (offset 0) and the node specific constants that follow them. Push the indices after every pipeline bind
		void PushBindlessConstants(VkCommandBuffer, const SBindlessPushConstants& bindlessConstants);
		void PushNodeConstants(VkCommandBuffer, const void* nodeConstants, uint32_t size);

		void Cleanup(SRuntimeContext* context);
	private:
		EPipelineType m_Type = EPipelineType::COUNT;

		void CreateGraphicsPipeline(SRuntimeContext* context);
		void CreateComputePipeline(SRuntimeContext* context);

		VkVertexInputBindingDescription m_VertexInputBindingDescription = {};
		std::vector<VkVertexInputAttributeDescription> m_VertexAttributeDescriptions    = {};

		std::string           m_DebugName              = "";
		std::string           m_VertexShaderPath       = "";
		std::string           m_FragmentShaderPath     = "";
		std::string           m_ComputeShaderPath      = "";

		VkFormat              m_DepthAttachmentFormat  = VK_FORMAT_UNDEFINED;
		std::vector<VkFormat> m_ColorAttachmentFormats = {};

		VkCullModeFlagBits    m_CullMode               = VK_CULL_MODE_BACK_BIT;

		bool                  m_AlphaBlendEnable       = false;

		bool                  m_DepthBiasEnable        = false;
		float                 m_DepthBiasConstant      = 0.0f;
		float                 m_DepthBiasSlope         = 0.0f;

		VkPushConstantRange   m_PushConstantsRanges    = {};

		VkPrimitiveTopology   m_PrimitiveTopology      = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

		VkPipelineLayout      m_PipelineLayout         = VK_NULL_HANDLE;
		VkPipeline		      m_Pipeline               = VK_NULL_HANDLE;
	};

};