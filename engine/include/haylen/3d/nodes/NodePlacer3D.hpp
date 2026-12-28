#pragma once

#include <string_view>

#include "haylen/3d/nodes/Inheritance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes3d {

// What the components that place their node share, such as those that follow a path, another node or a bone: how they find what they follow, the offsets that they check and the way that they write the transform of their node.
class NodePlacer3D final {
  public:
    // Finds a node by its path from the nearest node above `from` that has one there, up to the roots of the tree, or returns an invalid node.
    [[nodiscard]] static Node3D findNode(const Node3D& from, std::string_view path);

    // Finds the nearest node above `from` that holds a component of the type, or returns an invalid node.
    [[nodiscard]] static Node3D findHolder(const Node3D& from, const nodes::ComponentType& type);

    // Takes the node to a place in the space of another node, whichever parent it has. The parts say which of its position, its rotation and its scale it takes from there, and it keeps the others of its own. A node that stands there already does not change, one under a parent whose matrix has no inverse, such as one scaled to nothing, stays as it is, and a place scaled to zero scales the node and leaves its rotation.
    static void place(Node3D node, const Node3D& space, const math::Mat4& target, Inheritance3D parts);

    // Takes the node to a position in the world, or leaves it as it is and returns false while its parent is scaled to nothing, so what moves a node goes on until the parent has room for it again.
    static bool placeInWorld(Node3D node, math::Vec3 position);

    // Throw `std::invalid_argument` for an offset that is not finite and for a rotation without a length, with a sentence that starts with the subject, such as `The bone attachment`. The rotation comes back normalized.
    static void checkPosition(std::string_view subject, math::Vec3 offset);
    [[nodiscard]] static math::Quat checkRotation(std::string_view subject, const math::Quat& rotation);

  private:
    // Reads the parts of a matrix, with the given rotation for one that scales an axis to zero and so holds none.
    [[nodiscard]] static math::Transform3D split(const math::Mat4& matrix, const math::Quat& rotation);
};

} // namespace haylen::nodes3d
