#pragma once

#include "Clock.hpp"
#include "ICamera.hpp"
#include "IInput.hpp"

#include <entt/entt.hpp>
#include <vector>

namespace Lithe {

class Scene {

public:

	void update(Timestep, IInput&) const noexcept;

	entt::entity createEntity() noexcept { return mRegistry.create(); }

	template<typename T, typename... Args>
	auto emplace(const entt::entity e, Args&&... args) {
		return mRegistry.emplace<T>(e, std::forward<Args>(args)...);
	}

	template<typename T, typename... U>
	auto query() const {
		return mRegistry.view<T, U...>();
	}

	[[nodiscard]] glm::mat4 camera() const noexcept { return pActiveCamera->viewProjection(); }

	void setCamera(std::unique_ptr<ICamera> camera) noexcept { pActiveCamera = std::move(camera); }

private:

	std::unique_ptr<ICamera> pActiveCamera;
	entt::registry			 mRegistry;
};

} // namespace Lithe
