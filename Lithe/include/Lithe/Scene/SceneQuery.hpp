#pragma once

#include "ISceneResourceQuery.hpp"
#include "Scene.hpp"

namespace Lithe {

class WholeSceneMeshQuery final: public ISceneResourceQuery {

public:

	const Scene& scene;

	WholeSceneMeshQuery(const Scene& s) : scene(s) { }

	[[nodiscard]] std::vector<MeshID> meshIDs() override;
};

// class StaticMeshQuery final: public ISceneResourceQuery {
// public:
//
//	const Scene& scene;
//
//	[[nodiscard]] std::vector<MeshID> meshIDs() override;
//};
//
// class DynamicMeshQuery final: public ISceneResourceQuery {
// public:
//
//	const Scene& scene;
//
//	[[nodiscard]] std::vector<MeshID> meshIDs() override;
//};

} // namespace Lithe
