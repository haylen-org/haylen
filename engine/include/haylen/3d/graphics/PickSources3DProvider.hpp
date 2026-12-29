// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `62f1dc07635292791ed5d616b3056d0c91d8ece4f362b89cb62a11deecc44407`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/3d/graphics/PickSources3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.PickSources3D`, whose object fills the table of the contract with the functions of the class.
class PickSources3DProvider {
  public:
    virtual ~PickSources3DProvider() = default;

    PickSources3DProvider(const PickSources3DProvider&) = delete;
    PickSources3DProvider& operator=(const PickSources3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PickSources3DClient getClient() noexcept {
        return PickSources3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PickSources3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PickSources3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PickSources3DClient getInner() const noexcept {
        return PickSources3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, PickSource3DClient source, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle source) = 0;

  protected:
    PickSources3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject source, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PickSources3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PickSource3DClient>(source, PickSources3DClient::kName, "add", "source");
            haylen::core::ContractArguments::requireOwner(owner, PickSources3DClient::kName, "add", "owner");
            *result = static_cast<PickSources3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), PickSource3DClient(source), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle source, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PickSources3DClient::kName, "remove", {}}, [&] { static_cast<PickSources3DProvider*>(self)->remove(source); });
    }

    [[nodiscard]] static const HaylenGraphics3DPickSources3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DPickSources3DTable table{.add = &PickSources3DProvider::addEntry, .remove = &PickSources3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
