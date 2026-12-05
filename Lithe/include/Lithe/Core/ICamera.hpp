#pragma once

#include "Clock.hpp"
#include "IInput.hpp"

#include <glm/glm.hpp>

namespace Lithe {

class ICamera {

public:

	virtual ~ICamera() = default;

	virtual void update(Timestep, IInput&) noexcept = 0;

	[[nodiscard]] virtual glm::mat4 viewProjection() const noexcept = 0;
	[[nodiscard]] virtual glm::vec3 position() const noexcept		= 0;
	[[nodiscard]] virtual glm::vec3 target() const noexcept			= 0;
};

} // namespace Lithe
