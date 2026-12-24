#include "support/BehaviorGraphRun.hpp"

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/gltf/BehaviorParser3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/RecordingBehaviorTarget.hpp"

namespace haylen::test {

std::string BehaviorGraphRun::play(const core::Json& graph) {
    nodes3d::BehaviorGraphData3D data = gltf::BehaviorParser3D::parse(graph);
    if (!data.problem.empty()) {
        return data.problem;
    }

    std::shared_ptr<const nodes3d::BehaviorGraph3D> compiled;
    try {
        const nodes3d::BehaviorOperations3D operations;
        compiled = nodes3d::BehaviorGraph3D::compile(std::move(data), operations);
    } catch (const std::invalid_argument& error) {
        return error.what();
    }

    RecordingBehaviorTarget target;
    target.keepsEvents = false;
    target.parents = {std::nullopt, 0, 1, 0};
    target.animations = {{.start = 0.0, .end = 2.0}, {.start = 0.5, .end = 0.5}};
    for (std::size_t node = 0; node < target.parents.size(); ++node) {
        target.properties.push_back({.pointer = std::format("/nodes/{}/translation", node), .value = nodes3d::BehaviorValue3D::fromVec3({})});
        target.properties.push_back({.pointer = std::format("/nodes/{}/rotation", node), .value = nodes3d::BehaviorValue3D::fromQuat({}), .rotation = true});
    }

    nodes3d::BehaviorPlayer3D player(compiled, target, {.maxOperations = 4096, .maxDelays = 16, .maxInterpolations = 16});
    player.update(0.0);
    for (std::size_t event = 0; event < compiled->getData().events.size(); ++event) {
        const std::vector<nodes3d::BehaviorValue3D> values(player.getEventValues(event).begin(), player.getEventValues(event).end());
        player.emit(event, values);
    }

    player.select({.node = 2, .controller = 1, .point = math::Vec3(1.0F, 2.0F, 3.0F)});
    player.hover(0, 2);
    player.update(0.05);
    player.hover(0, std::nullopt);
    for (int update = 0; update < 8; ++update) {
        player.update(0.25);
    }

    return player.getProblem();
}

} // namespace haylen::test
