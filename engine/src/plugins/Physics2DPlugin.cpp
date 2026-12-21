#include "haylen/plugins/Physics2DPlugin.hpp"

#include <memory>
#include <string>

#include "haylen/2d/physics/World.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/debug/DebugDraw.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::plugins {

void Physics2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics2d");
    definition.setName("2D physics");
    definition.provide(*this);
    definition.hook<&Physics2DPlugin::requestFrames>(core::Stages::kPlatform);
}

void Physics2DPlugin::start(core::Engine& engine) {
    drawer = engine.getService<debug::DebugPlugin>().addDrawer(std::string(kDrawing), [this](debug::DebugDraw& target) { draw(target); });
}

void Physics2DPlugin::stop(core::Engine&) {
    drawer.disconnect();
    worlds.clear();
}

Physics2DPlugin::TrackedWorld::TrackedWorld(const std::shared_ptr<physics2d::World>& tracked) : world(tracked) {}

void Physics2DPlugin::TrackedWorld::disconnect() {
    connected = false;
}

bool Physics2DPlugin::TrackedWorld::isConnected() const noexcept {
    const std::shared_ptr<physics2d::World> live = world.lock();
    return connected && live != nullptr && !live->isDestroyed();
}

void Physics2DPlugin::TrackedWorld::setBlocked(bool value) {
    blocked = value;
}

bool Physics2DPlugin::TrackedWorld::isBlocked() const noexcept {
    return blocked;
}

std::shared_ptr<physics2d::World> Physics2DPlugin::TrackedWorld::lock() const {
    return isConnected() && !blocked ? world.lock() : nullptr;
}

std::shared_ptr<Physics2DPlugin::TrackedWorld> Physics2DPlugin::track(const std::shared_ptr<physics2d::World>& world) {
    std::erase_if(worlds, [](const std::shared_ptr<TrackedWorld>& known) { return !known->isConnected(); });
    return worlds.emplace_back(std::make_shared<TrackedWorld>(world));
}

void Physics2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Physics2DPlugin::isMoving() const {
    for (const std::shared_ptr<TrackedWorld>& known : worlds) {
        if (const std::shared_ptr<physics2d::World> world = known->lock(); world && world->getAwakeBodyCount() > 0) {
            return true;
        }
    }

    return false;
}

void Physics2DPlugin::draw(debug::DebugDraw& target) {
    if (target.getDestination() == debug::DebugDraw::Destination::Screen) {
        return;
    }

    for (const std::shared_ptr<TrackedWorld>& known : worlds) {
        if (const std::shared_ptr<physics2d::World> world = known->lock()) {
            world->debugDraw(target);
        }
    }
}

} // namespace haylen::plugins
