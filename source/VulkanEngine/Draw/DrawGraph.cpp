#include "DrawGraph.hpp"

#include <cassert>
#include <queue>
#include <typeinfo>
#include <unordered_set>

namespace NVulkanEngine
{
	namespace
	{
	void BeginRendering(
		const std::string&             markerName,
		SRuntimeContext*              context,
		VkCommandBuffer                commandBuffer,
		const std::vector<SRenderResource>& renderResourceInfos,
		VkExtent2D                     renderExtent)
	{
		std::vector<VkRenderingAttachmentInfo> colorAttachmentInfos = {};
		VkRenderingAttachmentInfo depthAttachmentInfo = {};
		bool hasDepthAttachment = false;
		for (uint32_t i = 0; i < renderResourceInfos.size(); i++)
		{
			if (renderResourceInfos[i].m_ImageUsage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)
			{
				colorAttachmentInfos.push_back(renderResourceInfos[i].m_RenderAttachmentInfo);
			}
			if (renderResourceInfos[i].m_ImageUsage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
			{
				depthAttachmentInfo = renderResourceInfos[i].m_RenderAttachmentInfo;
				hasDepthAttachment = true;
			}
		}

		VkRenderingInfo renderInfo{};
		renderInfo.sType                = VK_STRUCTURE_TYPE_RENDERING_INFO;
		renderInfo.renderArea.extent    = renderExtent;
		renderInfo.renderArea.offset    = { 0, 0 };
		renderInfo.layerCount           = 1;
		renderInfo.colorAttachmentCount = static_cast<uint32_t>(colorAttachmentInfos.size());
		renderInfo.pColorAttachments    = colorAttachmentInfos.data();
		renderInfo.pDepthAttachment     = hasDepthAttachment ? &depthAttachmentInfo : nullptr;

		const float drawNodeMarkerColor[4] = { 0.4f, 0.6f, 0.3f, 1.0f };
		BeginMarker(context->m_VulkanInstance, commandBuffer, markerName, drawNodeMarkerColor);
		vkCmdBeginRendering(commandBuffer, &renderInfo);


		VkViewport viewport{};
		viewport.x = 0.0f;
		viewport.y = 0.0f;
		viewport.width = (float)renderExtent.width;
		viewport.height = (float)renderExtent.height;
		viewport.minDepth = 0.0f;
		viewport.maxDepth = 1.0f;

		vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

		VkRect2D scissor{};
		scissor.offset = { 0, 0 };
		scissor.extent = renderExtent;

		vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
	}

	void EndRendering(SRuntimeContext* context, VkCommandBuffer commandBuffer)
	{
		vkCmdEndRendering(commandBuffer);
		EndMarker(context->m_VulkanInstance, commandBuffer);
	}

		bool ReadsResource(EResourceAccess access)
		{
			return access == EResourceAccess::Read
				|| access == EResourceAccess::ReadWrite
				|| access == EResourceAccess::ReadWriteCompute;
		}

		bool WritesResource(EResourceAccess access)
		{
			return access == EResourceAccess::Write
				|| access == EResourceAccess::WriteCompute
				|| access == EResourceAccess::ReadWrite
				|| access == EResourceAccess::ReadWriteCompute;
		}

		// True if producer writes something that consumer reads
		bool WritesForReader(const CDrawNode* producer, const CDrawNode* consumer)
		{
			for (const SRenderResourceUse& write : producer->GetResourceUses())
			{
				if (!WritesResource(write.m_Access))
					continue;

				for (const SRenderResourceUse& read : consumer->GetResourceUses())
					if (ReadsResource(read.m_Access) && read.m_ResourceId == write.m_ResourceId)
						return true;
			}
			return false;
		}

		// True if both nodes write the same resource
		bool SharesWrite(const CDrawNode* a, const CDrawNode* b)
		{
			for (const SRenderResourceUse& useA : a->GetResourceUses())
			{
				if (!WritesResource(useA.m_Access))
					continue;

				for (const SRenderResourceUse& useB : b->GetResourceUses())
					if (WritesResource(useB.m_Access) && useB.m_ResourceId == useA.m_ResourceId)
						return true;
			}
			return false;
		}

		// True if node asked to run after the type of dependency (see CDrawNode::RunsAfter)
		bool RunsAfterNode(const CDrawNode* node, const CDrawNode* dependency)
		{
			const std::type_index dependencyType(typeid(*dependency)); // Dynamic type, CDrawNode is polymorphic

			for (const std::type_index& type : node->GetRunsAfter())
				if (type == dependencyType)
					return true;
			return false;
		}

		// Reads are always shader reads (read only depth for depth images, what CBindlessTable registers), that keeps us inside the transitions CResourceManager knows how to do
		VkImageLayout GetNeededLayout(EResourceAccess access, bool isDepth)
		{
			switch (access)
			{
			case EResourceAccess::Read:
				return isDepth ? VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			case EResourceAccess::Write:
			case EResourceAccess::ReadWrite:
				return isDepth ? VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			case EResourceAccess::WriteCompute:
			case EResourceAccess::ReadWriteCompute:
				return VK_IMAGE_LAYOUT_GENERAL;
			default:
				return VK_IMAGE_LAYOUT_UNDEFINED; // CResourceManager::TransitionResource ignores UNDEFINED
			}
		}
	}

