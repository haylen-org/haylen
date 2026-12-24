#pragma once

#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "3d/procedural/MeshInputs3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

class Particles3DPlugin;

// What the providers of the cloths and the fluids of plugins do alike: they keep each one under a handle until it is released or its owner ends, move it, hand it obstacles, a solid and a gravity, and hand out its mesh and its places. The types are the `Provider`, the `Simulation` with its `Obstacle`, the `ContractObstacle` that `toObstacle` converts, and the `kName` that the sentences call it by.
template <typename Types> class SimulationsService3D : public Types::Provider {
  public:
    using Simulation = typename Types::Simulation;

    explicit SimulationsService3D(Particles3DPlugin& owner) noexcept : plugin(owner) {}

    // Registers the type of the objects and takes the engine and the meshes of plugins, once the plugin starts.
    void start(core::Engine& owner, HaylenObject meshesObject) {
        engine = &owner;
        meshes = graphics3d::Meshes3DClient(meshesObject);
        type = owner.getTypes().template add<Simulation>().getId();
    }

    void stop() {
        simulations.clear();
    }

    void update(HaylenHandle simulation, float deltaSeconds) override {
        Simulation& moved = get(simulation);
        graphics::DeviceCalls::run([&] { moved.update(deltaSeconds); });
    }

    void setObstacles(HaylenHandle simulation, std::span<const typename Types::ContractObstacle> obstacles) override {
        Simulation& changed = get(simulation);
        placed.clear();
        for (const typename Types::ContractObstacle& obstacle : obstacles) {
            placed.push_back(Types::toObstacle(obstacle));
        }

        core::ContractError::asInvalidResult([&] { changed.setObstacles(placed); });
    }

    void setCollisionField(HaylenHandle simulation, const procedural3d::Generators3DClient::Field& field, math::Vec3 position) override {
        Simulation& changed = get(simulation);
        // clang-format off
        core::ContractError::asInvalidResult([&] {
            changed.setCollisionField({.field = std::make_shared<const procedural3d::DistanceField3D>(procedural3d::MeshInputs3D::toField(field).build()), .position = position});
        });
        // clang-format on
    }

    void clearCollisionField(HaylenHandle simulation) override {
        get(simulation).setCollisionField({});
    }

    void setGravity(HaylenHandle simulation, math::Vec3 gravity) override {
        Simulation& changed = get(simulation);
        core::ContractError::asInvalidResult([&] { changed.setGravity(gravity); });
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle simulation, HaylenOwner owner) override {
        graphics3d::Mesh3D mesh = get(simulation).getMesh();
        return meshes.fromInstance({.type = engine->getTypes().get<graphics3d::Mesh3D>().getId(), .pointer = &mesh}, owner);
    }

    [[nodiscard]] std::uint32_t readPositions(HaylenHandle simulation, varn_dataview* positions) override {
        const Simulation& read = get(simulation);
        const std::span<float> values = core::ContractViews::getFloats(positions, std::format("The places of a {}", Types::kName));
        return static_cast<std::uint32_t>(graphics::DeviceCalls::run([&] { return read.readPositions(values); }));
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle simulation) override {
        return {.type = type, .pointer = &get(simulation)};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        if (instance.pointer == nullptr || instance.type != type) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no {}. Hand over an object of the registered type \"{}\".", Types::kName, engine->getTypes().at(type).getName()));
        }

        return add(static_cast<Simulation*>(instance.pointer)->shared_from_this(), owner);
    }

    void release(HaylenHandle simulation) override {
        simulations.remove(simulation, std::format("The {} {}", Types::kName, simulation));
    }

  protected:
    // Returns what a handle names, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a handle that was released or whose owner ended.
    [[nodiscard]] Simulation& get(HaylenHandle simulation) const {
        const std::shared_ptr<Simulation>* const found = simulations.find(simulation);
        if (found == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} {} was released or its owner ended.", Types::kName, simulation));
        }

        return **found;
    }

    [[nodiscard]] HaylenHandle add(std::shared_ptr<Simulation> simulation, HaylenOwner owner) {
        return simulations.add(std::move(simulation), engine->getKernel().getLifetimes().toLifetime(owner));
    }

    Particles3DPlugin& plugin;
    graphics3d::Meshes3DClient meshes{};

  private:
    core::Engine* engine = nullptr;
    std::uint32_t type = 0;
    core::OwnedEntries<std::shared_ptr<Simulation>> simulations{[](const std::shared_ptr<Simulation>&) {}};

    // The obstacles of a call, whose memory the next call takes again.
    std::vector<typename Simulation::Obstacle> placed;
};

} // namespace haylen::particles3d
