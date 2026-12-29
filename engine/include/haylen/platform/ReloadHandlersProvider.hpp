// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e90229db0be6487b35d7b8782d2894037a6e32dd7780a7f0f38a49b4a12cd122`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ReloadHandlerClient.hpp"
#include "haylen/platform/ReloadHandlersClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.ReloadHandlers`, whose object fills the table of the contract with the functions of the class.
class ReloadHandlersProvider {
  public:
    virtual ~ReloadHandlersProvider() = default;

    ReloadHandlersProvider(const ReloadHandlersProvider&) = delete;
    ReloadHandlersProvider& operator=(const ReloadHandlersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ReloadHandlersClient getClient() noexcept {
        return ReloadHandlersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ReloadHandlersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ReloadHandlersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ReloadHandlersClient getInner() const noexcept {
        return ReloadHandlersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view folder, std::string_view extension, ReloadHandlerClient handler, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle handler) = 0;

  protected:
    ReloadHandlersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString folder, HaylenString extension, HaylenObject handler, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ReloadHandlersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ReloadHandlerClient>(handler, ReloadHandlersClient::kName, "add", "handler");
            haylen::core::ContractArguments::requireOwner(owner, ReloadHandlersClient::kName, "add", "owner");
            *result = static_cast<ReloadHandlersProvider*>(self)->add(haylen::core::ContractValues::fromC(folder), haylen::core::ContractValues::fromC(extension), ReloadHandlerClient(handler), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle handler, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ReloadHandlersClient::kName, "remove", {}}, [&] { static_cast<ReloadHandlersProvider*>(self)->remove(handler); });
    }

    [[nodiscard]] static const HaylenPlatformReloadHandlersTable& getTable() noexcept {
        static constexpr HaylenPlatformReloadHandlersTable table{.add = &ReloadHandlersProvider::addEntry, .remove = &ReloadHandlersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
