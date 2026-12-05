#include "PerspectiveCamera.hpp"

#include "EventDispatcher.hpp"
#include "Log.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/rotate_vector.hpp>

namespace Lithe {

PerspectiveCamera::PerspectiveCamera(EventDispatcher& dispatcher, glm::vec3 position, glm::vec3 target)
	: mPosition(position), mProjection(glm::perspectiveRH(glm::radians(60.0f), (16.0f / 9.0f), 0.01f, 1000.0f)),
	  mView(glm::lookAtRH(position, target, glm::vec3(0.0f, 1.0f, 0.0f))), mTarget(target) { }

static glm::vec2 lastMousePos;
static bool		 dragging {false};

void PerspectiveCamera::update(Timestep ts, IInput& input) noexcept {
	static constexpr glm::vec3 worldUp = {0.0f, 1.0f, 0.0f};

	glm::vec3 forward = glm::normalize(mTarget - mPosition);
	glm::vec3 right	  = glm::normalize(glm::cross(forward, worldUp));
	float	  speed	  = ts * 10.0f;

	glm::vec3 translation(0.0f);
	if (input.isKeyDown(Key::W))
		translation += speed * forward;
	if (input.isKeyDown(Key::S))
		translation -= speed * forward;
	if (input.isKeyDown(Key::A))
		translation -= speed * right;
	if (input.isKeyDown(Key::D))
		translation += speed * right;

	glm::vec3 arm = mTarget - mPosition;
	if (input.isKeyDown(Key::UP))
		arm += speed * worldUp;
	if (input.isKeyDown(Key::DOWN))
		arm -= speed * worldUp;
	if (input.isKeyDown(Key::LEFT))
		arm -= speed * right;
	if (input.isKeyDown(Key::RIGHT))
		arm += speed * right;

	mTarget = mPosition + arm;

	mPosition += translation;
	mTarget	  += translation;

	mView		= glm::lookAtRH(mPosition, mTarget, worldUp);
	mProjection = glm::perspectiveRH(glm::radians(60.0f), 16.0f / 9.0f, 0.1f, 1000.0f);
}

} // namespace Lithe
