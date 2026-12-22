#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::graphics3d {

// Carries the content of a model file that hot reload read again into the model and into the trees that show it. Every handle of the model shows the new file, every `mesh3d` component that shows a mesh of the model takes the mesh of the same place in the new file, with its materials, skin and morph weights, while the materials that the app gave the component stay, and every `animator3d` component that holds the skeleton or the clips of the model takes the new skeleton and the new clips of the same names. The nodes that the model placed keep their transforms, cameras and lights, which the app may have changed, so a file whose nodes changed shows its new nodes once the app places the model again.
class ModelReload3D final {
  public:
    // The component types of the meshes and of the animators, where the animators are null when the app leaves out the plugin of 3D animation.
    struct Types {
        std::shared_ptr<const nodes::ComponentType> mesh;
        std::shared_ptr<const nodes::ComponentType> animator;
    };

    // Puts the content of `fresh` into `model` and into the components of every tree of `nodes`, or of no tree when the app leaves out the nodes.
    static void apply(Model3D& model, Model3D fresh, nodes::NodesPlugin* nodes, const Types& types);

  private:
    ModelReload3D(const Model3D& previous, const Model3D& current, const Types& kinds) noexcept : before(previous), after(current), types(kinds) {}

    void refreshTree(nodes::NodeTree& tree) const;
    void refreshMeshes(nodes::ComponentPool& pool) const;
    void refreshAnimator(animation3d::Animator3D animator) const;
    [[nodiscard]] std::vector<Material3D> getMaterials(std::size_t mesh, const std::vector<Material3D>& held) const;
    [[nodiscard]] std::shared_ptr<const animation3d::Skin3D> getSkin(const std::shared_ptr<const animation3d::Skin3D>& held) const;
    [[nodiscard]] std::shared_ptr<const animation3d::Clip3D> findClip(const std::string& name) const;
    [[nodiscard]] bool ownsMaterial(std::size_t mesh, const Material3D& material) const;
    [[nodiscard]] bool hasSameNodes() const;

    const Model3D& before;
    const Model3D& after;
    const Types& types;
};

} // namespace haylen::graphics3d
