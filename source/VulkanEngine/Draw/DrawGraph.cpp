#include "DrawGraph.hpp"

#include <cassert>
#include <queue>
#include <unordered_set>

namespace NVulkanEngine
{
	namespace
	{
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

		// Reads are always shader reads, that keeps us inside the transitions CResourceManager knows how to do
		VkImageLayout GetNeededLayout(EResourceAccess access, bool isDepth)
		{
			switch (access)
			{
			case EResourceAccess::Read:
				return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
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

	void CDrawGraph::Add(CDrawNode* node)
	{
		assert(node && "Cannot add a null node to the draw graph");
		m_PendingNodes.push_back(node);
		m_IsCompiled = false;
	}

	void CDrawGraph::Compile(const CResourceManager* resourceManager)
	{
		const size_t nodeCount = m_PendingNodes.size();
		m_ExecutionOrder.clear();

		// Edge from -> to means from has to run before to
		std::vector<std::vector<size_t>> outEdges(nodeCount);
		std::vector<uint32_t>            inDegree(nodeCount, 0);

		// Each pair is visited once so a pair gets at most one edge, no matter how many resources they share
		for (size_t i = 0; i < nodeCount; ++i)
		{
			for (size_t j = i + 1; j < nodeCount; ++j)
			{
				const bool iProducesForJ = WritesForReader(m_PendingNodes[i], m_PendingNodes[j]);
				const bool jProducesForI = WritesForReader(m_PendingNodes[j], m_PendingNodes[i]);

				size_t from = 0;
				size_t to   = 0;

				if (iProducesForJ && !jProducesForI)      { from = i; to = j; }
				else if (jProducesForI && !iProducesForJ) { from = j; to = i; }
				else if (iProducesForJ && jProducesForI)  { from = i; to = j; } // Both read what the other writes, insertion order decides
				else if (SharesWrite(m_PendingNodes[i], m_PendingNodes[j])) { from = i; to = j; } // Write after write, insertion order decides
				else continue;

				outEdges[from].push_back(to);
				++inDegree[to];
			}
		}

		// Kahn's algorithm. A node is ready once everything it depends on has been output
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

		// Record what every node needs from its resources. Whether a barrier is actually required is decided at draw time
		// since CResourceManager keeps track of the current layout and skips transitions to the layout a resource is already in
		std::unordered_set<uint32_t> alreadyWritten;

		for (size_t index : sortedIndices)
		{
			SCompiledNode compiledNode{};
			compiledNode.m_Node = m_PendingNodes[index];

			for (const SRenderResourceUse& use : compiledNode.m_Node->GetResourceUses())
			{
				const SRenderResource& resource = resourceManager->GetRenderResource(use.m_ResourceId);

				SResourceTransition transition{};
				transition.m_ResourceId = use.m_ResourceId;
				transition.m_NewLayout  = GetNeededLayout(use.m_Access, (resource.m_ImageUsage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0);

				// First write clears, later writes keep what earlier nodes drew
				const bool isFirstWrite = WritesResource(use.m_Access) && !alreadyWritten.contains(use.m_ResourceId);
				transition.m_LoadOp     = isFirstWrite ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;

				compiledNode.m_Transitions.push_back(transition);

				if (WritesResource(use.m_Access))
					alreadyWritten.insert(use.m_ResourceId);
			}

			m_ExecutionOrder.push_back(compiledNode);
		}

		m_IsCompiled = true;
	}

	void CDrawGraph::Init(SRuntimeContext* context, SGraphicsManagers* managers)
	{
		assert(m_IsCompiled && "Compile the draw graph before using it");

		for (SCompiledNode& compiledNode : m_ExecutionOrder)
			compiledNode.m_Node->Init(context, managers);
	}

	void CDrawGraph::UpdateBeforeDraw(VkDevice logicalDevice, SGraphicsManagers* managers)
	{
		assert(m_IsCompiled && "Compile the draw graph before using it");

		for (SCompiledNode& compiledNode : m_ExecutionOrder)
			compiledNode.m_Node->UpdateBeforeDraw(logicalDevice, managers);
	}

	void CDrawGraph::Draw(SRuntimeContext* context, SGraphicsManagers* managers, VkCommandBuffer commandBuffer)
	{
		assert(m_IsCompiled && "Compile the draw graph before using it");

		for (SCompiledNode& compiledNode : m_ExecutionOrder)
		{
			// Barriers can't be recorded inside a rendering pass, and the nodes begin and end their own passes in Draw,
			// so every transition has to be recorded before the node draws
			for (const SResourceTransition& transition : compiledNode.m_Transitions)
				managers->m_ResourceManager->TransitionResource(commandBuffer, transition.m_ResourceId, transition.m_LoadOp, transition.m_NewLayout);

			compiledNode.m_Node->Draw(context, managers, commandBuffer);
		}
	}

	void CDrawGraph::Cleanup(SRuntimeContext* context)
	{
		// The graph doesn't own the nodes, whoever created them deletes them
		for (SCompiledNode& compiledNode : m_ExecutionOrder)
			compiledNode.m_Node->Cleanup(context);

		m_ExecutionOrder.clear();
		m_PendingNodes.clear();
		m_IsCompiled = false;
	}
};
