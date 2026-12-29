// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `ff9bc1c5df6deb2098be9ab8ff47f9d9ab8171b13acf27da597b3e9fa2bcc6f3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/lua/AutoloadClient.hpp"
#include "haylen/lua/AutoloadsClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Autoloads`, whose object fills the table of the contract with the functions of the class.
class AutoloadsProvider {
  public:
    virtual ~AutoloadsProvider() = default;

    AutoloadsProvider(const AutoloadsProvider&) = delete;
    AutoloadsProvider& operator=(const AutoloadsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AutoloadsClient getClient() noexcept {
        return AutoloadsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AutoloadsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AutoloadsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AutoloadsClient getInner() const noexcept {
        return AutoloadsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(AutoloadClient autoload, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle autoload) = 0;

  protected:
    AutoloadsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject autoload, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AutoloadsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<AutoloadClient>(autoload, AutoloadsClient::kName, "add", "autoload");
            haylen::core::ContractArguments::requireOwner(owner, AutoloadsClient::kName, "add", "owner");
            *result = static_cast<AutoloadsProvider*>(self)->add(AutoloadClient(autoload), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle autoload, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AutoloadsClient::kName, "remove", {}}, [&] { static_cast<AutoloadsProvider*>(self)->remove(autoload); });
    }

    [[nodiscard]] static const HaylenLuaAutoloadsTable& getTable() noexcept {
        static constexpr HaylenLuaAutoloadsTable table{.add = &AutoloadsProvider::addEntry, .remove = &AutoloadsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::lua
