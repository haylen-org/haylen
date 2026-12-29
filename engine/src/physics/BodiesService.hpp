#pragma once

#include <cstdint>
#include <format>
#include <optional>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/WorldCalls.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics {

// What the providers of the bodies of both dimensions do alike: they read, move and push the bodies that plugins name by their world and their handle, and hand them to scripts as objects. The types of the dimension are those of `WorldsService`. The provider of the dimension finds the body of a node and the node of a body. A provider of another part of the worlds, such as their joints, is a template of its own beside this one over the same types, which names its worlds through `WorldsService::require` and its bodies through `require`.
template <typename Types> class BodiesService : public Types::BodiesProvider {
  public:
    using Client = typename Types::BodiesClient;
    using World = typename Types::World;
    using Body = typename Types::Body;
    using Vector = typename Types::Vector;
    using Turn = typename Types::Turn;
    using Place = typename Types::Place;
    using PushOptions = typename Client::PushOptions;

    // Takes the engine, whose trees hold the nodes of the bodies, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void stop() noexcept {
        handed.reset();
        engine = nullptr;
    }

    // Returns a body that lives. Throws as `WorldsService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for a body that was destroyed.
    [[nodiscard]] Body require(HaylenHandle world, HaylenHandle body) const {
        Body found = Types::toBody(*worlds.require(world), body);
        if (!found.isValid()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} physics world {} holds no body {}. It was destroyed, or it belongs to another world.", Types::kDimension, world, body));
        }

        return found;
    }

    [[nodiscard]] typename Client::BodyOfNode findOfNode(std::uint64_t tree, std::uint64_t node) override {
        const std::optional<Body> built = findBody(tree, node);
        return built ? typename Client::BodyOfNode{.world = worlds.getHandle(built->getWorld()), .body = built->getId()} : typename Client::BodyOfNode{};
    }

    [[nodiscard]] typename Client::NodeOfBody findNode(HaylenHandle world, HaylenHandle body) override {
        const auto node = getNodeOf(require(world, body));
        return node.isValid() ? typename Client::NodeOfBody{.tree = node.getTree().getKey(), .node = node.getKey()} : typename Client::NodeOfBody{};
    }

    [[nodiscard]] Place getTransform(HaylenHandle world, HaylenHandle body) override {
        return Types::getPlace(require(world, body));
    }

    void setTransform(HaylenHandle world, HaylenHandle body, const Place& transform) override {
        change(world, body, [&transform](Body& moved) { Types::setPlace(moved, transform); });
    }

    void moveTo(HaylenHandle world, HaylenHandle body, const Place& transform, float seconds) override {
        change(world, body, [&transform, seconds](Body& moved) { Types::moveTo(moved, transform, seconds); });
    }

    [[nodiscard]] Vector getLinearVelocity(HaylenHandle world, HaylenHandle body) override {
        return require(world, body).getLinearVelocity();
    }

    void setLinearVelocity(HaylenHandle world, HaylenHandle body, Vector velocity) override {
        change(world, body, [velocity](Body& moved) { moved.setLinearVelocity(velocity); });
    }

    [[nodiscard]] Turn getAngularVelocity(HaylenHandle world, HaylenHandle body) override {
        return require(world, body).getAngularVelocity();
    }

    void setAngularVelocity(HaylenHandle world, HaylenHandle body, Turn velocity) override {
        change(world, body, [velocity](Body& moved) { moved.setAngularVelocity(velocity); });
    }

    [[nodiscard]] Vector getVelocityAt(HaylenHandle world, HaylenHandle body, Vector point) override {
        const Body asked = require(world, body);
        return WorldCalls::run([&] { return asked.getVelocityAt(point); });
    }

    [[nodiscard]] typename Client::Mass getMass(HaylenHandle world, HaylenHandle body) override {
        const Body asked = require(world, body);
        return WorldCalls::run([&] { return typename Client::Mass{.mass = asked.getMass(), .center = asked.getWorldCenter(), .inertia = asked.getInertia()}; });
    }

    void applyForce(HaylenHandle world, HaylenHandle body, Vector force, const PushOptions& options) override {
        change(world, body, [&](Body& pushed) { pushed.applyForce(force, getPoint(options), {.wake = !options.keepsAsleep}); });
    }

    void applyImpulse(HaylenHandle world, HaylenHandle body, Vector impulse, const PushOptions& options) override {
        change(world, body, [&](Body& pushed) { pushed.applyImpulse(impulse, getPoint(options)); });
    }

    void applyTorque(HaylenHandle world, HaylenHandle body, Turn torque, const PushOptions& options) override {
        change(world, body, [&](Body& turned) { turned.applyTorque(torque, {.wake = !options.keepsAsleep}); });
    }

    void applyAngularImpulse(HaylenHandle world, HaylenHandle body, Turn impulse) override {
        change(world, body, [impulse](Body& turned) { turned.applyAngularImpulse(impulse); });
    }

    [[nodiscard]] bool isAwake(HaylenHandle world, HaylenHandle body) override {
        return require(world, body).isAwake();
    }

    void wake(HaylenHandle world, HaylenHandle body) override {
        change(world, body, [](Body& woken) { woken.setAwake(true); });
    }

    void sleep(HaylenHandle world, HaylenHandle body) override {
        change(world, body, [](Body& resting) { resting.setAwake(false); });
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle body) override {
        handed = require(world, body);
        return {.type = engine->getTypes().template get<Body>().getId(), .pointer = &*handed};
    }

    [[nodiscard]] typename Client::BodyOfNode fromInstance(HaylenInstance instance) override {
        if (instance.pointer == nullptr || instance.type != engine->getTypes().template get<Body>().getId()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no \"Body{}\".", Types::kDimension));
        }

        const Body& given = *static_cast<const Body*>(instance.pointer);
        const HaylenHandle world = given.isValid() ? worlds.getHandle(given.getWorld()) : 0;
        if (world == 0) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} body was destroyed.", Types::kDimension));
        }

        return {.world = world, .body = given.getId()};
    }

  protected:
    explicit BodiesService(WorldsService<Types>& made) noexcept : worlds(made) {}
    BodiesService(const BodiesService&) = delete;
    BodiesService& operator=(const BodiesService&) = delete;

    // Returns the body that the component of a node built, or nothing while it waits. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a tree of another dimension and a node without the component, and with `HAYLEN_RESULT_STALE` for one that is gone.
    [[nodiscard]] virtual std::optional<Body> findBody(std::uint64_t tree, std::uint64_t node) const = 0;

    // Returns the node whose component built the body, or no node.
    [[nodiscard]] virtual typename Types::Node getNodeOf(const Body& body) const = 0;

    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }

  private:
    template <typename Change> void change(HaylenHandle world, HaylenHandle body, Change apply) const {
        Body found = require(world, body);
        WorldCalls::run([&] { apply(found); });
    }

    [[nodiscard]] static std::optional<Vector> getPoint(const PushOptions& options) noexcept {
        return options.hasPoint ? std::optional<Vector>(options.point) : std::nullopt;
    }

    WorldsService<Types>& worlds;
    core::Engine* engine = nullptr;

    // The body that `getInstance` handed out last, which its object reads until the next one.
    std::optional<Body> handed;
};

} // namespace haylen::physics
