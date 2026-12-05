#pragma once

#include "ICamera.hpp"

namespace Lithe {

class OrbitCamera: public ICamera {

public:

	OrbitCamera(glm::vec3 position, glm::vec3 target);

	void update(Timestep, IInput&) noexcept override;

	[[nodiscard]] virtual glm::mat4 viewProjection() const noexcept override { return mProjection * mView; }

	void setTarget(glm::vec3 target) noexcept;

	[[nodiscard]] glm::vec3 target() const noexcept override { return mTarget; }

protected:

	glm::mat4 mProjection;
	glm::mat4 mView;

	glm::vec3 mPosition;
	glm::vec3 mTarget;

	float mSpeed;
	float mZoom;
	float mZoomSens {0.1f};
};

} // namespace Lithe
