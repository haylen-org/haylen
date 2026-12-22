// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `bc8996cc3c785353262d9a46a5fbfcbf04127527eeab26d845b4539dd7171107`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/AutoloadClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Autoload`, whose object fills the table of the contract with the functions of the class.
class AutoloadProvider {
  public:
    virtual ~AutoloadProvider() = default;

    AutoloadProvider(const AutoloadProvider&) = delete;
    AutoloadProvider& operator=(const AutoloadProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AutoloadClient getClient() noexcept {
        return AutoloadClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AutoloadProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AutoloadProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getModule() noexcept = 0;

  protected:
    AutoloadProvider() = default;

  private:
    static HaylenString getModuleEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AutoloadClient::kName, "getModule", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<AutoloadProvider*>(self)->getModule()); });
    }

    [[nodiscard]] static const HaylenLuaAutoloadTable& getTable() noexcept {
        static constexpr HaylenLuaAutoloadTable table{.getModule = &AutoloadProvider::getModuleEntry};
        return table;
    }
};

} // namespace haylen::lua
