#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "3d/graphics/BehaviorPose3D.hpp"
#include "3d/graphics/ModelInstancer3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::graphics3d {

// The nodes of a glTF file as one copy of its model holds them, by their index in the file: a node of the tree, a bone of the animator of the copy, or a node that follows a bone. A node without a place in the tree, such as the node of a skinned mesh, whose joints place it, and a node of a scene that the copy does not show, keeps its values here alone, and so does every node that the app took out of the tree.
class ModelNodes3D final {
  public:
    // What a person does with a node, which the node allows while it and every node that holds it allow it.
    enum class Action : std::uint8_t {
        Select,
        Hover,
    };

    // The nodes that the copy placed, by their index in the file, as `ModelInstancer3D::instantiate` gives them.
    ModelNodes3D(Model3D source, nodes3d::Node3D copy, std::vector<nodes3d::Node3D> nodes, const ModelInstancer3D::Types& kinds);

    // The count of the nodes of the file.
    [[nodiscard]] std::size_t size() const noexcept {
        return states.size();
    }
    [[nodiscard]] std::optional<std::size_t> getParent(std::size_t node) const;
    [[nodiscard]] const nodes3d::Node3D& getRoot() const noexcept {
        return root;
    }

    // The node of the tree that a node of the file became, invalid for one without a place in the tree.
    [[nodiscard]] const nodes3d::Node3D& getPlaced(std::size_t node) const {
        return placed.at(node);
    }

    // The node of the file that a node of the tree came from, or none for a node of the app.
    [[nodiscard]] std::optional<std::size_t> find(const nodes3d::Node3D& node) const;

    // The transform of the node in the space of its parent in the file, and in the space of the scene of the file, which is the space of the root of the copy.
    [[nodiscard]] math::Transform3D getTransform(std::size_t node) const;
    [[nodiscard]] math::Mat4 getGlobalMatrix(std::size_t node) const;
    void setPosition(std::size_t node, math::Vec3 value);
    void setRotation(std::size_t node, math::Quat value);
    void setScale(std::size_t node, math::Vec3 value);

    // Whether the node shows with what it holds, unless a node that holds it is hidden.
    [[nodiscard]] bool isVisible(std::size_t node) const;
    void setVisible(std::size_t node, bool value);

    [[nodiscard]] bool isAllowed(std::size_t node, Action action) const;
    void setAllowed(std::size_t node, Action action, bool value);

    // Whether the node and every node that holds it allow the action.
    [[nodiscard]] bool canReceive(std::size_t node, Action action) const;

    // The weights of the morph targets of the mesh of the node, none for a node without targets.
    [[nodiscard]] std::span<const float> getWeights(std::size_t node) const;
    void setWeights(std::size_t node, std::span<const float> values);

  private:
    enum class Place : std::uint8_t {
        Here,
        Tree,
        Bone,
        Follower,
    };

    struct State {
        Place place = Place::Here;
        math::Transform3D transform{};
        bool visible = true;
        bool selectable = true;
        bool hoverable = true;
        std::vector<float> weights{};

        // Whether the node of the tree hangs from the root of the copy instead of the node that holds it in the file, so the visibility of the nodes that hold it reaches it only through here.
        bool detached = false;
    };

    [[nodiscard]] Place findPlace(std::size_t node) const;

    // The place of the node as its tree is now, since the app may take a node or its component away.
    [[nodiscard]] Place getPlace(std::size_t node) const;
    [[nodiscard]] nodes::Component findAttachment(std::size_t node) const;
    [[nodiscard]] nodes::Component findMesh(std::size_t node) const;
    [[nodiscard]] const animation3d::Pose3D* findPose() const;

    // The parts of a bone that the graph sets, whose modifier joins the animator with the first of them.
    [[nodiscard]] BehaviorPose3D::Bone& takeBone(std::size_t node);
    void showDetached();

    Model3D model;
    nodes3d::Node3D root;
    std::vector<nodes3d::Node3D> placed;
    ModelInstancer3D::Types types;
    std::vector<State> states;
    std::unordered_map<std::uint64_t, std::size_t> keys;
    std::shared_ptr<BehaviorPose3D> pose;
    bool hasDetached = false;
};

} // namespace haylen::graphics3d
