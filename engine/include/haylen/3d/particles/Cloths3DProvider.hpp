// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `6076ee61bd869d0560e6479b8119983cc7d1ef779caf12c3e24c26bc182c1d03`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/particles/Cloths3DClient.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The base of an implementation of `haylen.particles3d.Cloths3D`, whose object fills the table of the contract with the functions of the class.
class Cloths3DProvider {
  public:
    virtual ~Cloths3DProvider() = default;

    Cloths3DProvider(const Cloths3DProvider&) = delete;
    Cloths3DProvider& operator=(const Cloths3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Cloths3DClient getClient() noexcept {
        return Cloths3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Cloths3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Cloths3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Cloths3DClient getInner() const noexcept {
        return Cloths3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Cloths3DClient::Options getDefaults() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Cloths3DClient::Options& options) = 0;
    [[nodiscard]] virtual Cloths3DClient::Description describe(HaylenHandle cloth) = 0;
    virtual void update(HaylenHandle cloth, float deltaSeconds) = 0;
    virtual void setPose(HaylenHandle cloth, haylen::math::Vec3 position, haylen::math::Quat rotation) = 0;
    virtual void releasePins(HaylenHandle cloth) = 0;
    virtual void restart(HaylenHandle cloth) = 0;
    virtual void setObstacles(HaylenHandle cloth, std::span<const HaylenParticles3DCloths3DObstacle> obstacles) = 0;
    virtual void setCollisionField(HaylenHandle cloth, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position) = 0;
    virtual void clearCollisionField(HaylenHandle cloth) = 0;
    virtual void setGravity(HaylenHandle cloth, haylen::math::Vec3 gravity) = 0;
    virtual void setWind(HaylenHandle cloth, haylen::math::Vec3 wind) = 0;
    virtual void setGusts(HaylenHandle cloth, float gusts) = 0;
    [[nodiscard]] virtual HaylenHandle getMesh(HaylenHandle cloth, HaylenOwner owner) = 0;
    [[nodiscard]] virtual std::uint32_t readPositions(HaylenHandle cloth, varn_dataview* positions) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle cloth) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle cloth) = 0;

