#pragma once

#include "EventDispatcher.hpp"
#include "ForwardDecls.hpp"
#include "IDs.hpp"

#include <cstdint>

namespace Lithe {

struct RenderStats {
	struct Additional {
		uint32_t drawCalls	   = 0;
		uint32_t instanceCount = 0;
		uint32_t mergedBatches = 0;

		uint32_t triangleCount = 0;
		uint32_t vertexCount   = 0;
	};

	double	   delta = 0.0;
	Additional total;

	struct Internal {
		uint32_t drawCalls	   = 0;
		uint32_t instanceCount = 0;
		uint32_t mergedBatches = 0;

		uint32_t triangleCount = 0;
		uint32_t vertexCount   = 0;
	};

	std::unordered_map<MaterialID, Internal> materialInfos;
	std::unordered_map<MeshID, Internal>	 meshInfos;

	void reset() noexcept {
		delta = 0.0;
		total = Additional {};
		materialInfos.clear();
		meshInfos.clear();
	}

	void addInstance(MaterialID mat, MeshID mesh, uint32_t triangles, uint32_t vertices, uint32_t instanceCount) {
		auto& m			 = materialInfos[mat];
		m.instanceCount += instanceCount;
		m.drawCalls++;
		m.triangleCount += triangles;
		m.vertexCount	+= vertices;

		auto& mm		  = meshInfos[mesh];
		mm.instanceCount += instanceCount;
		mm.drawCalls++;
		mm.triangleCount += triangles;
		mm.vertexCount	 += vertices;
	}
};

class DebugLayer {
public:

	~DebugLayer() noexcept;

	void init(
		EventDispatcher&,
		VkInstance		 instance,
		VkPhysicalDevice physicalDevice,
		VkDevice		 device,
		VkQueue			 graphicsQueue,
		uint32_t		 queueFamily,
		LtFormat		 colorFormat,
		uint32_t		 minImageCount,
		uint32_t		 imageCount,
		Size			 windowSize
	);

	void update(VkCommandBuffer cmd, const RenderStats&) noexcept;

private:

	RAIIed<VkDescriptorPool> mDescriptorPool;
};

} // namespace Lithe
