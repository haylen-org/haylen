// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `385660ee51830f81f65daf358468e812943f25c2a8bc80e35e9a16581c947b01`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/particles/SimulationMode3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The client of the service `haylen.particles3d.Cloths3D`, which calls the table of its provider. The cloths of plugins, such as flags, curtains, capes and tablecloths: meshes whose vertices hold each other, which the wind and the gravity move, which hang from their pinned vertices and which lie on moving balls and capsules, a solid and the walls of a box. A cloth is for the eyes alone and pushes nothing, while a cloth that pushes bodies is a soft body of `haylen.physics3d`. A plugin makes one from a mesh, updates it once in each frame, such as in a hook of `haylen.stage.update`, and places its mesh in a render world. Every place is in meters in the space of the mesh, so an instance at the origin shows the cloth where it stands in the world. When another GPU device replaces a lost one, a cloth that moved there starts again from the shape of its mesh.
class Cloths3DClient final {
  public:
    // How `create` makes a cloth. The numbers of a common cloth come from `getDefaults`.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_CLOTHS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Cloths3D.Options";

        HaylenHandle mesh{};
        std::span<const uint32_t> pinned{};
        bool hasPinnedBox{};
        haylen::math::Box3D pinnedBox{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        SimulationMode3D simulation{};
        std::uint32_t substeps{};
        std::uint32_t iterations{};
        float stiffness{};
        float foldStiffness{};
        bool selfCollision{};
        float damping{};
        float drag{};
        haylen::math::Vec3 gravity{};
        haylen::math::Vec3 wind{};
        float gusts{};
        float gustLength{};
        float thickness{};
        float friction{};
        bool hasBox{};
        haylen::math::Box3D box{};
        bool motion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DCloths3DOptions toC(const Options& value) noexcept {
            HaylenParticles3DCloths3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mesh = value.mesh;
            result.pinned = value.pinned.data();
            result.pinnedCount = value.pinned.size();
            result.hasPinnedBox = value.hasPinnedBox;
            result.pinnedBox = haylen::core::ContractValues::toC(value.pinnedBox);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.simulation = static_cast<std::uint32_t>(value.simulation);
            result.substeps = value.substeps;
            result.iterations = value.iterations;
            result.stiffness = value.stiffness;
            result.foldStiffness = value.foldStiffness;
            result.selfCollision = value.selfCollision;
            result.damping = value.damping;
            result.drag = value.drag;
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.wind = haylen::core::ContractValues::toC(value.wind);
            result.gusts = value.gusts;
            result.gustLength = value.gustLength;
            result.thickness = value.thickness;
            result.friction = value.friction;
            result.hasBox = value.hasBox;
            result.box = haylen::core::ContractValues::toC(value.box);
            result.motion = value.motion;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenParticles3DCloths3DOptions& value) noexcept {
            Options result;
            result.mesh = value.mesh;
            result.pinned = value.pinnedCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.pinned, value.pinnedCount);
            result.hasPinnedBox = value.hasPinnedBox;
            result.pinnedBox = haylen::core::ContractValues::fromC(value.pinnedBox);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.simulation = static_cast<SimulationMode3D>(value.simulation);
            result.substeps = value.substeps;
            result.iterations = value.iterations;
            result.stiffness = value.stiffness;
            result.foldStiffness = value.foldStiffness;
            result.selfCollision = value.selfCollision;
            result.damping = value.damping;
            result.drag = value.drag;
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.wind = haylen::core::ContractValues::fromC(value.wind);
            result.gusts = value.gusts;
            result.gustLength = value.gustLength;
            result.thickness = value.thickness;
            result.friction = value.friction;
            result.hasBox = value.hasBox;
            result.box = haylen::core::ContractValues::fromC(value.box);
            result.motion = value.motion;
            result.next = value.header.next;
            return result;
        }
    };

    // A ball that a cloth lies on, or a capsule, such as an arm. A plugin that covers a body of 3D physics reads its place and its speed from `haylen.physics3d.Bodies3D`.
    struct Obstacle {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_CLOTHS3D_OBSTACLE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Cloths3D.Obstacle";

        haylen::math::Vec3 position{};
        bool isCapsule{};
        haylen::math::Vec3 tip{};
        float radius{};
        haylen::math::Vec3 velocity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DCloths3DObstacle toC(const Obstacle& value) noexcept {
            HaylenParticles3DCloths3DObstacle result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.isCapsule = value.isCapsule;
            result.tip = haylen::core::ContractValues::toC(value.tip);
            result.radius = value.radius;
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            return result;
        }
        [[nodiscard]] static Obstacle fromC(const HaylenParticles3DCloths3DObstacle& value) noexcept {
            Obstacle result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.isCapsule = value.isCapsule;
            result.tip = haylen::core::ContractValues::fromC(value.tip);
            result.radius = value.radius;
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.next = value.header.next;
            return result;
        }
    };

    // What a cloth is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_CLOTHS3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Cloths3D.Description";

        std::uint32_t vertexCount{};
        std::uint32_t pointCount{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        bool held{};
        haylen::math::Vec3 gravity{};
        haylen::math::Vec3 wind{};
        float gusts{};
        SimulationMode3D simulation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DCloths3DDescription toC(const Description& value) noexcept {
            HaylenParticles3DCloths3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vertexCount = value.vertexCount;
            result.pointCount = value.pointCount;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.held = value.held;
            result.gravity = haylen::core::ContractValues::toC(value.gravity);
            result.wind = haylen::core::ContractValues::toC(value.wind);
            result.gusts = value.gusts;
            result.simulation = static_cast<std::uint32_t>(value.simulation);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenParticles3DCloths3DDescription& value) noexcept {
            Description result;
            result.vertexCount = value.vertexCount;
            result.pointCount = value.pointCount;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.held = value.held;
            result.gravity = haylen::core::ContractValues::fromC(value.gravity);
            result.wind = haylen::core::ContractValues::fromC(value.wind);
            result.gusts = value.gusts;
            result.simulation = static_cast<SimulationMode3D>(value.simulation);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.particles3d.Cloths3D";

    Cloths3DClient() = default;
    explicit Cloths3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles3DCloths3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Cloths3DClient::Options getDefaults() const noexcept {
        HaylenParticles3DCloths3DOptions result{};
        table->getDefaults(self, &result);
        return Cloths3DClient::Options::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Cloths3DClient::Options& options) const {
        const HaylenParticles3DCloths3DOptions optionsValue = Cloths3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] Cloths3DClient::Description describe(HaylenHandle cloth) const {
        HaylenParticles3DCloths3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, cloth, &result, failure.getError());
        failure.check(code, kName, "describe");
        return Cloths3DClient::Description::fromC(result);
    }

    void update(HaylenHandle cloth, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, cloth, deltaSeconds, failure.getError());
        failure.check(code, kName, "update");
    }

    void setPose(HaylenHandle cloth, haylen::math::Vec3 position, haylen::math::Quat rotation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPose(self, cloth, haylen::core::ContractValues::toC(position), haylen::core::ContractValues::toC(rotation), failure.getError());
        failure.check(code, kName, "setPose");
    }

    void releasePins(HaylenHandle cloth) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->releasePins(self, cloth, failure.getError());
        failure.check(code, kName, "releasePins");
    }

    void restart(HaylenHandle cloth) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restart(self, cloth, failure.getError());
        failure.check(code, kName, "restart");
    }

    void setObstacles(HaylenHandle cloth, std::span<const HaylenParticles3DCloths3DObstacle> obstacles) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setObstacles(self, cloth, obstacles.data(), obstacles.size(), failure.getError());
        failure.check(code, kName, "setObstacles");
    }

    void setCollisionField(HaylenHandle cloth, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position) const {
        const HaylenProcedural3DGenerators3DField fieldValue = haylen::procedural3d::Generators3DClient::Field::toC(field);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCollisionField(self, cloth, &fieldValue, haylen::core::ContractValues::toC(position), failure.getError());
        failure.check(code, kName, "setCollisionField");
    }

    void clearCollisionField(HaylenHandle cloth) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clearCollisionField(self, cloth, failure.getError());
        failure.check(code, kName, "clearCollisionField");
    }

    void setGravity(HaylenHandle cloth, haylen::math::Vec3 gravity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setGravity(self, cloth, haylen::core::ContractValues::toC(gravity), failure.getError());
        failure.check(code, kName, "setGravity");
    }

    void setWind(HaylenHandle cloth, haylen::math::Vec3 wind) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setWind(self, cloth, haylen::core::ContractValues::toC(wind), failure.getError());
        failure.check(code, kName, "setWind");
    }

    void setGusts(HaylenHandle cloth, float gusts) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setGusts(self, cloth, gusts, failure.getError());
        failure.check(code, kName, "setGusts");
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle cloth, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMesh(self, cloth, owner, &result, failure.getError());
        failure.check(code, kName, "getMesh");
        return result;
    }

    [[nodiscard]] std::uint32_t readPositions(HaylenHandle cloth, varn_dataview* positions) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPositions(self, cloth, positions, &result, failure.getError());
        failure.check(code, kName, "readPositions");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle cloth) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, cloth, &result, failure.getError());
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

    void release(HaylenHandle cloth) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, cloth, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenParticles3DCloths3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles3d