  protected:
    Cloths3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultsEntry(void* self, HaylenParticles3DCloths3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "getDefaults", {}}, [&]() noexcept { *result = Cloths3DClient::Options::toC(static_cast<Cloths3DProvider*>(self)->getDefaults()); });
    }

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenParticles3DCloths3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PARTICLES3D_CLOTHS3D_OPTIONS_TYPE, "haylen.particles3d.Cloths3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Cloths3DProvider*>(self)->getKnownChains(), Cloths3DClient::kName, "create");
            *result = static_cast<Cloths3DProvider*>(self)->create(owner, Cloths3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle cloth, HaylenParticles3DCloths3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "describe", {}}, [&] { *result = Cloths3DClient::Description::toC(static_cast<Cloths3DProvider*>(self)->describe(cloth)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle cloth, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "update", {}}, [&] { static_cast<Cloths3DProvider*>(self)->update(cloth, deltaSeconds); });
    }

    static HaylenResult setPoseEntry(void* self, HaylenHandle cloth, HaylenVec3 position, HaylenQuat rotation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "setPose", {}}, [&] { static_cast<Cloths3DProvider*>(self)->setPose(cloth, haylen::core::ContractValues::fromC(position), haylen::core::ContractValues::fromC(rotation)); });
    }

    static HaylenResult releasePinsEntry(void* self, HaylenHandle cloth, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "releasePins", {}}, [&] { static_cast<Cloths3DProvider*>(self)->releasePins(cloth); });
    }

    static HaylenResult restartEntry(void* self, HaylenHandle cloth, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "restart", {}}, [&] { static_cast<Cloths3DProvider*>(self)->restart(cloth); });
    }

    static HaylenResult setObstaclesEntry(void* self, HaylenHandle cloth, const HaylenParticles3DCloths3DObstacle* obstacles, size_t obstaclesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "setObstacles", {}}, [&] { static_cast<Cloths3DProvider*>(self)->setObstacles(cloth, obstaclesCount == 0 ? std::span<const HaylenParticles3DCloths3DObstacle>() : std::span<const HaylenParticles3DCloths3DObstacle>(obstacles, obstaclesCount)); });
    }

    static HaylenResult setCollisionFieldEntry(void* self, HaylenHandle cloth, const HaylenProcedural3DGenerators3DField* field, HaylenVec3 position, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "setCollisionField", {{field == nullptr ? nullptr : &field->header, HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE, "haylen.procedural3d.Generators3D.Field"}}}, [&] {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<Cloths3DProvider*>(self)->getKnownChains(), Cloths3DClient::kName, "setCollisionField");
            static_cast<Cloths3DProvider*>(self)->setCollisionField(cloth, haylen::procedural3d::Generators3DClient::Field::fromC(*field), haylen::core::ContractValues::fromC(position));
        });
        // clang-format on
    }

    static HaylenResult clearCollisionFieldEntry(void* self, HaylenHandle cloth, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "clearCollisionField", {}}, [&] { static_cast<Cloths3DProvider*>(self)->clearCollisionField(cloth); });
    }

    static HaylenResult setGravityEntry(void* self, HaylenHandle cloth, HaylenVec3 gravity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "setGravity", {}}, [&] { static_cast<Cloths3DProvider*>(self)->setGravity(cloth, haylen::core::ContractValues::fromC(gravity)); });
    }

    static HaylenResult setWindEntry(void* self, HaylenHandle cloth, HaylenVec3 wind, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "setWind", {}}, [&] { static_cast<Cloths3DProvider*>(self)->setWind(cloth, haylen::core::ContractValues::fromC(wind)); });
    }

    static HaylenResult setGustsEntry(void* self, HaylenHandle cloth, float gusts, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "setGusts", {}}, [&] { static_cast<Cloths3DProvider*>(self)->setGusts(cloth, gusts); });
    }

    static HaylenResult getMeshEntry(void* self, HaylenHandle cloth, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "getMesh", {}}, [&] { *result = static_cast<Cloths3DProvider*>(self)->getMesh(cloth, owner); });
    }

    static HaylenResult readPositionsEntry(void* self, HaylenHandle cloth, varn_dataview* positions, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "readPositions", {}}, [&] { *result = static_cast<Cloths3DProvider*>(self)->readPositions(cloth, positions); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle cloth, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Cloths3DProvider*>(self)->getInstance(cloth); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Cloths3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle cloth, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cloths3DClient::kName, "release", {}}, [&] { static_cast<Cloths3DProvider*>(self)->release(cloth); });
    }

    [[nodiscard]] static const HaylenParticles3DCloths3DTable& getTable() noexcept {
        static constexpr HaylenParticles3DCloths3DTable table{.getDefaults = &Cloths3DProvider::getDefaultsEntry, .create = &Cloths3DProvider::createEntry, .describe = &Cloths3DProvider::describeEntry, .update = &Cloths3DProvider::updateEntry, .setPose = &Cloths3DProvider::setPoseEntry, .releasePins = &Cloths3DProvider::releasePinsEntry, .restart = &Cloths3DProvider::restartEntry, .setObstacles = &Cloths3DProvider::setObstaclesEntry, .setCollisionField = &Cloths3DProvider::setCollisionFieldEntry, .clearCollisionField = &Cloths3DProvider::clearCollisionFieldEntry, .setGravity = &Cloths3DProvider::setGravityEntry, .setWind = &Cloths3DProvider::setWindEntry, .setGusts = &Cloths3DProvider::setGustsEntry, .getMesh = &Cloths3DProvider::getMeshEntry, .readPositions = &Cloths3DProvider::readPositionsEntry, .getInstance = &Cloths3DProvider::getInstanceEntry, .fromInstance = &Cloths3DProvider::fromInstanceEntry, .release = &Cloths3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::particles3d
