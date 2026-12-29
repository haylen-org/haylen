// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `ed225c52e7102809649d20fe3eb00a80b45509016e8d195e676869015fd2c1f2`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/3d/graphics/CameraControls3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.CameraControls3D`, whose object fills the table of the contract with the functions of the class.
class CameraControls3DProvider {
  public:
    virtual ~CameraControls3DProvider() = default;

    CameraControls3DProvider(const CameraControls3DProvider&) = delete;
    CameraControls3DProvider& operator=(const CameraControls3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CameraControls3DClient getClient() noexcept {
        return CameraControls3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CameraControls3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CameraControls3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CameraControls3DClient getInner() const noexcept {
        return CameraControls3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, CameraControl3DClient control, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle control) = 0;
    [[nodiscard]] virtual CameraControl3DClient find(std::string_view name) = 0;

  protected:
    CameraControls3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject control, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControls3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<CameraControl3DClient>(control, CameraControls3DClient::kName, "add", "control");
            haylen::core::ContractArguments::requireOwner(owner, CameraControls3DClient::kName, "add", "owner");
            *result = static_cast<CameraControls3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), CameraControl3DClient(control), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle control, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControls3DClient::kName, "remove", {}}, [&] { static_cast<CameraControls3DProvider*>(self)->remove(control); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CameraControls3DClient::kName, "find", {}}, [&] { *result = static_cast<CameraControls3DProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenGraphics3DCameraControls3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DCameraControls3DTable table{.add = &CameraControls3DProvider::addEntry, .remove = &CameraControls3DProvider::removeEntry, .find = &CameraControls3DProvider::findEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
