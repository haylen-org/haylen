#include "3d/graphics/ModelNodes3D.hpp"

#include <algorithm>
#include <span>
#include <string_view>
#include <utility>

#include "3d/graphics/MeshComponent3D.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::graphics3d {

ModelNodes3D::ModelNodes3D(Model3D source, nodes3d::Node3D copy, std::vector<nodes3d::Node3D> nodes, const ModelInstancer3D::Types& kinds) : model(std::move(source)), root(std::move(copy)), placed(std::move(nodes)), types(kinds) {
    const gltf::GltfDocument3D& objects = *model.getObjects();
    states.resize(objects.nodes.size());
    placed.resize(std::max(placed.size(), states.size()));
    for (std::size_t index = 0; index < states.size(); ++index) {
        const gltf::GltfNode3D& node = objects.nodes[index];
        State& state = states[index];
        state.transform = model.getNodes()[index].transform;
        state.visible = node.visible;
        state.selectable = node.selectable;
        state.hoverable = node.hoverable;
        state.place = findPlace(index);
        if (node.mesh) {
            const gltf::GltfMesh3D& mesh = objects.meshes[*node.mesh];
            state.weights = node.weights.empty() ? mesh.weights : node.weights;
            state.weights.resize(mesh.getTargetCount());
        }

        if (!placed[index].isValid()) {
            continue;
        }

        keys.emplace(placed[index].getKey(), index);
        state.detached = node.parent && placed[index].getParent() != placed[*node.parent];
        hasDetached = hasDetached || state.detached;
    }

    showDetached();
}

std::optional<std::size_t> ModelNodes3D::getParent(std::size_t node) const {
    return model.getObjects()->nodes.at(node).parent;
}

std::optional<std::size_t> ModelNodes3D::find(const nodes3d::Node3D& node) const {
    const auto found = keys.find(node.getKey());
    return found != keys.end() && placed[found->second] == node ? std::optional(found->second) : std::nullopt;
}

math::Transform3D ModelNodes3D::getTransform(std::size_t node) const {
    const State& state = states.at(node);
    switch (getPlace(node)) {
    case Place::Here:
        return state.transform;
    case Place::Tree:
        return placed[node].getTransform();
    case Place::Follower: {
        const nodes::Component attachment = findAttachment(node);
        return {.position = attachment.get("offsetPosition").getVec3(), .rotation = attachment.get("offsetRotation").getQuat(), .scale = placed[node].getScale()};
    }
    case Place::Bone:
        break;
    }

    const std::string& name = model.getNodes()[node].name;
    const animation3d::Pose3D* shown = findPose();
    const std::optional<std::size_t> bone = shown != nullptr ? shown->getSkeleton().findBone(name) : std::nullopt;
    math::Transform3D local = bone ? shown->getLocalTransforms()[*bone] : state.transform;
    if (const BehaviorPose3D::Bone* set = pose ? pose->find(name) : nullptr) {
        local.position = set->position.value_or(local.position);
        local.rotation = set->rotation.value_or(local.rotation);
        local.scale = set->scale.value_or(local.scale);
    }

    return local;
}

math::Mat4 ModelNodes3D::getGlobalMatrix(std::size_t node) const {
    math::Mat4 matrix = getTransform(node).toMatrix();
    for (std::optional<std::size_t> holder = getParent(node); holder; holder = getParent(*holder)) {
        matrix = getTransform(*holder).toMatrix() * matrix;
    }

    return matrix;
}

void ModelNodes3D::setPosition(std::size_t node, math::Vec3 value) {
    states.at(node).transform.position = value;
    const Place place = getPlace(node);
    if (place == Place::Tree) {
        placed[node].setPosition(value);
    } else if (place == Place::Follower) {
        findAttachment(node).set("offsetPosition", core::Variant::fromVec3(value));
    } else if (place == Place::Bone) {
        takeBone(node).position = value;
    }
}

void ModelNodes3D::setRotation(std::size_t node, math::Quat value) {
    states.at(node).transform.rotation = value;
    const Place place = getPlace(node);
    if (place == Place::Tree) {
        placed[node].setRotation(value);
    } else if (place == Place::Follower) {
        findAttachment(node).set("offsetRotation", core::Variant::fromQuat(value));
    } else if (place == Place::Bone) {
        takeBone(node).rotation = value;
    }
}

void ModelNodes3D::setScale(std::size_t node, math::Vec3 value) {
    states.at(node).transform.scale = value;
    const Place place = getPlace(node);
    if (place == Place::Tree || place == Place::Follower) {
        placed[node].setScale(value);
    } else if (place == Place::Bone) {
        takeBone(node).scale = value;
    }
}

