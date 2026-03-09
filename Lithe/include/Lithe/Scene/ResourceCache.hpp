#pragma once

#include "IDs.hpp"
#include "IResourceCache.hpp"

#include <algorithm>
#include <iterator>
#include <string>

namespace Lithe {

class ResourceCache: public IResourceCache {

public:

	[[nodiscard]] std::optional<MeshID> addMesh(MeshData data, std::vector<Submesh> submeshes) noexcept override {
		auto it = std::ranges::find_if(mMeshes, [&data](const auto& item) noexcept {
			return item.name == data.name;
		});

		if (it != std::end(mMeshes))
			return MeshID(std::distance(mMeshes.begin(), it));

		mVertexCount += data.positions.size();
		mIndexCount	 += data.indices.size();

		mMeshes.emplace_back(data);
		mSubmeshes.emplace_back(submeshes);

		return MeshID(mMeshes.size() - 1);
	}

	[[nodiscard]] std::optional<MaterialID> addMaterial(MaterialData data) noexcept override {
		auto it = std::ranges::find_if(mMaterials, [&data](const auto& item) noexcept {
			return item.name == data.name;
		});

		if (it == std::end(mMaterials))
			mMaterials.emplace_back(data);
		else
			return MaterialID(std::distance(mMaterials.begin(), it));

		return MaterialID(mMaterials.size() - 1);
	}

	[[nodiscard]] std::optional<TextureID> addTexture(TextureData data) noexcept override {
		auto it = std::ranges::find_if(mTextures, [&data](const auto& item) noexcept {
			return item.name == data.name;
		});

		if (it == std::end(mTextures))
			mTextures.emplace_back(data);
		else
			return TextureID(std::distance(mTextures.begin(), it));

		return TextureID(mTextures.size() - 1);
	}

	[[nodiscard]] std::size_t vertexCount() const noexcept override { return mVertexCount; }

	[[nodiscard]] std::size_t indexCount() const noexcept override { return mIndexCount; }

	[[nodiscard]] std::size_t materialCount() const noexcept override { return mMaterials.size(); }

	[[nodiscard]] std::size_t textureCount() const noexcept override { return mTextures.size(); }

	[[nodiscard]] MaterialData getMaterial(MaterialID id) const noexcept override {
		return mMaterials[static_cast<std::size_t>(id)];
	}

	[[nodiscard]] TextureData getTexture(TextureID id) const noexcept override {
		return mTextures[static_cast<std::size_t>(id)];
	}

	[[nodiscard]] std::optional<TextureID> getTexture(const std::string& name) const noexcept {
		auto it = std::ranges::find_if(mTextures, [&name](const auto& item) noexcept {
			return item.name == name;
		});

		if (it != std::end(mTextures))
			return TextureID(std::distance(std::begin(mTextures), it));

		return TextureID {0};
	}

	[[nodiscard]] std::optional<MaterialID> getMaterial(const std::string& name) const noexcept {
		auto it = std::ranges::find_if(mMaterials, [&name](const auto& item) noexcept {
			return item.name == name;
		});

		if (it != std::end(mMaterials))
			return MaterialID(std::distance(std::begin(mMaterials), it));

		return MaterialID {0};
	}

	[[nodiscard]] std::vector<std::pair<MeshID, MeshData>> meshes() const noexcept override {
		std::vector<std::pair<MeshID, MeshData>> result;
		result.reserve(mMeshes.size());
		for (std::size_t i = 0; i < mMeshes.size(); ++i)
			result.emplace_back(i, mMeshes[i]);

		return result;
	}

	[[nodiscard]] std::vector<std::pair<MaterialID, MaterialData>> materials() const noexcept override {
		std::vector<std::pair<MaterialID, MaterialData>> result;
		result.reserve(mMaterials.size());
		for (std::size_t i = 0; i < mMaterials.size(); ++i)
			result.emplace_back(i, mMaterials[i]);

		return result;
	}

	[[nodiscard]] std::vector<std::pair<TextureID, TextureData>> textures() const noexcept override {
		std::vector<std::pair<TextureID, TextureData>> result;
		result.reserve(mTextures.size());
		for (std::size_t i = 0; i < mTextures.size(); ++i)
			result.emplace_back(std::make_pair(i, mTextures[i]));

		return result;
	}

	[[nodiscard]] MeshData getMesh(MeshID id) const noexcept override { return mMeshes[static_cast<std::size_t>(id)]; }

	std::vector<Submesh> getSubmeshes(MeshID id) const noexcept override {
		return mSubmeshes[static_cast<std::size_t>(id)];
	}

private:

	std::size_t mVertexCount = 0;
	std::size_t mIndexCount	 = 0;

	std::vector<MeshData>			  mMeshes;
	std::vector<std::vector<Submesh>> mSubmeshes;
	std::vector<MaterialData>		  mMaterials;
	std::vector<TextureData>		  mTextures;
};

} // namespace Lithe
