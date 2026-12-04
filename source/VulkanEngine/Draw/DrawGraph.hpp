#pragma once

#include <memory>
#include <vector>

#include "DrawNodes/DrawNode.hpp"

/*
	Holds a sorted list of draw nodes and uses it to decide order of execution and transition of resources
*/

namespace NVulkanEngine
{
	class CDrawGraph
	{
	public:
		void Add(std::unique_ptr<CDrawNode> node); // The graph takes ownership of the node
		void Compile(const CResourceManager* resourceManager); // Needs the resources to tell depth from color images

		void Init(SRuntimeContext* context, SGraphicsManagers* managers);
		void UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers);
		void Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer);

		void Cleanup(SRuntimeContext* context);

	private:
		struct SResourceTransition
		{
			uint32_t           m_ResourceId = UINT32_MAX;
			VkImageLayout      m_NewLayout  = VK_IMAGE_LAYOUT_UNDEFINED;
			VkAttachmentLoadOp m_LoadOp     = VK_ATTACHMENT_LOAD_OP_LOAD;
		};

		struct SCompiledNode
		{
			CDrawNode*                       m_Node = nullptr; // Non-owning, points into m_Nodes
			std::vector<SResourceTransition> m_Transitions;
			std::vector<uint32_t>            m_AttachmentIds; // Render attachments in declaration order. Empty for compute nodes, they get no rendering scope
		};

		std::vector<std::unique_ptr<CDrawNode>> m_Nodes; // Owns every node, in insertion order
		std::vector<SCompiledNode>              m_CompiledNodes;
		bool                                    m_IsCompiled = false;
	};
};
