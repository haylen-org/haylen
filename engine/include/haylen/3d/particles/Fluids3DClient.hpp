// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `b86f1b4e0077ba432b599e09fcad4d8546e7f5557647846504d05615736d5a89`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/particles/SimulationMode3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The client of the service `haylen.particles3d.Fluids3D`, which calls the table of its provider. The liquids of plugins, such as water, lava and mud: particles that push each other in a box and flow around its walls, a solid and moving balls, under one surface that is a mesh. A liquid is for the eyes alone and pushes nothing. A plugin makes one, fills a part of its box, updates it once in each frame, such as in a hook of `haylen.stage.update`, and places its mesh in a render world with any material. Every place is in meters in the space of the mesh, so an instance of the mesh places, turns and scales the liquid in the world. When another GPU device replaces a lost one, a liquid that moved there goes on empty.
class Fluids3DClient final {
  public:
    // How the particles of a liquid push each other.
    enum class Method : std::uint32_t {
        Sph,
        Mpm,
    };

    // How `create` makes a liquid. The numbers of water come from `getDefaults`.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_FLUIDS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Fluids3D.Options";

        haylen::math::Box3D box{};
        float radius{};
        Fluids3DClient::Method method{};
        SimulationMode3D simulation{};
        std::uint32_t iterations{};
        float viscosity{};
        float friction{};
        float restitution{};
        haylen::math::Vec3 gravity{};
        float maxSpeed{};
        std::uint32_t maxParticles{};
        std::uint32_t maxTriangles{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DFluids3DOptions toC(const Options& value) noexcept {
            HaylenParticles3DFluids3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.box = haylen::core::ContractValues::toC(value.box);
            result.radius = value.radius;
            result.method = static_cast<std::uint32_t>(value.method);
            result.simulation = static_cast<std::uint32_t>(value.simulation);
            result.iterations = value.iterations;
            result.viscosity = value.viscosity;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.maxSpeed = value.maxSpeed;
            result.maxParticles = value.maxParticles;
            result.maxTriangles = value.maxTriangles;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenParticles3DFluids3DOptions& value) noexcept {
            Options result;
            result.box = haylen::core::ContractValues::fromC(value.box);
            result.radius = value.radius;
            result.method = static_cast<Fluids3DClient::Method>(value.method);
            result.simulation = static_cast<SimulationMode3D>(value.simulation);
            result.iterations = value.iterations;
            result.viscosity = value.viscosity;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.maxSpeed = value.maxSpeed;
            result.maxParticles = value.maxParticles;
            result.maxTriangles = value.maxTriangles;
            result.next = value.header.next;
            return result;
        }
    };

    // A ball that a liquid flows around. A plugin that puts a body of 3D physics in the liquid reads its place and its speed from `haylen.physics3d.Bodies3D`.
    struct Obstacle {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_FLUIDS3D_OBSTACLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Fluids3D.Obstacle";

        haylen::math::Vec3 position{};
        float radius{};
        haylen::math::Vec3 velocity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DFluids3DObstacle toC(const Obstacle& value) noexcept {
            HaylenParticles3DFluids3DObstacle result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.radius = value.radius;
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            return result;
        }
        [[nodiscard]] static Obstacle fromC(const HaylenParticles3DFluids3DObstacle& value) noexcept {
            Obstacle result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.radius = value.radius;
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.next = value.header.next;
            return result;
        }
    };

    // What a liquid is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_FLUIDS3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Fluids3D.Description";

