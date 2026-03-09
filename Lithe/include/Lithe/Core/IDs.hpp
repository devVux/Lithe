#pragma once

#include <cstdint>
#include <functional>

namespace Lithe {

struct MaterialID {
	uint16_t value {0};

	constexpr operator auto() const noexcept { return value; }
};

struct TextureID {
	uint16_t value {0};

	constexpr operator auto() const noexcept { return value; }
};

struct MeshID {
	uint16_t value {0};

	constexpr operator auto() const noexcept { return value; }
};

} // namespace Lithe

namespace std {
template<>
struct hash<Lithe::MaterialID> {
	size_t operator()(const Lithe::MaterialID& id) const noexcept { return hash<uint16_t> {}(id.value); }
};

template<>
struct hash<Lithe::TextureID> {
	size_t operator()(const Lithe::TextureID& id) const noexcept { return hash<uint16_t> {}(id.value); }
};

template<>
struct hash<Lithe::MeshID> {
	size_t operator()(const Lithe::MeshID& id) const noexcept { return hash<uint16_t> {}(id.value); }
};
} // namespace std
