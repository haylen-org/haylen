#include "3d/graphics/NodeDrawings3D.hpp"

#include <algorithm>

#include "3d/nodes/MarkerComponent3D.hpp"
#include "3d/nodes/PathComponent3D.hpp"
#include "3d/nodes/PathCurve3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

void NodeDrawings3D::drawPaths(nodes::NodeTree& tree, DebugDraw3D& draw, math::Color color) {
    nodes::ComponentStore& components = tree.getComponents();
    for (std::size_t column = 0; column < components.getColumnCount(); ++column) {
        const auto* paths = dynamic_cast<const nodes3d::PathComponent3D::Pool*>(&components.getColumn(column).pool);
        for (std::size_t index = 0; paths != nullptr && index < paths->size(); ++index) {
            const nodes3d::PathComponent3D::Entry& entry = paths->at(index);
            if (entry.curve && entry.node.isWorldEnabled()) {
                drawPath(entry.node, *entry.curve, draw, color);
            }
        }
    }
}

void NodeDrawings3D::drawPath(const nodes3d::Node3D& node, const nodes3d::PathCurve3D& curve, DebugDraw3D& draw, math::Color color) {
    const math::Mat4 world = node.getWorldMatrix();
    const nodes3d::PathCurve3D::Place start = curve.getPlace(0.0F);
    math::Vec3 from = world.apply(start.position);
    draw.drawText(from, node.getName(), color, {});
    draw.drawArrow(from, world.apply(start.position + start.forward * kMarkLength), color, {});

    const std::size_t lines = std::min(curve.getSpline().getSegmentCount() * kLinesPerSegment, kMaxLines);
    for (std::size_t line = 1; line <= lines; ++line) {
        const nodes3d::PathCurve3D::Place place = curve.getPlace(curve.getLength() * static_cast<float>(line) / static_cast<float>(lines));
        const math::Vec3 to = world.apply(place.position);
        draw.drawLine(from, to, color, {});
        if (line % kLinesPerMark == 0) {
            draw.drawLine(to, world.apply(place.position + place.up * kMarkLength), color, {});
        }

        from = to;
    }
}

void NodeDrawings3D::drawMarkers(nodes::NodeTree& tree, DebugDraw3D& draw) {
    nodes::ComponentStore& components = tree.getComponents();
    for (std::size_t column = 0; column < components.getColumnCount(); ++column) {
        const auto* markers = dynamic_cast<const nodes3d::MarkerComponent3D::Pool*>(&components.getColumn(column).pool);
        for (std::size_t index = 0; markers != nullptr && index < markers->size(); ++index) {
            const nodes3d::MarkerComponent3D::Entry& entry = markers->at(index);
            if (!entry.node.isWorldEnabled()) {
                continue;
            }

            const nodes3d::MarkerComponent3D::Settings& settings = entry.settings;
            const math::Vec3 position = entry.node.getWorldPosition();
            draw.drawAxes(entry.node.getWorldMatrix(), settings.size, {});
            draw.drawSphere(position, settings.size * kMarkerSphere, settings.color, {});
            if (settings.label) {
                draw.drawText(position, entry.node.getName(), settings.color, {});
            }
        }
    }
}

} // namespace haylen::graphics3d
