#include "3d/graphics/ModelReload3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

// The content that the model had stays only in `previous` while the trees move to the new one.
void ModelReload3D::apply(Model3D& model, Model3D fresh, nodes::NodesPlugin* nodes, const Types& types) {
    const Model3D previous = model.take(std::move(fresh));
    const ModelReload3D reload(previous, model, types);
    if (!reload.hasSameNodes()) {
        core::Log::warning("The nodes of the model \"{}\" changed, and the copies of it that the app placed keep the nodes they had. Place the model again to show its new nodes.", model.getFile());
    }

    if (nodes != nullptr) {
        nodes->forEachTree(false, [&reload](nodes::NodeTree& tree) { reload.refreshTree(tree); });
    }
}

void ModelReload3D::refreshTree(nodes::NodeTree& tree) const {
    nodes::ComponentStore& components = tree.getComponents();
    for (std::size_t place = 0; place < components.getColumnCount(); ++place) {
        const nodes::ComponentStore::Column column = components.getColumn(place);
        const nodes::ComponentType* type = &column.pool.getType();
        if (type == types.mesh.get()) {
            refreshMeshes(column.pool);
            continue;
        }

        if (type != types.animator.get()) {
            continue;
        }

        for (std::size_t slot = 0; slot < column.indices.size(); ++slot) {
            if (column.indices[slot] != nodes::ComponentStore::kAbsent) {
                const nodes::Node node = tree.getNodeAt(static_cast<std::uint32_t>(slot));
                refreshAnimator(animation3d::Animator3D(nodes::Component(node, types.animator)));
            }
        }
    }
}

// A component that shows a mesh of the model takes the mesh of the same place in the new file, and keeps it when the new file has fewer meshes. The weights of its morph targets start again from those of the new mesh once the count of its targets changed.
void ModelReload3D::refreshMeshes(nodes::ComponentPool& components) const {
    auto& pool = static_cast<MeshComponent3D::Pool&>(components);
    const std::span<const Mesh3D> previous = before.getMeshes();
    const std::span<const Mesh3D> current = after.getMeshes();
    for (std::size_t index = 0; index < pool.size(); ++index) {
        const MeshComponent3D::Entry& entry = pool.at(index);
        const auto found = std::ranges::find(previous, entry.mesh);
        const auto mesh = static_cast<std::size_t>(found - previous.begin());
        if (found == previous.end() || mesh >= current.size()) {
            continue;
        }

        const bool targetsChanged = previous[mesh].getMorphReaches().size() != current[mesh].getMorphReaches().size();
        std::shared_ptr<const animation3d::Skin3D> skin = getSkin(entry.skin);
        const bool skinChanged = skin != entry.skin;
        pool.setMesh(index, current[mesh], getMaterials(mesh, entry.materials));
        if (skinChanged) {
            pool.setSkin(index, std::move(skin));
        }

        if (targetsChanged) {
            const std::span<const float> weights = after.getMeshWeights(mesh);
            pool.setMorphWeights(index, std::vector<float>(weights.begin(), weights.end()));
        }
    }
}

// An animator that holds the skeleton of the model takes the new skeleton, and each clip of the model that it holds gives way to the clip of the same name in the new file, or goes when the file lost it.
void ModelReload3D::refreshAnimator(animation3d::Animator3D animator) const {
    if (before.getSkeleton() != nullptr && animator.getSkeleton() == before.getSkeleton()) {
        animator.setSkeleton(after.getSkeleton());
    }

    const std::span<const std::shared_ptr<const animation3d::Clip3D>> previous = before.getClips();
    const std::vector<std::shared_ptr<const animation3d::Clip3D>> held = animator.getClips();
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : held) {
        if (std::ranges::find(previous, clip) == previous.end()) {
            continue;
        }

        animator.removeClip(clip->getName());
        if (std::shared_ptr<const animation3d::Clip3D> replacement = findClip(clip->getName())) {
            animator.addClip(std::move(replacement));
        }
    }
}

// Each slot takes the material of the new file, unless the component holds a material there that the app gave it.
std::vector<Material3D> ModelReload3D::getMaterials(std::size_t mesh, const std::vector<Material3D>& held) const {
    const std::span<const Material3D> slots = after.getMeshMaterials(mesh);
    std::vector<Material3D> materials(slots.begin(), slots.end());
    for (std::size_t slot = 0; slot < materials.size() && slot < held.size(); ++slot) {
        if (!ownsMaterial(mesh, held[slot])) {
            materials[slot] = held[slot];
        }
    }

    return materials;
}

std::shared_ptr<const animation3d::Skin3D> ModelReload3D::getSkin(const std::shared_ptr<const animation3d::Skin3D>& held) const {
    const std::span<const std::shared_ptr<const animation3d::Skin3D>> previous = before.getSkins();
    const auto found = std::ranges::find(previous, held);
    if (held == nullptr || found == previous.end()) {
        return held;
    }

    const auto skin = static_cast<std::size_t>(found - previous.begin());
    return skin < after.getSkins().size() ? after.getSkins()[skin] : nullptr;
}

std::shared_ptr<const animation3d::Clip3D> ModelReload3D::findClip(const std::string& name) const {
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : after.getClips()) {
        if (clip->getName() == name) {
            return clip;
        }
    }

    return nullptr;
}

bool ModelReload3D::ownsMaterial(std::size_t mesh, const Material3D& material) const {
    const std::span<const Material3D> slots = before.getMeshMaterials(mesh);
    return std::ranges::find(slots, material) != slots.end() || std::ranges::find(before.getMaterials(), material) != before.getMaterials().end();
}

// The nodes match when the new file keeps the names, the hierarchy and the parts of every node, whose transforms, cameras and lights may differ.
bool ModelReload3D::hasSameNodes() const {
    const std::span<const ModelData3D::Node> previous = before.getNodes();
    const std::span<const ModelData3D::Node> current = after.getNodes();
    if (previous.size() != current.size()) {
        return false;
    }

    for (std::size_t index = 0; index < previous.size(); ++index) {
        const ModelData3D::Node& was = previous[index];
        const ModelData3D::Node& is = current[index];
        const bool sameParts = was.mesh == is.mesh && was.skin == is.skin && was.camera.has_value() == is.camera.has_value() && was.light.has_value() == is.light.has_value() && was.bone == is.bone;
        if (was.name != is.name || was.children != is.children || !sameParts) {
            return false;
        }
    }

    return true;
}

} // namespace haylen::graphics3d
