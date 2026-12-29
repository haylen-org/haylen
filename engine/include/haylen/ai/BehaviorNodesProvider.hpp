// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `0ca8f1f2e8bc88563e21e6e80189b5599128122d1caaf4a87a1ba5258a7e6c81`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/ai/BehaviorNodeClient.hpp"
#include "haylen/ai/BehaviorNodesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.BehaviorNodes`, whose object fills the table of the contract with the functions of the class.
class BehaviorNodesProvider {
  public:
    virtual ~BehaviorNodesProvider() = default;

    BehaviorNodesProvider(const BehaviorNodesProvider&) = delete;
    BehaviorNodesProvider& operator=(const BehaviorNodesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BehaviorNodesClient getClient() noexcept {
        return BehaviorNodesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BehaviorNodesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BehaviorNodesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BehaviorNodesClient getInner() const noexcept {
        return BehaviorNodesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, BehaviorNodeClient entry, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle entry) = 0;
    [[nodiscard]] virtual BehaviorNodeClient find(std::string_view name) = 0;

  protected:
    BehaviorNodesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject entry, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorNodesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<BehaviorNodeClient>(entry, BehaviorNodesClient::kName, "add", "entry");
            haylen::core::ContractArguments::requireOwner(owner, BehaviorNodesClient::kName, "add", "owner");
            *result = static_cast<BehaviorNodesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), BehaviorNodeClient(entry), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle entry, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorNodesClient::kName, "remove", {}}, [&] { static_cast<BehaviorNodesProvider*>(self)->remove(entry); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorNodesClient::kName, "find", {}}, [&] { *result = static_cast<BehaviorNodesProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenAiBehaviorNodesTable& getTable() noexcept {
        static constexpr HaylenAiBehaviorNodesTable table{.add = &BehaviorNodesProvider::addEntry, .remove = &BehaviorNodesProvider::removeEntry, .find = &BehaviorNodesProvider::findEntry};
        return table;
    }
};

} // namespace haylen::ai
