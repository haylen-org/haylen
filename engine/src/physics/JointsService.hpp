#pragma once

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <vector>

#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/BodiesService.hpp"
#include "physics/WorldCalls.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics {

// What the providers of the joints of both dimensions do alike: they add joints under the owners of plugins, tell what a joint of a world and a handle is and hand it to scripts as an object. The types of the dimension are those of `WorldsService`. The provider of the dimension reads the options of a joint, finds the joints of a body and answers the numbers, the motors and the springs, which only its joints have.
template <typename Types> class JointsService : public Types::JointsProvider {
  public:
    using Client = typename Types::JointsClient;
    using World = typename Types::World;
    using Body = typename Types::Body;
    using Joint = typename Types::Joint;
    using Convert = typename Types::Convert;
    using SimulationClient = typename Types::SimulationClient;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Forgets the joints, which go with their worlds, once the plugin stops.
    void stop() noexcept {
        std::ranges::for_each(owned, [](Owned& known) { known.ending.disconnect(); });
        owned.clear();
        handed.reset();
        engine = nullptr;
    }

    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const typename Client::Options& options) override {
        const std::shared_ptr<World> holder = worlds.require(world);
        const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
        const auto type = core::ContractEnums::convert<typename Joint::Type>(options.type, "type of a joint");
        const Body first = bodies.require(world, options.first);
        const std::optional<Body> second = options.second != 0 ? std::optional<Body>(bodies.require(world, options.second)) : std::nullopt;
        const Joint added = WorldCalls::run([&] { return holder->addJoint(type, first, second, toOptions(*holder, options)); });
        if (owner != 0) {
            keep(added, lifetime);
        }

        return added.getId();
    }

    void remove(HaylenHandle world, HaylenHandle joint) override {
        change(world, joint, [](Joint& removed) { removed.destroy(); });
    }

    [[nodiscard]] typename SimulationClient::JointType getType(HaylenHandle world, HaylenHandle joint) override {
        return Convert::template toEnum<typename SimulationClient::JointType>(require(world, joint).getType());
    }

    [[nodiscard]] typename SimulationClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) override {
        const Joint asked = require(world, joint);
        const std::optional<Body> second = asked.getSecond();
        return {.first = asked.getFirst().getId(), .second = second ? second->getId() : 0};
    }

    [[nodiscard]] typename SimulationClient::Load getLoad(HaylenHandle world, HaylenHandle joint) override {
        return Convert::toContract(require(world, joint).getLoad());
    }

    [[nodiscard]] typename Client::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) override {
        return read(world, joint, [](const Joint& asked) { return typename Client::BreakLimits{.force = asked.getBreakForce().value_or(0.0F), .torque = asked.getBreakTorque().value_or(0.0F)}; });
    }

    void setBreakLimits(HaylenHandle world, HaylenHandle joint, const typename Client::BreakLimits& limits) override {
        // clang-format off
        change(world, joint, [&limits](Joint& changed) {
            changed.setBreakForce(toLimit(limits.force));
            changed.setBreakTorque(toLimit(limits.torque));
        });
        // clang-format on
    }

    void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) override {
        change(world, joint, [lower, upper](Joint& changed) { changed.setLimits(lower, upper); });
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) override {
        handed = require(world, joint);
        return {.type = engine->getTypes().template get<Joint>().getId(), .pointer = &*handed};
    }

    [[nodiscard]] typename Client::JointOfWorld fromInstance(HaylenInstance instance) override {
        if (instance.pointer == nullptr || instance.type != engine->getTypes().template get<Joint>().getId()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no \"Joint{}\".", Types::kDimension));
        }

        const Joint& given = *static_cast<const Joint*>(instance.pointer);
        const HaylenHandle world = given.isValid() ? worlds.getHandle(given.getWorld()) : 0;
        if (world == 0) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} joint was destroyed.", Types::kDimension));
        }

        return {.world = world, .joint = given.getId()};
    }

  protected:
    JointsService(WorldsService<Types>& made, BodiesService<Types>& held) noexcept : worlds(made), bodies(held) {}
    JointsService(const JointsService&) = delete;
    JointsService& operator=(const JointsService&) = delete;

    // Returns the options of the engine for a joint of the world. Throws `std::invalid_argument` for a value that no joint takes, and `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for a value of an enum that the engine does not know.
    [[nodiscard]] virtual typename Joint::Options toOptions(World& world, const typename Client::Options& options) const = 0;

    // Returns a joint that lives. Throws as `WorldsService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for a joint that is gone.
    [[nodiscard]] Joint require(HaylenHandle world, HaylenHandle joint) const {
        Joint found = Types::toJoint(*worlds.require(world), joint);
        if (!found.isValid()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} physics world {} holds no joint {}. It was removed, it broke, a body of it is gone, or it belongs to another world.", Types::kDimension, world, joint));
        }

        return found;
    }

    [[nodiscard]] Body requireBody(HaylenHandle world, HaylenHandle body) const {
        return bodies.require(world, body);
    }

    template <typename Change> void change(HaylenHandle world, HaylenHandle joint, Change apply) const {
        Joint found = require(world, joint);
        WorldCalls::run([&] { apply(found); });
    }

    template <typename Read> [[nodiscard]] auto read(HaylenHandle world, HaylenHandle joint, Read ask) const {
        const Joint asked = require(world, joint);
        return WorldCalls::run([&] { return ask(asked); });
    }

    // The break limit of the engine, where the 0 of the contract is no limit.
    [[nodiscard]] static std::optional<float> toLimit(float value) noexcept {
        return value != 0.0F ? std::optional(value) : std::nullopt;
    }

  private:
    struct Owned {
        Joint joint;
        core::Connection ending;
    };

    // The fewest joints of owners that make the service look for those that are gone.
    static constexpr std::size_t kMinRoom = 64;

    // Removes the joint when its owner ends. A joint that went first leaves its end action behind, so the list drops those of the joints that are gone each time it grew to twice the ones that lived.
    void keep(const Joint& added, const core::Lifetime& lifetime) {
        if (owned.size() >= room) {
            // clang-format off
            std::erase_if(owned, [](Owned& known) {
                if (known.joint.isValid()) {
                    return false;
                }

                known.ending.disconnect();
                return true;
            });
            // clang-format on
            room = std::max(kMinRoom, owned.size() * 2);
        }

        owned.push_back({.joint = added, .ending = lifetime.onEnd([joint = added]() mutable { joint.destroy(); })});
    }

    WorldsService<Types>& worlds;
    BodiesService<Types>& bodies;
    core::Engine* engine = nullptr;
    std::vector<Owned> owned;
    std::size_t room = kMinRoom;

    // The joint that `getInstance` handed out last, which its object reads until the next one.
    std::optional<Joint> handed;
};

} // namespace haylen::physics
