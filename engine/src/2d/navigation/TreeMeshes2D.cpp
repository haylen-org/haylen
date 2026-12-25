#include "2d/navigation/TreeMeshes2D.hpp"

#include <algorithm>

namespace haylen::navigation2d {

// The meshes of a world that ended go as the next ones come, so the list stays as short as the worlds that live.
void TreeMeshes2D::add(const std::shared_ptr<WorldMeshes2D>& meshes) {
    std::erase_if(worlds, [](const std::weak_ptr<WorldMeshes2D>& known) { return known.expired(); });
    worlds.push_back(meshes);
}

std::shared_ptr<const WorldMeshes2D> TreeMeshes2D::find(const nodes2d::NodeTree2D& tree) const {
    for (const std::weak_ptr<WorldMeshes2D>& known : worlds) {
        if (std::shared_ptr<const WorldMeshes2D> meshes = known.lock(); meshes && meshes->holds(tree)) {
            return meshes;
        }
    }

    return nullptr;
}

void TreeMeshes2D::step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs) {
    for (const std::weak_ptr<WorldMeshes2D>& known : worlds) {
        if (const std::shared_ptr<WorldMeshes2D> meshes = known.lock()) {
            meshes->step(clock, deltaSeconds, jobs);
        }
    }
}

bool TreeMeshes2D::isMoving(const core::FrameClock& clock) const {
    // clang-format off
    return std::ranges::any_of(worlds, [&clock](const std::weak_ptr<WorldMeshes2D>& known) {
        const std::shared_ptr<WorldMeshes2D> meshes = known.lock();
        return meshes && meshes->isMoving(clock);
    });
    // clang-format on
}

} // namespace haylen::navigation2d
