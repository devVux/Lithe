#pragma once

#include "IDs.hpp"

#include <vector>

namespace Lithe {

class ISceneResourceQuery {
public:

	virtual ~ISceneResourceQuery() noexcept = default;

	[[nodiscard]] virtual std::vector<MeshID> meshIDs() = 0;
};

} // namespace Lithe
