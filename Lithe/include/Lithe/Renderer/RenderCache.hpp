#pragma once

#include "IDs.hpp"

#include <algorithm>
#include <set>
#include <unordered_map>
#include <vector>

namespace Lithe {

struct MeshAllocation {
	uint32_t vertexOffset;
	uint32_t vertexCount;
	uint32_t indexCount;
	uint32_t firstIndex;
};

// TODO: need to improve a bit on safety
class RenderCache {

public:

	[[nodiscard]] bool addMesh(MeshID id, MeshAllocation alloc) noexcept {
		mMeshIDs.push_back(id);
		mMeshAllocations.push_back(std::move(alloc));

		return true;
	}

	[[nodiscard]] bool addMaterial(MaterialID id) noexcept {
		mMaterialAllocations.insert(id);

		return true;
	}

	[[nodiscard]] bool addTexture(TextureID id) noexcept {
		mTextureAllocations.insert(id);

		return true;
	}

	void clearAll() {
		mMeshAllocations.clear();
		mMaterialAllocations.clear();
		mTextureAllocations.clear();
	}

	[[nodiscard]] auto operator[](MeshID id) const noexcept { return mMeshAllocations.at(id); }

	[[nodiscard]] auto operator[](MaterialID id) const noexcept { return *mMaterialAllocations.find(id); }

	[[nodiscard]] auto meshCount() const noexcept { return mMeshAllocations.size(); }

	[[nodiscard]] auto meshAllocations() const noexcept { return mMeshAllocations; }

	[[nodiscard]] auto meshIDs() const noexcept { return mMeshIDs; }

private:

	std::vector<MeshID>			mMeshIDs;
	std::vector<MeshAllocation> mMeshAllocations;
	std::set<MaterialID>		mMaterialAllocations;
	std::set<TextureID>			mTextureAllocations;
};

} // namespace Lithe
