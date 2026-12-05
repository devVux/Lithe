#pragma once

#include "ErrorType.hpp"
#include "RenderData.hpp"

#include <expected>
#include <optional>

namespace Lithe {

enum class RepositoryError {
	Unknown
};

using RE = RepositoryError;

class IResourceRepository {

public:

	virtual ~IResourceRepository() = default;

	[[nodiscard]] virtual std::optional<MeshID>		addMesh(MeshData, std::vector<Submesh>) noexcept = 0;
	[[nodiscard]] virtual std::optional<MaterialID> addMaterial(MaterialData) noexcept				 = 0;
	[[nodiscard]] virtual std::optional<TextureID>	addTexture(TextureData) noexcept				 = 0;

	[[nodiscard]] virtual std::expected<std::reference_wrapper<const MeshData>, RE> getMesh(MeshID) const noexcept = 0;
	[[nodiscard]] virtual std::expected<std::reference_wrapper<const MaterialData>, RE>
		getMaterial(MaterialID) const noexcept = 0;
	[[nodiscard]] virtual std::expected<std::reference_wrapper<const TextureData>, RE>
											   getTexture(TextureID) const noexcept = 0;
	[[nodiscard]] virtual std::vector<Submesh> getSubmeshes(MeshID) const			= 0;

	[[nodiscard]] virtual std::size_t residentVertexCount() const noexcept	 = 0;
	[[nodiscard]] virtual std::size_t residentIndexCount() const noexcept	 = 0;
	[[nodiscard]] virtual std::size_t residentMaterialCount() const noexcept = 0;
	[[nodiscard]] virtual std::size_t residentTextureCount() const noexcept	 = 0;
};

} // namespace Lithe
