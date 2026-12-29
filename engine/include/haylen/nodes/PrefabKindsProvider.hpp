// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `dcd1b90a13c6a545fed75d2fa9b2e8034cf5962cc4e78798c66242ca3d7d9fc6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/nodes/PrefabKindClient.hpp"
#include "haylen/nodes/PrefabKindsClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.PrefabKinds`, whose object fills the table of the contract with the functions of the class.
class PrefabKindsProvider {
  public:
    virtual ~PrefabKindsProvider() = default;

    PrefabKindsProvider(const PrefabKindsProvider&) = delete;
    PrefabKindsProvider& operator=(const PrefabKindsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PrefabKindsClient getClient() noexcept {
        return PrefabKindsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PrefabKindsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PrefabKindsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PrefabKindsClient getInner() const noexcept {
        return PrefabKindsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view assetType, PrefabKindClient kind, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle kind) = 0;

  protected:
    PrefabKindsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString assetType, HaylenObject kind, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PrefabKindClient>(kind, PrefabKindsClient::kName, "add", "kind");
            haylen::core::ContractArguments::requireOwner(owner, PrefabKindsClient::kName, "add", "owner");
            *result = static_cast<PrefabKindsProvider*>(self)->add(haylen::core::ContractValues::fromC(assetType), PrefabKindClient(kind), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle kind, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabKindsClient::kName, "remove", {}}, [&] { static_cast<PrefabKindsProvider*>(self)->remove(kind); });
    }

    [[nodiscard]] static const HaylenNodesPrefabKindsTable& getTable() noexcept {
        static constexpr HaylenNodesPrefabKindsTable table{.add = &PrefabKindsProvider::addEntry, .remove = &PrefabKindsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::nodes
