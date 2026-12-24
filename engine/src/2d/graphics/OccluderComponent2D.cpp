#include "2d/graphics/OccluderComponent2D.hpp"

#include <memory>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"

namespace haylen::graphics2d {

OccluderComponent2D::OccluderComponent2D(core::TypeRegistry& types) : ComponentType(types.add<Settings>()) {}

void OccluderComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Occluder = lighting2d::Occluder2D;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("OccluderComponent2D");
    type.defaults();
    type.nested<&Settings::occluder, &Occluder::points>("points", {.flags = saved});
    type.nested<&Settings::occluder, &Occluder::closed>("closed", {.flags = saved});
    type.nested<&Settings::occluder, &Occluder::cull>("cull", {.flags = saved});
    type.nested<&Settings::occluder, &Occluder::mask>("mask", {.flags = saved});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> OccluderComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void OccluderComponent2D::Pool::add(const nodes::Node&) {
    entries.emplace_back();
}

void OccluderComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void OccluderComponent2D::Pool::apply(std::size_t index) {
    const lighting2d::Occluder2D& occluder = entries[index].occluder;
    if (!occluder.points.empty()) {
        occluder.validate();
    }
}

void OccluderComponent2D::Pool::copy(std::size_t index, const nodes::Node&) {
    Settings copied = entries[index];
    entries.push_back(std::move(copied));
}

void OccluderComponent2D::Pool::run(nodes::Phase, const Batch&) {}

const lighting2d::Occluder2D* OccluderComponent2D::Pool::place(std::size_t index, const nodes2d::WorldState2D& world) {
    lighting2d::Occluder2D& occluder = entries[index].occluder;
    if (occluder.points.empty()) {
        return nullptr;
    }

    const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world.transform);
    occluder.position = placement.position;
    occluder.rotation = placement.rotation;
    occluder.scale = placement.scale;
    return &occluder;
}

bool OccluderComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world, const math::Rect2D&) {
    const lighting2d::Occluder2D* occluder = place(index, world);
    if (occluder == nullptr) {
        return false;
    }

    renderer.drawOccluder(*occluder);
    return true;
}

} // namespace haylen::graphics2d
