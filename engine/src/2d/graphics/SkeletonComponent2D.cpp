#include "2d/graphics/SkeletonComponent2D.hpp"

#include <utility>

#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"

namespace haylen::graphics2d {

SkeletonComponent2D::SkeletonComponent2D(core::TypeRegistry& types) : ComponentType(types.add<Settings>()) {}

void SkeletonComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("SkeletonComponent2D");
    type.defaults();
    type.field<&Settings::color>("color", {.flags = {.serialize = true, .animate = true, .inspect = true}});
    type.field<&Settings::layer>("layer", {.flags = {.serialize = true, .inspect = true}});
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> SkeletonComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void SkeletonComponent2D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = node});
}

void SkeletonComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void SkeletonComponent2D::Pool::copy(std::size_t index, const nodes::Node& node) {
    entries.push_back({.settings = entries[index].settings, .node = node});
}

void SkeletonComponent2D::Pool::run(nodes::Phase, const Batch&) {}

std::optional<DrawablePool2D::Bounds> SkeletonComponent2D::Pool::getBounds(std::size_t index, const nodes2d::WorldState2D&) const {
    const animation2d::Pose2D* pose = animation2d::Animator2D::findPose(entries[index].node);
    if (pose == nullptr) {
        return std::nullopt;
    }

    const math::Rect2D area = skeletons.getBounds(*pose);
    return Bounds{.content = area, .drawn = area};
}

DrawablePool2D::Standing SkeletonComponent2D::Pool::getStanding(std::size_t index, const nodes2d::WorldState2D& world) const {
    return {.layer = entries[index].settings.layer + world.layer, .depth = world.depth, .y = world.transform.getTranslation().y + world.sortOffset};
}

// The pose lies in the space of its node, so it draws through the world transform and the tint of the node.
void SkeletonComponent2D::Pool::draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    const Entry& entry = entries[index];
    const animation2d::Pose2D* pose = animation2d::Animator2D::findPose(entry.node);
    if (pose == nullptr) {
        return;
    }

    const DrawOrder2D order{.layer = entry.settings.layer + world.layer, .depth = world.depth, .sortOffset = world.sortOffset};
    renderer.pushTransform(world.transform);
    renderer.pushTint(entry.settings.color * world.color);
    skeletons.draw(renderer, *pose, order);
    renderer.popTint();
    renderer.popTransform();
}

} // namespace haylen::graphics2d
