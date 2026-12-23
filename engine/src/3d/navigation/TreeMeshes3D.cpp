#include "3d/navigation/TreeMeshes3D.hpp"

#include <algorithm>
#include <optional>

namespace haylen::navigation3d {

// The meshes of a world that ended go as the next ones come, so the list stays as short as the worlds that live.
void TreeMeshes3D::add(const std::shared_ptr<WorldMeshes3D>& meshes) {
    std::erase_if(worlds, [](const std::weak_ptr<WorldMeshes3D>& known) { return known.expired(); });
    worlds.push_back(meshes);
}

std::shared_ptr<const WorldMeshes3D> TreeMeshes3D::find(const nodes3d::NodeTree3D& tree) const {
    for (const std::weak_ptr<WorldMeshes3D>& known : worlds) {
        if (std::shared_ptr<const WorldMeshes3D> meshes = known.lock(); meshes && meshes->holds(tree)) {
            return meshes;
        }
    }

    return nullptr;
}

math::Vec3 TreeMeshes3D::getOffset(const NavMesh3D& mesh) const {
    for (const std::weak_ptr<WorldMeshes3D>& known : worlds) {
        const std::shared_ptr<WorldMeshes3D> meshes = known.lock();
        const std::optional<math::Vec3> offset = meshes ? meshes->findOffset(mesh) : std::nullopt;
        if (offset) {
            return *offset;
        }
    }

    return {};
}

math::Vec3 TreeMeshes3D::getOffset(const Crowd3D& crowd) const {
    for (const std::weak_ptr<WorldMeshes3D>& known : worlds) {
        const std::shared_ptr<WorldMeshes3D> meshes = known.lock();
        const std::optional<math::Vec3> offset = meshes ? meshes->findOffset(crowd) : std::nullopt;
        if (offset) {
            return *offset;
        }
    }

    return {};
}

void TreeMeshes3D::step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs) {
    for (const std::weak_ptr<WorldMeshes3D>& known : worlds) {
        if (const std::shared_ptr<WorldMeshes3D> meshes = known.lock()) {
            meshes->step(clock, deltaSeconds, jobs);
        }
    }
}

bool TreeMeshes3D::isMoving(const core::FrameClock& clock) const {
    // clang-format off
    return std::ranges::any_of(worlds, [&clock](const std::weak_ptr<WorldMeshes3D>& known) {
        const std::shared_ptr<WorldMeshes3D> meshes = known.lock();
        return meshes && meshes->isMoving(clock);
    });
    // clang-format on
}

} // namespace haylen::navigation3d
