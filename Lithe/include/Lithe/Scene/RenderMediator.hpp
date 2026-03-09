#pragma once

#include "IResourceCache.hpp"
#include "RenderPacket.hpp"
#include "Scene.hpp"

namespace Lithe {

struct RenderMediator {

	StaticRenderBundle	staticPass(const Scene&, const IResourceCache&) const noexcept;
	DynamicRenderBundle dynamicPass(const Scene&) const noexcept;
};

} // namespace Lithe
