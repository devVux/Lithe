#pragma once

#include "IDs.hpp"
#include "RenderData.hpp"

namespace Lithe {

struct RenderKey {
	static constexpr int PrimitiveBits = sizeof(Primitive) * 8;
	static constexpr int CullModeBits  = sizeof(CullMode) * 8;
	static constexpr int MaterialBits  = sizeof(MaterialID) * 8;
	static constexpr int MeshBits	   = sizeof(MeshID) * 8;
	static constexpr int TextureBits   = sizeof(MeshID) * 8; // not used because of bindless textures

	static_assert(PrimitiveBits + CullModeBits + MaterialBits + MeshBits + TextureBits <= 64, "Key max bits exceeded");

	static constexpr int MeshShift		= 0;
	static constexpr int MaterialShift	= MeshBits;
	static constexpr int CullModeShift	= MeshBits + MaterialBits;
	static constexpr int PrimitiveShift = MeshBits + MaterialBits + CullModeBits;

	uint64_t key {0};

	constexpr RenderKey(
		MeshID	   meshID,
		MaterialID materialID,
		Primitive  primitive = Primitive::TRIANGLE,
		CullMode   cullMode	 = CullMode::BACK
	) {
		key	 = uint64_t(primitive) << PrimitiveShift;
		key |= uint64_t(cullMode) << CullModeShift;
		key |= uint64_t(materialID) << MaterialShift;
		key |= uint64_t(meshID) << MeshShift;
	}

	static constexpr uint64_t mask(uint32_t bits) noexcept { return (1ULL << bits) - 1ULL; }

	[[nodiscard]] constexpr Primitive primitive() const noexcept {
		return Primitive((key >> PrimitiveShift) & mask(PrimitiveBits));
	}

	[[nodiscard]] constexpr auto cullMode() const noexcept {
		return CullMode((key >> CullModeShift) & mask(CullModeBits));
	}

	[[nodiscard]] constexpr auto materialID() const noexcept {
		return MaterialID((key >> MaterialShift) & mask(MaterialBits));
	}

	[[nodiscard]] constexpr auto meshID() const noexcept { return MeshID((key >> MeshShift) & mask(MeshBits)); }

	operator uint64_t() const noexcept { return key; }
};

} // namespace Lithe
