#include "haylen/3d/nodes/BehaviorGraph3D.hpp"

#include <algorithm>
#include <utility>

#include "3d/nodes/BehaviorCompiler3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"

namespace haylen::nodes3d {

std::shared_ptr<const BehaviorGraph3D> BehaviorGraph3D::compile(BehaviorGraphData3D description, const BehaviorOperations3D& operations) {
    return BehaviorCompiler3D(std::move(description), operations).compile();
}

std::optional<std::size_t> BehaviorGraph3D::findVariable(std::string_view name) const noexcept {
    const auto position = std::ranges::find(data.variables, name, &BehaviorGraphData3D::Variable::name);
    return position != data.variables.end() ? std::optional(static_cast<std::size_t>(position - data.variables.begin())) : std::nullopt;
}

std::optional<std::size_t> BehaviorGraph3D::findEvent(std::string_view id) const noexcept {
    if (id.empty()) {
        return std::nullopt;
    }

    const auto position = std::ranges::find(data.events, id, &BehaviorGraphData3D::Event::id);
    return position != data.events.end() ? std::optional(static_cast<std::size_t>(position - data.events.begin())) : std::nullopt;
}

} // namespace haylen::nodes3d
