#pragma once

#include "EventDispatcher.hpp"
#include "ICamera.hpp"

namespace Lithe {

class PerspectiveCamera: public ICamera {

public:

	PerspectiveCamera(EventDispatcher&, glm::vec3 position, glm::vec3 target);

	void update(Timestep, IInput&) noexcept override;

	glm::mat4 viewProjection() const noexcept override { return mProjection * mView; }

	[[nodiscard]] glm::vec3 position() const noexcept override { return mPosition; }

	[[nodiscard]] glm::vec3 target() const noexcept override { return mTarget; }

private:

	glm::mat4 mProjection;
	glm::mat4 mView;

	glm::vec3 mPosition;
	glm::vec3 mTarget;
};

} // namespace Lithe