        std::uint32_t count{};
        std::uint32_t maxParticles{};
        float radius{};
        Fluids3DClient::Method method{};
        haylen::math::Vec3 gravity{};
        float viscosity{};
        SimulationMode3D simulation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DFluids3DDescription toC(const Description& value) noexcept {
            HaylenParticles3DFluids3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.count = value.count;
            result.maxParticles = value.maxParticles;
            result.radius = value.radius;
            result.method = static_cast<std::uint32_t>(value.method);
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.viscosity = value.viscosity;
            result.simulation = static_cast<std::uint32_t>(value.simulation);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenParticles3DFluids3DDescription& value) noexcept {
            Description result;
            result.count = value.count;
            result.maxParticles = value.maxParticles;
            result.radius = value.radius;
            result.method = static_cast<Fluids3DClient::Method>(value.method);
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.viscosity = value.viscosity;
            result.simulation = static_cast<SimulationMode3D>(value.simulation);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.particles3d.Fluids3D";

    Fluids3DClient() = default;
    explicit Fluids3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles3DFluids3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Fluids3DClient::Options getDefaults() const noexcept {
        HaylenParticles3DFluids3DOptions result{};
        table->getDefaults(self, &result);
        return Fluids3DClient::Options::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Fluids3DClient::Options& options) const {
        const HaylenParticles3DFluids3DOptions optionsValue = Fluids3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] Fluids3DClient::Description describe(HaylenHandle fluid) const {
        HaylenParticles3DFluids3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, fluid, &result, failure.getError());
        failure.check(code, kName, "describe");
        return Fluids3DClient::Description::fromC(result);
    }

    void update(HaylenHandle fluid, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, fluid, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] bool spawn(HaylenHandle fluid, haylen::math::Vec3 position, haylen::math::Vec3 velocity) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->spawn(self, fluid, haylen::core::ContractValues::toC(position), haylen::core::ContractValues::toC(velocity), &result, failure.getError());
        failure.check(code, kName, "spawn");
        return result;
    }

    [[nodiscard]] std::uint32_t fill(HaylenHandle fluid, haylen::math::Box3D area, haylen::math::Vec3 velocity) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fill(self, fluid, haylen::core::ContractValues::toC(area), haylen::core::ContractValues::toC(velocity), &result, failure.getError());
        failure.check(code, kName, "fill");
        return result;
    }

    void clear(HaylenHandle fluid) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, fluid, failure.getError());
        failure.check(code, kName, "clear");
    }

    void setObstacles(HaylenHandle fluid, std::span<const HaylenParticles3DFluids3DObstacle> obstacles) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setObstacles(self, fluid, obstacles.data(), obstacles.size(), failure.getError());
        failure.check(code, kName, "setObstacles");
    }

    void setCollisionField(HaylenHandle fluid, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position) const {
        const HaylenProcedural3DGenerators3DField fieldValue = haylen::procedural3d::Generators3DClient::Field::toC(field);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCollisionField(self, fluid, &fieldValue, haylen::core::ContractValues::toC(position), failure.getError());
        failure.check(code, kName, "setCollisionField");
    }

    void clearCollisionField(HaylenHandle fluid) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearCollisionField(self, fluid, failure.getError());
        failure.check(code, kName, "clearCollisionField");
    }

    void setGravity(HaylenHandle fluid, haylen::math::Vec3 gravity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setGravity(self, fluid, haylen::core::ContractValues::toC(gravity), failure.getError());
        failure.check(code, kName, "setGravity");
    }

    void setViscosity(HaylenHandle fluid, float viscosity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setViscosity(self, fluid, viscosity, failure.getError());
        failure.check(code, kName, "setViscosity");
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle fluid, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMesh(self, fluid, owner, &result, failure.getError());
        failure.check(code, kName, "getMesh");
        return result;
    }

    [[nodiscard]] std::uint32_t readPositions(HaylenHandle fluid, varn_dataview* positions) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPositions(self, fluid, positions, &result, failure.getError());
        failure.check(code, kName, "readPositions");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle fluid) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, fluid, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle fluid) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, fluid, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenParticles3DFluids3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::Fluids3DClient::Method> : EnumTable<haylen::particles3d::Fluids3DClient::Method> {
    static constexpr std::array<Entry, 2> kNames{{{"sph", Value::Sph}, {"mpm", Value::Mpm}}};
};

} // namespace haylen::core
