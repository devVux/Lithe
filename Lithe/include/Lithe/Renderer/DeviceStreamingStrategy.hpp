#pragma once

#include "IDs.hpp"
#include "ISceneResourceQuery.hpp"

#include <glm/glm.hpp>
#include <vector>

namespace Lithe {

class StreamingStrategy {

public:

	virtual ~StreamingStrategy() noexcept = default;

	[[nodiscard]] virtual std::vector<MeshID> meshesToLoad()  = 0;
	[[nodiscard]] virtual std::vector<MeshID> meshesToEvict() = 0;
};

class WholeSceneStreamingStrategy final: public StreamingStrategy {

public:

	ISceneResourceQuery& query;

	WholeSceneStreamingStrategy(ISceneResourceQuery& q) : query(q) { }

	[[nodiscard]] std::vector<MeshID> meshesToLoad() override { return query.meshIDs(); }

	[[nodiscard]] std::vector<MeshID> meshesToEvict() override { return {}; }
};

// class ChunkedStreaming {
// glm::vec3 observer;
// meshesToLoad	()
//};

} // namespace Lithe
