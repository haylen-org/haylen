#include "3d/graphics/TimeOfDayComponent3D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics3d {

TimeOfDayComponent3D::TimeOfDayComponent3D(core::TypeRegistry& types, std::shared_ptr<const LightComponent3D> lightType) : ComponentType(types.add<Settings>()), lights(std::move(lightType)) {}

void TimeOfDayComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Time = lighting3d::TimeOfDay3D::Options;
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("TimeOfDayComponent3D");
    type.defaults();
    type.nested<&Settings::time, &Time::hour>("hour", {.flags = animated, .unit = "hours"});
    type.nested<&Settings::time, &Time::day>("day", {.flags = animated, .unit = "days"});
    type.nested<&Settings::time, &Time::latitude>("latitude", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::time, &Time::north>("north", {.flags = animated, .unit = "radians"});
    type.nested<&Settings::time, &Time::moonAge>("moonAge", {.flags = animated, .unit = "days"});
    type.field<&Settings::dayLength>("dayLength", {.flags = animated, .unit = "seconds"});
}

std::unique_ptr<nodes::ComponentPool> TimeOfDayComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void TimeOfDayComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
}

void TimeOfDayComponent3D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void TimeOfDayComponent3D::Pool::apply(std::size_t index) {
    const Settings& settings = entries[index].settings;
    static_cast<void>(lighting3d::TimeOfDay3D(settings.time));
    if (!std::isfinite(settings.dayLength) || settings.dayLength < 0.0F) {
        throw std::invalid_argument("The length of the day of a time of day takes a number of seconds from 0, which stands still.");
    }
}

void TimeOfDayComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (batch.active[index] != 0) {
            advance(entries[index], batch.deltaSeconds);
            place(entries[index]);
        }
    }
}

bool TimeOfDayComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (active[index] != 0 && entries[index].settings.dayLength > 0.0F) {
            return true;
        }
    }

    return false;
}

void TimeOfDayComponent3D::Pool::advance(Entry& entry, float seconds) {
    lighting3d::TimeOfDay3D::Options& time = entry.settings.time;
    if (entry.settings.dayLength == 0.0F || seconds == 0.0F) {
        return;
    }

    // An hour that the app set takes the place of the one that the day reached.
    if (static_cast<float>(entry.hour) != time.hour) {
        entry.hour = time.hour;
    }

    const double reached = entry.hour + 24.0 * static_cast<double>(seconds) / static_cast<double>(entry.settings.dayLength);
    const double days = std::floor(reached / 24.0);
    entry.hour = reached - days * 24.0;
    time.hour = static_cast<float>(entry.hour);
    if (days != 0.0) {
        time.day += static_cast<float>(days);
        time.moonAge = static_cast<float>(std::fmod(static_cast<double>(time.moonAge) + days, lighting3d::TimeOfDay3D::kMoonCycle));
    }
}

void TimeOfDayComponent3D::Pool::place(Entry& entry) const {
    using SkyBody = lighting3d::Light3D::SkyBody;
    const lighting3d::TimeOfDay3D time(entry.settings.time);
    const math::Quat stars = time.getStarRotation();
    turn(entry.node, stars);

    // Neither the sun nor the moon ever stands near the pole of the stars, so the pole is an up direction that no light runs along, as the sun of the equator runs along the up axis of the world.
    const math::Vec3 pole = stars.rotate(math::Vec3::up());
    const bool hasSun = turnLights(entry.node, SkyBody::Sun, math::Quat::lookRotation(time.getSunDirection(), pole));
    const bool hasMoon = turnLights(entry.node, SkyBody::Moon, math::Quat::lookRotation(time.getMoonDirection(), pole));
    const bool lit = hasSun || hasMoon;
    if (!lit && !entry.warned) {
        core::Log::warning("The \"timeOfDay3d\" of \"{}\" turns no light. Set the \"skyBody\" of the \"light3d\" of the sun to \"sun\" and of the moon to \"moon\".", entry.node.getPath());
    }

    entry.warned = !lit;
}

bool TimeOfDayComponent3D::Pool::turnLights(const nodes3d::Node3D& from, lighting3d::Light3D::SkyBody body, const math::Quat& rotation) const {
    const auto* pool = static_cast<const LightComponent3D::Pool*>(from.getTree().getComponents().findComponents(lights));
    if (pool == nullptr) {
        return false;
    }

    bool found = false;
    for (std::size_t index = 0; index < pool->size(); ++index) {
        const LightComponent3D::Entry& entry = pool->at(index);
        const lighting3d::Light3D& light = entry.settings.light;
        if (light.type == lighting3d::Light3D::Type::Directional && light.skyBody == body) {
            turn(entry.node, rotation);
            found = true;
        }
    }

    return found;
}

void TimeOfDayComponent3D::Pool::turn(nodes3d::Node3D node, const math::Quat& rotation) {
    if (!math::Quat::approximately(node.getWorldRotation(), rotation)) {
        node.setWorldRotation(rotation);
    }
}

} // namespace haylen::graphics3d
