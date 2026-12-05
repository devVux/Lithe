#include "OrbitCamera.hpp"

#include "EventDispatcher.hpp"

#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace Lithe {

static float theta	= 0.0f;
static float phi	= glm::radians(90.0f);
static float radius = 0;

OrbitCamera::OrbitCamera(glm::vec3 position, glm::vec3 target)
	: mPosition(position), mProjection(glm::perspectiveRH(glm::radians(60.0f), (16.0f / 9.0f), 0.01f, 100.0f)),
	  mView(glm::lookAtRH(position, target, glm::vec3(0.0f, 1.0f, 0.0f))), mTarget(target) {
	radius = mPosition.z;
}

void OrbitCamera::update(Timestep ts, IInput& input) noexcept {
	static constexpr float orbitSpeed = 1.75f;
	static constexpr float zoomSpeed  = 15.0f;
	static constexpr float phiMin	  = 0.01f; // avoid gimbal at poles
	static constexpr float phiMax	  = glm::pi<float>() - 0.01f;

	static constexpr auto worldUp = glm::vec3(0.0f, 1.0f, 0.0f);

	float rotationSpeed = orbitSpeed * ts;
	float velocity		= zoomSpeed * ts;

	// Horizontal orbit: theta angle between x-z axis
	if (input.isKeyDown(Key::A))
		theta -= rotationSpeed;
	if (input.isKeyDown(Key::D))
		theta += rotationSpeed;

	// Vertical orbit: phi angle between x-y axis
	if (input.isKeyDown(Key::W))
		phi -= rotationSpeed;
	if (input.isKeyDown(Key::S))
		phi += rotationSpeed;

	radius -= zoomSpeed * input.yoffset() * ts;
	radius	= glm::max(radius, 0.1f);
	phi		= glm::clamp(phi, phiMin, phiMax);

	// Spherical -> Cartesian: position orbits around the origin
	mPosition = radius * glm::vec3(sin(phi) * sin(theta), cos(phi), sin(phi) * cos(theta));

	mView = glm::lookAtRH(mPosition, mTarget, worldUp);
}

} // namespace Lithe
