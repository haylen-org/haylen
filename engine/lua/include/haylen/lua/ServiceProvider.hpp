// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `41a81dd035285776913a443dcc30cb214c7281bd5cdbb918295262212baa71b9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/lua/ServiceClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Service`, whose object fills the table of the contract with the functions of the class.
class ServiceProvider {
  public:
    virtual ~ServiceProvider() = default;

    ServiceProvider(const ServiceProvider&) = delete;
    ServiceProvider& operator=(const ServiceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ServiceClient getClient() noexcept {
        return ServiceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ServiceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ServiceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenInstance getInstance() noexcept = 0;

  protected:
    ServiceProvider() = default;

  private:
    static HaylenInstance getInstanceEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ServiceClient::kName, "getInstance", {}}, [&]() noexcept { return static_cast<ServiceProvider*>(self)->getInstance(); });
    }

    [[nodiscard]] static const HaylenLuaServiceTable& getTable() noexcept {
        static constexpr HaylenLuaServiceTable table{.getInstance = &ServiceProvider::getInstanceEntry};
        return table;
    }
};

} // namespace haylen::lua
