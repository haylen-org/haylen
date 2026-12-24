// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `fa731ebb73f3f23f9a33c68c65db9b7fbdbc1e10703f0e49b09817bcc8b0cb14`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RuntimeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RuntimeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual std::string_view getName() noexcept = 0;
    virtual void getSupport(RuntimeClient::Mode mode, HaylenCallback done) = 0;
    [[nodiscard]] virtual SessionClient open(const RuntimeClient::Request& request, HaylenCallback events, TrackingClient tracking) = 0;

  protected:
    RuntimeProvider() = default;

  private:
    static HaylenString getNameEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, RuntimeClient::kName, "getName", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<RuntimeProvider*>(self)->getName()); });
    }

    static HaylenResult getSupportEntry(void* self, uint32_t mode, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimeClient::kName, "getSupport", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<RuntimeProvider*>(self)->getSupport(static_cast<RuntimeClient::Mode>(mode), done);
        });
        // clang-format on
    }

    static HaylenResult openEntry(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimeClient::kName, "open", {{request == nullptr ? nullptr : &request->header, HAYLEN_XR_RUNTIME_REQUEST_TYPE, "haylen.xr.Runtime.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_XR_RUNTIME_REQUEST_TYPE) {
                static_cast<RuntimeProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<RuntimeProvider*>(self)->getKnownChains(), RuntimeClient::kName, "open");
            haylen::core::ContractArguments::require(tracking, RuntimeClient::kName, "open", "tracking");
            const auto requestValue = RuntimeClient::Request::fromC(*request);
            handed.pass();
            *result = static_cast<RuntimeProvider*>(self)->open(requestValue, events, TrackingClient(tracking)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenXrRuntimeTable& getTable() noexcept {
        static constexpr HaylenXrRuntimeTable table{.getName = &RuntimeProvider::getNameEntry, .getSupport = &RuntimeProvider::getSupportEntry, .open = &RuntimeProvider::openEntry};
        return table;
    }
};

} // namespace haylen::xr
