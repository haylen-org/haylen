#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics3d {

// Places a model in a tree of 3D nodes under one root node. The nodes of the file become nodes of the tree with their names, transforms and extras, each mesh a `mesh3d` component with its materials and morph weights, each camera a `camera3d` component and each light of `KHR_lights_punctual` a `light3d` component, and a model with a skeleton or clips gets an `animator3d` component on the root that holds them. The bones of the skeleton stay in the animator: a node of the file under a bone follows it through a `boneAttachment3d` component under the root, and a skinned mesh, whose vertices its joints place, sits on a node under the root without a transform of its own, as glTF places it.
class ModelInstancer3D final {
  public:
    // The component types that the nodes of a model take, where the animators and the bone attachments are null when the app leaves out the plugin of 3D animation.
    struct Types {
        std::shared_ptr<const nodes::ComponentType> mesh;
        std::shared_ptr<const nodes::ComponentType> animator;
        std::shared_ptr<const nodes::ComponentType> boneAttachment;
        std::shared_ptr<const nodes::ComponentType> camera;
        std::shared_ptr<const nodes::ComponentType> light;
    };

    // Throws `std::logic_error` for a model with a skeleton or clips when the types lack the animators, and leaves the tree as it was when anything fails.
    [[nodiscard]] static nodes3d::Node3D instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, const Types& types);

  private:
    ModelInstancer3D(const Model3D& source, nodes3d::NodeTree3D& owner, const Types& kinds) noexcept : model(source), tree(owner), types(kinds) {}

    void build(const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties);
    void place(std::size_t node, const nodes3d::Node3D& parent, const std::string& bone);
    [[nodiscard]] nodes3d::Node3D addBoneFollower(std::size_t node, const std::string& bone);
    void addParts(std::size_t node, const nodes3d::Node3D& holder);
    void addMesh(std::size_t node, const nodes3d::Node3D& holder);
    [[nodiscard]] nodes3d::NodeProperties3D getProperties(std::size_t node) const;

    const Model3D& model;
    nodes3d::NodeTree3D& tree;
    const Types& types;
    nodes3d::Node3D root{};
};

} // namespace haylen::graphics3d
