#include "haylen/3d/nodes/NodePlacer3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::nodes3d {

Node3D NodePlacer3D::findNode(const Node3D& from, std::string_view path) {
    for (Node3D above = from.getParent(); above.isValid(); above = above.getParent()) {
        if (const Node3D found = above.find(path); found.isValid()) {
            return found;
        }
    }

    return from.getTree().find(path);
}

Node3D NodePlacer3D::findHolder(const Node3D& from, const nodes::ComponentType& type) {
    const nodes::ComponentStore& components = from.getTree().getComponents();
    Node3D holder = from.getParent();
    while (holder.isValid() && !components.has(holder, type)) {
        holder = holder.getParent();
    }

    return holder;
}

void NodePlacer3D::place(Node3D node, const Node3D& space, const math::Mat4& target, Inheritance3D parts) {
    const Node3D parent = node.getParent();
    const math::Vec3 above = parent.isValid() ? parent.getWorldScale() : math::Vec3{1.0F, 1.0F, 1.0F};
    if (parent != space && (above.x == 0.0F || above.y == 0.0F || above.z == 0.0F)) {
        return;
    }

    // A node right under the space takes the matrix as it is, and any other one takes it through the space of its parent.
    const math::Transform3D held = node.getTransform();
    const math::Quat facing = held.foldMirrors().rotation;
    math::Transform3D placed;
    if (parent == space) {
        placed = split(target, facing);
    } else {
        const math::Mat4 world = space.getWorldMatrix() * target;
        placed = split(parent.isValid() ? parent.getWorldMatrix().getAffineInverse() * world : world, facing);
    }

    // A part that the node does not inherit is where it sits in the world.
    if (const Inheritance3D inherited = node.getInheritance(); parent.isValid() && !inherited.isFull()) {
        const math::Transform3D world = split(space.getWorldMatrix() * target, facing);
        placed.position = inherited.position ? placed.position : world.position;
        placed.rotation = inherited.rotation ? placed.rotation : world.rotation;
        placed.scale = inherited.scale ? placed.scale : world.scale;
    }

    // A node that keeps its own scale keeps the half turn of its mirrors with it, so its rotation leaves that turn out.
    if (!parts.scale) {
        placed.rotation = placed.rotation * math::Transform3D{.scale = held.scale}.foldMirrors().rotation.getInverse();
    }

    placed.position = parts.position ? placed.position : held.position;
    placed.rotation = parts.rotation ? placed.rotation : held.rotation;
    placed.scale = parts.scale ? placed.scale : held.scale;
    if (placed != held) {
        node.setTransform(placed);
    }
}

bool NodePlacer3D::placeInWorld(Node3D node, math::Vec3 position) {
    const Node3D parent = node.getParent();
    if (parent.isValid() && node.getInheritance().position && !parent.getWorldMatrix().isInvertible()) {
        return false;
    }

    node.setWorldPosition(position);
    return true;
}

void NodePlacer3D::checkPosition(std::string_view subject, math::Vec3 offset) {
    if (!offset.isFinite()) {
        throw std::invalid_argument(std::format("{} property \"offsetPosition\" takes finite numbers.", subject));
    }
}

math::Quat NodePlacer3D::checkRotation(std::string_view subject, const math::Quat& rotation) {
    const float length = std::sqrt((rotation.x * rotation.x) + (rotation.y * rotation.y) + (rotation.z * rotation.z) + (rotation.w * rotation.w));
    if (!std::isfinite(length) || length <= 0.0F) {
        throw std::invalid_argument(std::format("{} property \"offsetRotation\" takes a rotation with a length.", subject));
    }

    return rotation.getNormalized();
}

math::Transform3D NodePlacer3D::split(const math::Mat4& matrix, const math::Quat& rotation) {
    const math::Mat3 axes = matrix.getLinear();
    const math::Vec3 scale{axes.getColumn(0).getLength(), axes.getColumn(1).getLength(), axes.getColumn(2).getLength()};
    if (scale.x == 0.0F || scale.y == 0.0F || scale.z == 0.0F) {
        return {matrix.getTranslation(), rotation, scale};
    }

    return math::Transform3D::fromMatrix(matrix);
}

} // namespace haylen::nodes3d
