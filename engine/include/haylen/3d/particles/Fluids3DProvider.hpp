// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `2fe810046213249eb108efeca2411fb52a9d3d2c62cc73f327b0922a928665fa`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/particles/Fluids3DClient.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The base of an implementation of `haylen.particles3d.Fluids3D`, whose object fills the table of the contract with the functions of the class.
class Fluids3DProvider {
  public:
    virtual ~Fluids3DProvider() = default;

    Fluids3DProvider(const Fluids3DProvider&) = delete;
    Fluids3DProvider& operator=(const Fluids3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Fluids3DClient getClient() noexcept {
        return Fluids3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Fluids3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Fluids3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Fluids3DClient getInner() const noexcept {
        return Fluids3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Fluids3DClient::Options getDefaults() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Fluids3DClient::Options& options) = 0;
    [[nodiscard]] virtual Fluids3DClient::Description describe(HaylenHandle fluid) = 0;
    virtual void update(HaylenHandle fluid, float deltaSeconds) = 0;
    [[nodiscard]] virtual bool spawn(HaylenHandle fluid, haylen::math::Vec3 position, haylen::math::Vec3 velocity) = 0;
    [[nodiscard]] virtual std::uint32_t fill(HaylenHandle fluid, haylen::math::Box3D area, haylen::math::Vec3 velocity) = 0;
    virtual void clear(HaylenHandle fluid) = 0;
    virtual void setObstacles(HaylenHandle fluid, std::span<const HaylenParticles3DFluids3DObstacle> obstacles) = 0;
    virtual void setCollisionField(HaylenHandle fluid, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position) = 0;
    virtual void clearCollisionField(HaylenHandle fluid) = 0;
    virtual void setGravity(HaylenHandle fluid, haylen::math::Vec3 gravity) = 0;
    virtual void setViscosity(HaylenHandle fluid, float viscosity) = 0;
    [[nodiscard]] virtual HaylenHandle getMesh(HaylenHandle fluid, HaylenOwner owner) = 0;
    [[nodiscard]] virtual std::uint32_t readPositions(HaylenHandle fluid, varn_dataview* positions) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle fluid) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle fluid) = 0;

  protected:
    Fluids3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultsEntry(void* self, HaylenParticles3DFluids3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "getDefaults", {}}, [&]() noexcept { *result = Fluids3DClient::Options::toC(static_cast<Fluids3DProvider*>(self)->getDefaults()); });
    }

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenParticles3DFluids3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PARTICLES3D_FLUIDS3D_OPTIONS_TYPE, "haylen.particles3d.Fluids3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Fluids3DProvider*>(self)->getKnownChains(), Fluids3DClient::kName, "create");
            *result = static_cast<Fluids3DProvider*>(self)->create(owner, Fluids3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle fluid, HaylenParticles3DFluids3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "describe", {}}, [&] { *result = Fluids3DClient::Description::toC(static_cast<Fluids3DProvider*>(self)->describe(fluid)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle fluid, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "update", {}}, [&] { static_cast<Fluids3DProvider*>(self)->update(fluid, deltaSeconds); });
    }

    static HaylenResult spawnEntry(void* self, HaylenHandle fluid, HaylenVec3 position, HaylenVec3 velocity, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "spawn", {}}, [&] { *result = static_cast<Fluids3DProvider*>(self)->spawn(fluid, haylen::core::ContractValues::fromC(position), haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult fillEntry(void* self, HaylenHandle fluid, HaylenBox3D area, HaylenVec3 velocity, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "fill", {}}, [&] { *result = static_cast<Fluids3DProvider*>(self)->fill(fluid, haylen::core::ContractValues::fromC(area), haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult clearEntry(void* self, HaylenHandle fluid, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "clear", {}}, [&] { static_cast<Fluids3DProvider*>(self)->clear(fluid); });
    }

    static HaylenResult setObstaclesEntry(void* self, HaylenHandle fluid, const HaylenParticles3DFluids3DObstacle* obstacles, size_t obstaclesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "setObstacles", {}}, [&] { static_cast<Fluids3DProvider*>(self)->setObstacles(fluid, obstaclesCount == 0 ? std::span<const HaylenParticles3DFluids3DObstacle>() : std::span<const HaylenParticles3DFluids3DObstacle>(obstacles, obstaclesCount)); });
    }

    static HaylenResult setCollisionFieldEntry(void* self, HaylenHandle fluid, const HaylenProcedural3DGenerators3DField* field, HaylenVec3 position, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "setCollisionField", {{field == nullptr ? nullptr : &field->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE, "haylen.procedural3d.Generators3D.Field"}}}, [&] {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<Fluids3DProvider*>(self)->getKnownChains(), Fluids3DClient::kName, "setCollisionField");
            static_cast<Fluids3DProvider*>(self)->setCollisionField(fluid, haylen::procedural3d::Generators3DClient::Field::fromC(*field), haylen::core::ContractValues::fromC(position));
        });
        // clang-format on
    }

    static HaylenResult clearCollisionFieldEntry(void* self, HaylenHandle fluid, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "clearCollisionField", {}}, [&] { static_cast<Fluids3DProvider*>(self)->clearCollisionField(fluid); });
    }

    static HaylenResult setGravityEntry(void* self, HaylenHandle fluid, HaylenVec3 gravity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "setGravity", {}}, [&] { static_cast<Fluids3DProvider*>(self)->setGravity(fluid, haylen::core::ContractValues::fromC(gravity)); });
    }

    static HaylenResult setViscosityEntry(void* self, HaylenHandle fluid, float viscosity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "setViscosity", {}}, [&] { static_cast<Fluids3DProvider*>(self)->setViscosity(fluid, viscosity); });
    }

    static HaylenResult getMeshEntry(void* self, HaylenHandle fluid, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "getMesh", {}}, [&] { *result = static_cast<Fluids3DProvider*>(self)->getMesh(fluid, owner); });
    }

    static HaylenResult readPositionsEntry(void* self, HaylenHandle fluid, varn_dataview* positions, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "readPositions", {}}, [&] { *result = static_cast<Fluids3DProvider*>(self)->readPositions(fluid, positions); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle fluid, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Fluids3DProvider*>(self)->getInstance(fluid); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Fluids3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle fluid, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Fluids3DClient::kName, "release", {}}, [&] { static_cast<Fluids3DProvider*>(self)->release(fluid); });
    }

    [[nodiscard]] static const HaylenParticles3DFluids3DTable& getTable() noexcept {
        static constexpr HaylenParticles3DFluids3DTable table{.getDefaults = &Fluids3DProvider::getDefaultsEntry, .create = &Fluids3DProvider::createEntry, .describe = &Fluids3DProvider::describeEntry, .update = &Fluids3DProvider::updateEntry, .spawn = &Fluids3DProvider::spawnEntry, .fill = &Fluids3DProvider::fillEntry, .clear = &Fluids3DProvider::clearEntry, .setObstacles = &Fluids3DProvider::setObstaclesEntry, .setCollisionField = &Fluids3DProvider::setCollisionFieldEntry, .clearCollisionField = &Fluids3DProvider::clearCollisionFieldEntry, .setGravity = &Fluids3DProvider::setGravityEntry, .setViscosity = &Fluids3DProvider::setViscosityEntry, .getMesh = &Fluids3DProvider::getMeshEntry, .readPositions = &Fluids3DProvider::readPositionsEntry, .getInstance = &Fluids3DProvider::getInstanceEntry, .fromInstance = &Fluids3DProvider::fromInstanceEntry, .release = &Fluids3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::particles3d
