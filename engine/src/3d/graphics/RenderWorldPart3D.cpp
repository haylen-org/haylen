#include "3d/graphics/RenderWorldPart3D.hpp"

#include <utility>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"

namespace haylen::graphics3d {

RenderWorldPart3D::RenderWorldPart3D(std::shared_ptr<RenderWorld3D> held, nodes3d::NodeTree3D& tree) : world(std::move(held)) {
    world->setOrigin(tree.getOrigin());
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D& shift) { world->setOrigin(shift.origin); }, {.priority = nodes3d::NodeTree3D::kRenderPriority});
}

RenderWorldPart3D::~RenderWorldPart3D() {
    shifted.disconnect();
}

} // namespace haylen::graphics3d
