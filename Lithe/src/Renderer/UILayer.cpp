#include "UILayer.hpp"

#include "Events/MouseEvents.hpp"
#include "ForwardDecls.hpp"
#include "Log.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/component_wise.hpp>
#include <vulkan/vulkan.h>

namespace Lithe {

static glm::vec3	   position;
static VkCommandBuffer cmd;
static glm::mat4	   viewProj;

BoundingBox transformAABB(glm::mat4 transform, glm::vec3 bmin, glm::vec3 bmax) {
	glm::vec3 corners[8] = {
		{bmin.x, bmin.y, bmin.z},
		  {bmax.x, bmin.y, bmin.z},
		{bmin.x, bmax.y, bmin.z},
		  {bmax.x, bmax.y, bmin.z},
		{bmin.x, bmin.y, bmax.z},
		  {bmax.x, bmin.y, bmax.z},
		{bmin.x, bmax.y, bmax.z},
		  {bmax.x, bmax.y, bmax.z},
	};

	glm::vec3 newMin(FLT_MAX);
	glm::vec3 newMax(-FLT_MAX);
	for (auto& c : corners) {
		glm::vec3 worldCorner = glm::vec3(transform * glm::vec4(c, 1.0f));
		LT_LOG_TRACE("c=({}, {}, {}), c'=({}, {}, {})", c.x, c.y, c.z, worldCorner.x, worldCorner.y, worldCorner.z);
		newMin = glm::min(newMin, worldCorner);
		newMax = glm::max(newMax, worldCorner);
	}

	return {newMin, newMax};
}

void UILayer::init(EventDispatcher& dispatcher, IInput& input, IResourceCache& cache) {

	using namespace MouseEvents;

	dispatcher.on<MouseButtonPressedEvent>([&cache, &input](MouseButtonPressedEvent&& e) noexcept {
		for (const auto& [id, mesh] : cache.meshes()) {
			auto [bmin, bmax] = transformAABB(mesh.transform, mesh.bounds.min, mesh.bounds.max);

			auto width	= 1'235;
			auto height = 1'350;

			float ndcX = ((float) input.position().x / width) * 2.0f - 1.0f;
			float ndcY = 1.0f - ((float) input.position().y / height) * 2.0f; // flip Y

			// unproject through inverse view-projection
			glm::vec4 clip(ndcX, ndcY, position.z, 1.0f);
			glm::vec4 worldDir	= glm::inverse(viewProj) * clip;
			worldDir		   /= worldDir.w;

			glm::vec3 rayOrigin = position;
			glm::vec3 rayDir	= glm::normalize(glm::vec3(worldDir) - rayOrigin);
			LT_LOG_TRACE("({}, {}, {}), ({}, {}, {})", bmin.x, bmin.y, bmin.z, bmax.x, bmax.y, bmax.z);
			LT_LOG_TRACE("{} {} -> {} {}", input.position().x, input.position().y, ndcX, ndcY);
			LT_LOG_TRACE("{} {} {}", rayOrigin.x, rayOrigin.y, rayOrigin.z);
			LT_LOG_TRACE("{} {} {}\n", rayDir.x, rayDir.y, rayDir.z);

			glm::vec3 invDir = 1.0f / rayOrigin;
			glm::vec3 t0	 = (bmin - position) * rayDir;
			glm::vec3 t1	 = (bmax - position) * rayDir;
			glm::vec3 tmin	 = glm::min(t0, t1);
			glm::vec3 tmax	 = glm::max(t0, t1);

			float tenter = glm::compMax(tmin);
			float texit	 = glm::compMin(tmax);

			if (tenter <= texit && texit >= 0.0f) {
				// hit
				LT_LOG_TRACE("hit");
				return true;
			}
		}

		LT_LOG_TRACE("miss");
		return false;
	});
}

void UILayer::update(VkCommandBuffer c, glm::vec3 pos, glm::mat4 vp) noexcept {
	position = pos;
	cmd		 = c;
	viewProj = vp;
}

} // namespace Lithe
