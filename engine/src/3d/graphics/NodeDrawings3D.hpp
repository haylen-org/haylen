#pragma once

#include <cstddef>

#include "haylen/math/Color.hpp"

namespace haylen::nodes {
class NodeTree;
}

namespace haylen::nodes3d {
class Node3D;
class PathCurve3D;
} // namespace haylen::nodes3d

namespace haylen::graphics3d {

class DebugDraw3D;

// Draws the components of 3D nodes that show nothing by themselves, for the debug drawings `paths3d` and `markers3d`.
class NodeDrawings3D final {
  public:
    // The curve of every `path3d` of the tree whose node is on, with an arrow along its direction at the start, a short line along its up at even steps and the name of its node.
    static void drawPaths(nodes::NodeTree& tree, DebugDraw3D& draw, math::Color color);

    // The axes of every `marker3d` of the tree whose node is on, with a sphere and the name of the node in the color of the marker.
    static void drawMarkers(nodes::NodeTree& tree, DebugDraw3D& draw);

  private:
    static void drawPath(const nodes3d::Node3D& node, const nodes3d::PathCurve3D& curve, DebugDraw3D& draw, math::Color color);

    // The lines of each segment of a curve, the most lines of a path, and the lines from one mark of its up to the next.
    static constexpr std::size_t kLinesPerSegment = 16;
    static constexpr std::size_t kMaxLines = 2048;
    static constexpr std::size_t kLinesPerMark = 4;

    // The meters of the marks of a path, and the radius of the sphere of a marker against its size.
    static constexpr float kMarkLength = 0.25F;
    static constexpr float kMarkerSphere = 0.25F;
};

} // namespace haylen::graphics3d
