// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `2e1df81ea2f273a2434d7b935cef624516a4dcf5dabf51a18919eb4a36094bfc`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/TransportClient.hpp"
#include "haylen/net/TransportsClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Transports`, whose object fills the table of the contract with the functions of the class.
class TransportsProvider {
  public:
    virtual ~TransportsProvider() = default;

    TransportsProvider(const TransportsProvider&) = delete;
    TransportsProvider& operator=(const TransportsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TransportsClient getClient() noexcept {
        return TransportsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TransportsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TransportsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TransportsClient getInner() const noexcept {
        return TransportsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, TransportClient transport, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle transport) = 0;
    [[nodiscard]] virtual TransportClient find(std::string_view name) = 0;

  protected:
    TransportsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject transport, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransportsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<TransportClient>(transport, TransportsClient::kName, "add", "transport");
            haylen::core::ContractArguments::requireOwner(owner, TransportsClient::kName, "add", "owner");
            *result = static_cast<TransportsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), TransportClient(transport), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle transport, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransportsClient::kName, "remove", {}}, [&] { static_cast<TransportsProvider*>(self)->remove(transport); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransportsClient::kName, "find", {}}, [&] { *result = static_cast<TransportsProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetTransportsTable& getTable() noexcept {
        static constexpr HaylenNetTransportsTable table{.add = &TransportsProvider::addEntry, .remove = &TransportsProvider::removeEntry, .find = &TransportsProvider::findEntry};
        return table;
    }
};

} // namespace haylen::net
