#pragma once

#include "IResourceRepository.hpp"
#include "RenderPacket.hpp"
#include "Scene.hpp"

namespace Lithe {

struct RenderMediator {
	StaticRenderBundle	staticPass(const Scene&, const IResourceRepository&) const noexcept;
	DynamicRenderBundle dynamicPass(const Scene&) const noexcept;
};

} // namespace Lithe
