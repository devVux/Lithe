#pragma once

#include "IDs.hpp"
#include "RenderKey.hpp"

#include <glm/glm.hpp>
#include <map>
#include <vector>

namespace Lithe {

struct StaticRenderPacket {
	RenderKey key;

	[[nodiscard]] auto meshID() const noexcept { return key.meshID(); }

	[[nodiscard]] auto materialID() const noexcept { return key.materialID(); }
};

struct DynamicRenderPacket {
	// TODO
};

struct StaticRenderBundle {
	std::vector<StaticRenderPacket> pkts;
	std::vector<glm::mat4>			transforms;
};

struct DynamicRenderBundle {
	glm::mat4 camera;
	// std::vector<glm::mat4> cameras;
};

} // namespace Lithe
