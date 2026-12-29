// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `82ee49ac4333601cbf9ffad68cd39ecbb57d41fd7d40438369e0474678060093`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/InspectorRootClient.hpp"
#include "haylen/debug/InspectorRootsClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.InspectorRoots`, whose object fills the table of the contract with the functions of the class.
class InspectorRootsProvider {
  public:
    virtual ~InspectorRootsProvider() = default;

    InspectorRootsProvider(const InspectorRootsProvider&) = delete;
    InspectorRootsProvider& operator=(const InspectorRootsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InspectorRootsClient getClient() noexcept {
        return InspectorRootsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InspectorRootsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InspectorRootsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] InspectorRootsClient getInner() const noexcept {
        return InspectorRootsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, InspectorRootClient root, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle root) = 0;

  protected:
    InspectorRootsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject root, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorRootsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<InspectorRootClient>(root, InspectorRootsClient::kName, "add", "root");
            haylen::core::ContractArguments::requireOwner(owner, InspectorRootsClient::kName, "add", "owner");
            *result = static_cast<InspectorRootsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), InspectorRootClient(root), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle root, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InspectorRootsClient::kName, "remove", {}}, [&] { static_cast<InspectorRootsProvider*>(self)->remove(root); });
    }

    [[nodiscard]] static const HaylenDebugInspectorRootsTable& getTable() noexcept {
        static constexpr HaylenDebugInspectorRootsTable table{.add = &InspectorRootsProvider::addEntry, .remove = &InspectorRootsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::debug
