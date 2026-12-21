// The command "haylen engine contract" generates this file from `engine/contract/lua.json`, and the digest of the rest of the file is `99954c043700e96abff3a463c98095bebcd63dde7e9b9d3b64f2bcfe40bf239e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/ServicesClient.hpp"

namespace haylen::lua {

// The base of an implementation of `haylen.lua.Services`, whose object fills the table of the contract with the functions of the class.
class ServicesProvider {
  public:
    virtual ~ServicesProvider() = default;

    ServicesProvider(const ServicesProvider&) = delete;
    ServicesProvider& operator=(const ServicesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ServicesClient getClient() noexcept {
        return ServicesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ServicesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ServicesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, ServiceClient service, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle service) = 0;

  protected:
    ServicesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject service, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ServicesClient::kName, "add", {}}, [&] { *result = static_cast<ServicesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ServiceClient(service), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle service, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ServicesClient::kName, "remove", {}}, [&] { static_cast<ServicesProvider*>(self)->remove(service); });
    }

    [[nodiscard]] static const HaylenLuaServicesTable& getTable() noexcept {
        static constexpr HaylenLuaServicesTable table{.add = &ServicesProvider::addEntry, .remove = &ServicesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::lua