	void CDrawGraph::Add(std::unique_ptr<CDrawNode> node)
	{
		assert(node && "Cannot add a null node to the draw graph");
		m_Nodes.push_back(std::move(node));
		m_IsCompiled = false;
	}

	void CDrawGraph::Compile(const CResourceManager* resourceManager)
	{
		const size_t nodeCount = m_Nodes.size();
		m_CompiledNodes.clear();

		std::vector<std::vector<size_t>> outEdges(nodeCount);
		std::vector<uint32_t>            inDegree(nodeCount, 0);

		// 1. Each pair is visited once so a pair gets at most one edge, no matter how many resources they share
		for (size_t i = 0; i < nodeCount; ++i)
		{
			for (size_t j = i + 1; j < nodeCount; ++j)
			{
				// Some nodes have to run after another even if there is no resource dependency
				const bool jRunsAfterI = RunsAfterNode(m_Nodes[j].get(), m_Nodes[i].get());
				const bool iRunsAfterJ = RunsAfterNode(m_Nodes[i].get(), m_Nodes[j].get());

				const bool iProducesForJ = WritesForReader(m_Nodes[i].get(), m_Nodes[j].get()) || jRunsAfterI; // Resource or explicit dependency puts i first
				const bool jProducesForI = WritesForReader(m_Nodes[j].get(), m_Nodes[i].get()) || iRunsAfterJ; // Resource or explicit dependency puts j first

				size_t from = 0;
				size_t to   = 0;

				if (iProducesForJ && !jProducesForI)      { from = i; to = j; }
				else if (jProducesForI && !iProducesForJ) { from = j; to = i; }
				else if (iProducesForJ && jProducesForI)  { from = i; to = j; } // Both read what the other writes, insertion order decides
				else if (SharesWrite(m_Nodes[i].get(), m_Nodes[j].get())) { from = i; to = j; } // Write after write, insertion order decides
				else continue;

				outEdges[from].push_back(to);
				++inDegree[to];
			}
		}

		// 2. Kahn's algorithm. A node is ready once everything it depends on has been output
		std::queue<size_t> nodesWithNoDependencies;
		for (size_t i = 0; i < nodeCount; ++i)
			if (inDegree[i] == 0)
				nodesWithNoDependencies.push(i);

		std::vector<size_t> sortedIndices;
		sortedIndices.reserve(nodeCount);

		while (!nodesWithNoDependencies.empty())
		{
			const size_t currentNode = nodesWithNoDependencies.front();
			nodesWithNoDependencies.pop();
			sortedIndices.push_back(currentNode);

			for (size_t nextNode : outEdges[currentNode])
				if (--inDegree[nextNode] == 0)
					nodesWithNoDependencies.push(nextNode);
		}

		assert(sortedIndices.size() == nodeCount && "Cycle in draw graph, check the resource reads and writes of the nodes");

		// 3. Record what every node needs from its resources. Whether a barrier is actually required is decided at draw time
		std::unordered_set<uint32_t> alreadyWritten;

		for (size_t index : sortedIndices)
		{
			SCompiledNode compiledNode{};
			compiledNode.m_Node = m_Nodes[index].get();

			for (const SRenderResourceUse& resourceUse : compiledNode.m_Node->GetResourceUses())
			{
				const SRenderResource& resource = resourceManager->GetRenderResource(resourceUse.m_ResourceId);

				SResourceTransition transition{};
				transition.m_ResourceId = resourceUse.m_ResourceId;
				transition.m_NewLayout  = GetNeededLayout(resourceUse.m_Access, (resource.m_ImageUsage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0);

				// First write clears, later writes keep what earlier nodes drew
				const bool isFirstWrite = WritesResource(resourceUse.m_Access) && !alreadyWritten.contains(resourceUse.m_ResourceId);
				transition.m_LoadOp     = isFirstWrite ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;

				compiledNode.m_Transitions.push_back(transition);

				// Only graphics writes are attachments. Compute writes are storage images and a Read is sampled
				if (resourceUse.m_Access == EResourceAccess::Write || resourceUse.m_Access == EResourceAccess::ReadWrite)
					compiledNode.m_AttachmentIds.push_back(resourceUse.m_ResourceId);

				if (WritesResource(resourceUse.m_Access))
					alreadyWritten.insert(resourceUse.m_ResourceId);
			}

			m_CompiledNodes.push_back(compiledNode);
		}

		m_IsCompiled = true;
	}

	void CDrawGraph::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		assert(m_IsCompiled && "Compile the draw graph before using it");

		for (SCompiledNode& compiledNode : m_CompiledNodes)
			compiledNode.m_Node->Init(context, managers);
	}

