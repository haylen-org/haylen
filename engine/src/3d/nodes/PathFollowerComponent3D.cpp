#include "3d/nodes/PathFollowerComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::nodes3d {

PathFollowerComponent3D::PathFollowerComponent3D(core::TypeRegistry& types, std::shared_ptr<const PathComponent3D> pathType) : ComponentType(types.add<Settings>()), paths(std::move(pathType)), notices(std::make_unique<std::vector<Notice>>()) {}

void PathFollowerComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("PathFollowerComponent3D");
    type.defaults();
    type.field<&Settings::path>("path", {.flags = saved});
    type.field<&Settings::distance>("distance", {.flags = animated, .unit = "meters"});
    type.field<&Settings::speed>("speed", {.flags = animated, .unit = "meters per second"});
    type.field<&Settings::loop>("loop", {.flags = saved});
    type.field<&Settings::returning>("returning", {.flags = saved});
    type.field<&Settings::turning>("turning", {.flags = saved});
    type.field<&Settings::facesTravel>("facesTravel", {.flags = saved});
    type.field<&Settings::offsetPosition>("offsetPosition", {.flags = animated, .unit = "meters"});
    type.field<&Settings::fixedStep>("fixedStep", {.flags = saved});
}

std::shared_ptr<PathFollowerComponent3D::Follower> PathFollowerComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
}

core::Connection PathFollowerComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const PathFollower3D follower(component);
    const PathFollower3D::Event kind = nodes::ComponentEvents::read<PathFollower3D::Event>(*this, event);
    // clang-format off
    auto typed = [slot = std::move(slot)](const PathFollower3D::Passage& passage) {
        slot(core::Variant::fromMap({{"distance", core::Variant::of(passage.distance)}, {"passes", core::Variant::of(passage.passes)}}));
    };
    // clang-format on
    auto typedOptions = nodes::ComponentEvents::convert<const PathFollower3D::Passage&>(std::move(options));
    return kind == PathFollower3D::Event::Complete ? follower.onComplete(std::move(typed), std::move(typedOptions)) : follower.onLoop(std::move(typed), std::move(typedOptions));
}

