#pragma once

#include "ErrorType.hpp"
#include "IDs.hpp"

#include <expected>
#include <unordered_map>

namespace Lithe {

struct MeshAllocation {
	uint32_t vertexOffset;
	uint32_t vertexCount;
	uint32_t firstIndex;
	uint32_t indexCount;
};

class RenderAllocationTracker {
public:

	[[nodiscard]] std::expected<MeshAllocation, E>
	addMesh(MeshID id, uint32_t vertexCount, uint32_t indexCount) noexcept {
		MeshAllocation alloc {
			.vertexOffset = mNextVertexOffset,
			.vertexCount  = vertexCount,
			.firstIndex	  = mNextIndexOffset,
			.indexCount	  = indexCount,
		};
		mNextVertexOffset += vertexCount;
		mNextIndexOffset  += indexCount;

		auto [it, inserted] = mAllocations.emplace(id, alloc);

		return it->second;
	}

	[[nodiscard]] std::expected<MeshAllocation, E> operator[](MeshID id) const noexcept {
		auto it = mAllocations.find(id);
		if (it == mAllocations.end())
			return std::unexpected(E::Unknown);

		return it->second;
	}

private:

	std::unordered_map<MeshID, MeshAllocation> mAllocations;

	uint32_t mNextVertexOffset = 0;
	uint32_t mNextIndexOffset  = 0;
};
} // namespace Lithe
