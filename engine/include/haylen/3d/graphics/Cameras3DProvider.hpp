// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `7c6527f03cba036ab606b748e0433b73117c4ba77dea984ed565f4f90ef7aea4`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/Cameras3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Cameras3D`, whose object fills the table of the contract with the functions of the class.
class Cameras3DProvider {
  public:
    virtual ~Cameras3DProvider() = default;

    Cameras3DProvider(const Cameras3DProvider&) = delete;
    Cameras3DProvider& operator=(const Cameras3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Cameras3DClient getClient() noexcept {
        return Cameras3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Cameras3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Cameras3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Cameras3DClient getInner() const noexcept {
        return Cameras3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Cameras3DClient::Options getDefaults() = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Cameras3DClient::Options& options) = 0;
    virtual void setOptions(HaylenHandle camera, const Cameras3DClient::Options& options) = 0;
    virtual void setPose(HaylenHandle camera, haylen::math::Vec3 position, haylen::math::Quat rotation) = 0;
    virtual void cut(HaylenHandle camera) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle camera) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle camera) = 0;

  protected:
    Cameras3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getDefaultsEntry(void* self, HaylenGraphics3DCameras3DOptions* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "getDefaults", {}}, [&] { *result = Cameras3DClient::Options::toC(static_cast<Cameras3DProvider*>(self)->getDefaults()); });
    }

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics3DCameras3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_CAMERAS3D_OPTIONS_TYPE, "haylen.graphics3d.Cameras3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Cameras3DProvider*>(self)->getKnownChains(), Cameras3DClient::kName, "create");
            *result = static_cast<Cameras3DProvider*>(self)->create(owner, Cameras3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setOptionsEntry(void* self, HaylenHandle camera, const HaylenGraphics3DCameras3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "setOptions", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_CAMERAS3D_OPTIONS_TYPE, "haylen.graphics3d.Cameras3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Cameras3DProvider*>(self)->getKnownChains(), Cameras3DClient::kName, "setOptions");
            static_cast<Cameras3DProvider*>(self)->setOptions(camera, Cameras3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setPoseEntry(void* self, HaylenHandle camera, HaylenVec3 position, HaylenQuat rotation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "setPose", {}}, [&] { static_cast<Cameras3DProvider*>(self)->setPose(camera, haylen::core::ContractValues::fromC(position), haylen::core::ContractValues::fromC(rotation)); });
    }

    static HaylenResult cutEntry(void* self, HaylenHandle camera, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "cut", {}}, [&] { static_cast<Cameras3DProvider*>(self)->cut(camera); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle camera, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Cameras3DProvider*>(self)->getInstance(camera); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Cameras3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle camera, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Cameras3DClient::kName, "release", {}}, [&] { static_cast<Cameras3DProvider*>(self)->release(camera); });
    }

    [[nodiscard]] static const HaylenGraphics3DCameras3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DCameras3DTable table{.getDefaults = &Cameras3DProvider::getDefaultsEntry, .create = &Cameras3DProvider::createEntry, .setOptions = &Cameras3DProvider::setOptionsEntry, .setPose = &Cameras3DProvider::setPoseEntry, .cut = &Cameras3DProvider::cutEntry, .getInstance = &Cameras3DProvider::getInstanceEntry, .fromInstance = &Cameras3DProvider::fromInstanceEntry, .release = &Cameras3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
