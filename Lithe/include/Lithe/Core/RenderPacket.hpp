#pragma once

#include "ICamera.hpp"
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

struct DynamicRenderPacket { };

struct StaticRenderBundle {
	std::vector<StaticRenderPacket> pkts;
};

struct DynamicRenderBundle {
	ICamera*			   camera;
	std::vector<LightData> lights;
	// std::vector<glm::mat4> cameras;
};

} // namespace Lithe
