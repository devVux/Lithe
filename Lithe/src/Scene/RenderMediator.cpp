#include "RenderMediator.hpp"

#include "Components.hpp"
#include "Log.hpp"
#include "RenderPacket.hpp"

#include <vector>

namespace Lithe {

StaticRenderBundle RenderMediator::staticPass(const Scene& scene, const IResourceRepository& repo) const noexcept {
	StaticRenderBundle bundle;

	auto res = scene.query<MeshComponent, RenderComponent, StaticComponent>().each();

	for (const auto& [entity, mesh, doRender, isStatic] : res) {
		if (isStatic && doRender) {
			const auto& submeshes = repo.getSubmeshes(mesh);
			for (const auto& submesh : submeshes)
				// Additional info such as cull mode and primitive.
				// Enable dynamic features for this.
				// Note: Different cull modes might require different pipelines
				bundle.pkts.emplace_back(RenderKey(mesh, submesh.materialID));
		}
	}

	return bundle;
}

DynamicRenderBundle RenderMediator::dynamicPass(const Scene& scene) const noexcept {
	DynamicRenderBundle bundle;

	auto lights = scene.query<StaticComponent, RenderComponent, LightComponent>().each();

	bundle.lights.reserve(std::distance(lights.begin(), lights.end()));

	for (const auto& [entity, isStatic, doRender, light] : lights)
		if (isStatic && doRender)
			bundle.lights.emplace_back(light.position, light.color);

	bundle.camera = scene.camera();
	return bundle;
}

} // namespace Lithe