bool ModelNodes3D::isVisible(std::size_t node) const {
    const State& state = states.at(node);
    return placed[node].isValid() && !state.detached ? placed[node].isVisible() : state.visible;
}

void ModelNodes3D::setVisible(std::size_t node, bool value) {
    State& state = states.at(node);
    state.visible = value;
    if (placed[node].isValid() && !state.detached) {
        placed[node].setVisible(value);
    }

    showDetached();
}

bool ModelNodes3D::isAllowed(std::size_t node, Action action) const {
    const State& state = states.at(node);
    return action == Action::Select ? state.selectable : state.hoverable;
}

void ModelNodes3D::setAllowed(std::size_t node, Action action, bool value) {
    State& state = states.at(node);
    (action == Action::Select ? state.selectable : state.hoverable) = value;
}

bool ModelNodes3D::canReceive(std::size_t node, Action action) const {
    for (std::optional<std::size_t> holder = node; holder; holder = getParent(*holder)) {
        if (!isAllowed(*holder, action)) {
            return false;
        }
    }

    return true;
}

std::span<const float> ModelNodes3D::getWeights(std::size_t node) const {
    const State& state = states.at(node);
    const nodes::Component mesh = state.weights.empty() ? nodes::Component() : findMesh(node);
    const std::span<const float> shown = mesh.isValid() ? MeshComponent3D::getMorphWeights(mesh) : std::span<const float>();
    return shown.size() == state.weights.size() ? shown : state.weights;
}

void ModelNodes3D::setWeights(std::size_t node, std::span<const float> values) {
    State& state = states.at(node);
    state.weights.assign(values.begin(), values.end());
    const nodes::Component mesh = findMesh(node);
    if (mesh.isValid() && MeshComponent3D::getMorphWeights(mesh).size() == state.weights.size()) {
        MeshComponent3D::setMorphWeights(mesh, state.weights);
    }
}

// The joints of a skinned mesh place it, so its node keeps its transform here, and a node whose parent is a bone follows that bone.
ModelNodes3D::Place ModelNodes3D::findPlace(std::size_t node) const {
    const ModelData3D::Node& source = model.getNodes()[node];
    if (source.bone) {
        return Place::Bone;
    }

    if (!placed[node].isValid() || (source.mesh && source.skin)) {
        return Place::Here;
    }

    return source.parent && model.getNodes()[*source.parent].bone ? Place::Follower : Place::Tree;
}

ModelNodes3D::Place ModelNodes3D::getPlace(std::size_t node) const {
    const Place place = states[node].place;
    const bool gone = (place == Place::Tree && !placed[node].isValid()) || (place == Place::Follower && !findAttachment(node).isValid());
    return gone || (place == Place::Bone && findPose() == nullptr) ? Place::Here : place;
}

nodes::Component ModelNodes3D::findAttachment(std::size_t node) const {
    return placed[node].isValid() ? placed[node].findComponent(types.boneAttachment) : nodes::Component();
}

nodes::Component ModelNodes3D::findMesh(std::size_t node) const {
    return placed[node].isValid() ? placed[node].findComponent(types.mesh) : nodes::Component();
}

const animation3d::Pose3D* ModelNodes3D::findPose() const {
    const nodes::Component animator = types.animator && root.isValid() ? root.findComponent(types.animator) : nodes::Component();
    return animator.isValid() ? animation3d::Animator3D(animator).getPose() : nullptr;
}

BehaviorPose3D::Bone& ModelNodes3D::takeBone(std::size_t node) {
    constexpr std::string_view kModifier = "haylen.behavior3d";
    animation3d::Animator3D animator(root.findComponent(types.animator));
    if (!pose || animator.findModifier(kModifier) != pose) {
        pose = pose ? pose : std::make_shared<BehaviorPose3D>();
        animator.removeModifier(kModifier);
        animator.addModifier(kModifier, pose);
    }

    return pose->take(model.getNodes()[node].name, *animator.getSkeleton());
}

// A node that hangs from the root of the copy shows only while every node that holds it in the file does.
void ModelNodes3D::showDetached() {
    for (std::size_t node = 0; hasDetached && node < states.size(); ++node) {
        if (!states[node].detached || !placed[node].isValid()) {
            continue;
        }

        bool shown = states[node].visible;
        for (std::optional<std::size_t> holder = getParent(node); shown && holder; holder = getParent(*holder)) {
            shown = isVisible(*holder);
        }

        if (placed[node].isVisible() != shown) {
            placed[node].setVisible(shown);
        }
    }
}

} // namespace haylen::graphics3d
