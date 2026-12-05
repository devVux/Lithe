#include "SceneQuery.hpp"

#include "Components.hpp"

namespace Lithe {

std::vector<MeshID> WholeSceneMeshQuery::meshIDs() {
	auto res = scene.query<MeshComponent, RenderComponent>().each();

	std::vector<MeshID> ids;
	for (const auto& [entity, mesh, doRender] : res)
		if (doRender)
			ids.push_back(mesh);

	return ids;
}

// std::vector<MeshID> StaticMeshQuery::meshIDs() {
//	auto res = scene.query<MeshComponent, RenderComponent, StaticComponent>().each();
//
//	std::vector<MeshID> ids;
//	for (const auto& [entity, mesh, doRender, isStatic] : res)
//		if (doRender && isStatic)
//			ids.push_back(mesh);
//
//	return ids;
//}
//
// std::vector<MeshID> DynamicMeshQuery::meshIDs() {
//	auto res = scene.query<MeshComponent, RenderComponent, StaticComponent>().each();
//
//	std::vector<MeshID> ids;
//	for (const auto& [entity, mesh, doRender, isStatic] : res)
//		if (doRender && not isStatic)
//			ids.push_back(mesh);
//
//	return ids;
//}

} // namespace Lithe