	void CDrawGraph::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		assert(m_IsCompiled && "Compile the draw graph before using it");

		for (SCompiledNode& compiledNode : m_CompiledNodes)
			compiledNode.m_Node->UpdateBeforeDraw(logicalDevice, managers);
	}

	void CDrawGraph::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		assert(m_IsCompiled && "Compile the draw graph before using it");

		for (SCompiledNode& compiledNode : m_CompiledNodes)
		{
			// Barriers can't be recorded inside a rendering scope so all of them go first
			for (const SResourceTransition& transition : compiledNode.m_Transitions)
				managers->m_ResourceManager->TransitionResource(commandBuffer, transition.m_ResourceId, transition.m_LoadOp, transition.m_NewLayout);

			CDrawNode* node = compiledNode.m_Node;

			// Compute nodes have no attachments. vkCmdDispatch is not allowed inside a rendering scope
			const bool rendersToAttachments = !compiledNode.m_AttachmentIds.empty();

			if (rendersToAttachments)
			{
				std::vector<SRenderResource> attachments;
				for (const uint32_t resourceId : compiledNode.m_AttachmentIds)
					attachments.push_back(managers->m_ResourceManager->GetRenderResource(resourceId));

				BeginRendering(node->GetDebugName(), context, commandBuffer, attachments, node->GetRenderExtent(context));
			}

			node->Draw(context, managers, commandBuffer);

			if (rendersToAttachments)
				EndRendering(context, commandBuffer);
		}
	}

	void CDrawGraph::Cleanup(SRuntimeContext* context)
	{
		for (SCompiledNode& compiledNode : m_CompiledNodes)
			compiledNode.m_Node->Cleanup(context);

		// Clear the non-owning pointers first, then destroy the nodes the graph owns
		m_CompiledNodes.clear();
		m_Nodes.clear();
		m_IsCompiled = false;
	}
};