std::unique_ptr<nodes::ComponentPool> PathFollowerComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void PathFollowerComponent3D::finishPhase(nodes::Phase, float) const {
    core::FailureList failures;
    for (const Notice& notice : *notices) {
        if (notice.follower->removed) {
            continue;
        }

        try {
            auto& signal = notice.passage.passes == 0 ? notice.follower->completed : notice.follower->looped;
            signal.emit(notice.passage);
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    notices->clear();
    failures.raise();
}

// A path that a text names keeps its node while that lives, and the nearest one above is looked for in every step, since the node may move under another parent. Another path tells again when it is missing.
nodes::Component PathFollowerComponent3D::findPath(Follower& follower) const {
    const std::string& path = follower.settings.path;
    follower.warned = follower.warned && follower.found == path;
    if (path.empty()) {
        follower.path = NodePlacer3D::findHolder(follower.node, *paths);
        follower.found.clear();
    } else if (!follower.path.isValid() || follower.found != path) {
        follower.path = NodePlacer3D::findNode(follower.node, path);
        follower.found = path;
    }

    return follower.path.isValid() ? follower.path.findComponent(paths) : nodes::Component{};
}

void PathFollowerComponent3D::move(const std::shared_ptr<Follower>& follower, float seconds) const {
    const nodes::Component component = findPath(*follower);
    const std::shared_ptr<const PathCurve3D> curve = component.isValid() ? PathComponent3D::findCurve(component) : nullptr;
    if (!curve) {
        if (!follower->warned) {
            const std::string& path = follower->settings.path;
            core::Log::warning("The path follower of \"{}\" finds no \"path3d\" with points {}, so it stays where it is.", follower->node.getPath(), path.empty() ? "above it" : "at the node \"" + path + "\"");
            follower->warned = true;
        }

        follower->moving = false;
        return;
    }

    follower->warned = false;
    travel(follower, curve->getLength(), seconds);
    place(*follower, *curve);
}

// The playhead of the clips moves the distance too, so a follower turns and starts over at the ends as a clip does. A distance past an end that the app set stands at that end, or goes on around a path that starts over.
void PathFollowerComponent3D::travel(const std::shared_ptr<Follower>& follower, float length, float seconds) const {
    Settings& settings = follower->settings;
    if (settings.distance < 0.0F || settings.distance > length) {
        const float around = std::fmod(settings.distance, length);
        settings.distance = settings.loop == animation::Loop::Loop ? around + (around < 0.0F ? length : 0.0F) : std::clamp(settings.distance, 0.0F, length);
    }

    const bool turns = settings.loop == animation::Loop::PingPong;
    animation::Playhead playhead;
    playhead.restore({.duration = length, .loop = settings.loop, .finished = settings.distance == (settings.speed > 0.0F ? length : 0.0F), .fresh = false, .phase = turns && settings.returning ? (2.0F * length) - settings.distance : settings.distance});
    const bool completed = playhead.move(settings.speed * seconds, {});
    settings.distance = playhead.getTime();
    settings.returning = turns && playhead.save().phase > length;
    follower->moving = settings.speed != 0.0F && (settings.loop != animation::Loop::Once || settings.distance != (settings.speed > 0.0F ? length : 0.0F));

    const int passes = static_cast<int>(std::min(std::fabs(playhead.getWraps()), 1e6));
    if (completed || passes > 0) {
        notices->push_back({.follower = follower, .passage = {.distance = settings.distance, .passes = passes}});
    }
}

void PathFollowerComponent3D::place(const Follower& follower, const PathCurve3D& curve) {
    const Settings& settings = follower.settings;
    const PathCurve3D::Place at = curve.getPlace(settings.distance);
    const math::Vec3 right = math::Vec3::cross(at.forward, at.up);
    const math::Vec3 position = at.position + right * settings.offsetPosition.x + at.up * settings.offsetPosition.y - at.forward * settings.offsetPosition.z;

    math::Vec3 forward = at.forward;
    math::Vec3 up = at.up;
    bool turned = settings.turning != PathFollower3D::Turning::None;
    if (settings.turning == PathFollower3D::Turning::Yaw || settings.turning == PathFollower3D::Turning::Direction) {
        const math::Vec3 flat{forward.x, 0.0F, forward.z};
        const bool upright = flat.getLength() > kFlatLength;
        turned = upright;
        forward = settings.turning == PathFollower3D::Turning::Yaw && upright ? flat : forward;
        up = math::Vec3::up();
    }

    if (settings.facesTravel && (settings.speed < 0.0F) != settings.returning) {
        forward = forward * -1.0F;
    }

    const math::Quat rotation = turned ? math::Quat::lookRotation(forward, up) : math::Quat::identity();
    NodePlacer3D::place(follower.node, follower.path, math::Mat4::compose(position, rotation, {1.0F, 1.0F, 1.0F}), {.position = true, .rotation = turned, .scale = false});
}

void PathFollowerComponent3D::Pool::add(const nodes::Node& node) {
    followers.push_back(std::make_shared<Follower>());
    followers.back()->node = Node3D::from(node);
}

void PathFollowerComponent3D::Pool::remove(std::size_t index) {
    followers[index]->removed = true;
    followers[index] = std::move(followers.back());
    followers.pop_back();
}

void PathFollowerComponent3D::Pool::apply(std::size_t index) {
    const Settings& settings = followers[index]->settings;
    if (!std::isfinite(settings.distance) || !std::isfinite(settings.speed)) {
        throw std::invalid_argument("The properties \"distance\" and \"speed\" of a path follower take finite numbers.");
    }

    NodePlacer3D::checkPosition("The path follower", settings.offsetPosition);
}

void PathFollowerComponent3D::Pool::run(nodes::Phase phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Follower& follower = *followers[index];
        if (follower.settings.fixedStep != (phase == nodes::Phase::FixedUpdate)) {
            continue;
        }

        follower.moving = false;
        if (batch.active[index] != 0) {
            pathFollowerType.move(followers[index], batch.deltaSeconds);
        }
    }
}

bool PathFollowerComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < followers.size(); ++index) {
        if (active[index] != 0 && followers[index]->moving) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::nodes3d
