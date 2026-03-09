#include "RenderMediator.hpp"

#include "Components.hpp"
#include "Log.hpp"
#include "RenderPacket.hpp"

#include <vector>

namespace Lithe {

StaticRenderBundle RenderMediator::staticPass(const Scene& scene, const IResourceCache& cache) const noexcept {
	StaticRenderBundle bundle;

	auto res = scene.query<MeshComponent, TransformComponent, RenderComponent, StaticComponent>().each();

	bundle.transforms.reserve(std::distance(res.begin(), res.end()));

	for (const auto& [entity, mesh, transform, isRenderable, isStatic] : res) {
		if (isRenderable && isStatic) {
			const auto& submeshes = cache.getSubmeshes(mesh);
			for (const auto& submesh : submeshes)
				// Additional info such as cull mode and primitive.
				// Enable dynamic features for this.
				// Note: Different cull modes might require different pipelines
				bundle.pkts.emplace_back(RenderKey(mesh, submesh.materialID));

			bundle.transforms.emplace_back(transform);
		}
	}

	return bundle;
}

DynamicRenderBundle RenderMediator::dynamicPass(const Scene& scene) const noexcept {
	return {.camera = scene.camera()};
}

} // namespace Lithe
