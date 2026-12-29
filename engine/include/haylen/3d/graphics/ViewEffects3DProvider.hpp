// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `bcbea1ae706f8ae6b7df2b0f0effc2e00c9175e6c1199aeab57c414b59335229`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/ViewEffect3DClient.hpp"
#include "haylen/3d/graphics/ViewEffects3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.ViewEffects3D`, whose object fills the table of the contract with the functions of the class.
class ViewEffects3DProvider {
  public:
    virtual ~ViewEffects3DProvider() = default;

    ViewEffects3DProvider(const ViewEffects3DProvider&) = delete;
    ViewEffects3DProvider& operator=(const ViewEffects3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ViewEffects3DClient getClient() noexcept {
        return ViewEffects3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ViewEffects3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ViewEffects3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ViewEffects3DClient getInner() const noexcept {
        return ViewEffects3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, ViewEffect3DClient effect, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle effect) = 0;

  protected:
    ViewEffects3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffects3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ViewEffect3DClient>(effect, ViewEffects3DClient::kName, "add", "effect");
            haylen::core::ContractArguments::requireOwner(owner, ViewEffects3DClient::kName, "add", "owner");
            *result = static_cast<ViewEffects3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ViewEffect3DClient(effect), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffects3DClient::kName, "remove", {}}, [&] { static_cast<ViewEffects3DProvider*>(self)->remove(effect); });
    }

    [[nodiscard]] static const HaylenGraphics3DViewEffects3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DViewEffects3DTable table{.add = &ViewEffects3DProvider::addEntry, .remove = &ViewEffects3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
