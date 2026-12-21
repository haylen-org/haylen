// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `885b165c232a918c35967a1765e70e6d4c17d4b1f75e16d59e671eeb873aaf9e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Runtime`, whose object fills the table of the contract with the functions of the class.
class RuntimeProvider {
  public:
    virtual ~RuntimeProvider() = default;

    RuntimeProvider(const RuntimeProvider&) = delete;
    RuntimeProvider& operator=(const RuntimeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RuntimeClient getClient() noexcept {
        return RuntimeClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    virtual void getSupport(RuntimeClient::Mode mode, HaylenCallback done) = 0;
    [[nodiscard]] virtual SessionClient open(const RuntimeClient::Request& request, HaylenCallback events) = 0;

  protected:
    RuntimeProvider() = default;

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RuntimeClient::kName, "getName", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<RuntimeProvider*>(self)->getName()); });
    }

    static HaylenResult getSupportEntry(void* self, uint32_t mode, HaylenCallback done, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimeClient::kName, "getSupport", {}}, [&] { static_cast<RuntimeProvider*>(self)->getSupport(static_cast<RuntimeClient::Mode>(mode), done); });
    }

    static HaylenResult openEntry(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimeClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_XR_RUNTIME_REQUEST_TYPE, "haylen.xr.Runtime.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<RuntimeProvider*>(self)->getKnownChains(), RuntimeClient::kName, "open");
            *result = static_cast<RuntimeProvider*>(self)->open(RuntimeClient::Request::fromC(*request), events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenXrRuntimeTable& getTable() noexcept {
        static constexpr HaylenXrRuntimeTable table{.getName = &RuntimeProvider::getNameEntry, .getSupport = &RuntimeProvider::getSupportEntry, .open = &RuntimeProvider::openEntry};
        return table;
    }
};

} // namespace haylen::xr
