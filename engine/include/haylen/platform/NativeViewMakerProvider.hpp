// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f1e237934d66ff72a805872190ed0e27a0120cc07bfc40f7a65dc94dfc7e08c0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/NativeViewContentClient.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeViewMaker`, whose object fills the table of the contract with the functions of the class.
class NativeViewMakerProvider {
  public:
    virtual ~NativeViewMakerProvider() = default;

    NativeViewMakerProvider(const NativeViewMakerProvider&) = delete;
    NativeViewMakerProvider& operator=(const NativeViewMakerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewMakerClient getClient() noexcept {
        return NativeViewMakerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeViewMakerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeViewMakerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual NativeViewContentClient make(const NativeViewMakerClient::Request& request, HaylenCallback events) = 0;

  protected:
    NativeViewMakerProvider() = default;

  private:
    static HaylenResult makeEntry(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewMakerClient::kName, "make", {{request == nullptr ? nullptr : &request->header, HAYLEN_PLATFORM_NATIVE_VIEW_MAKER_REQUEST_TYPE, "haylen.platform.NativeViewMaker.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_PLATFORM_NATIVE_VIEW_MAKER_REQUEST_TYPE) {
                static_cast<NativeViewMakerProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<NativeViewMakerProvider*>(self)->getKnownChains(), NativeViewMakerClient::kName, "make");
            const auto requestValue = NativeViewMakerClient::Request::fromC(*request);
            handed.pass();
            *result = static_cast<NativeViewMakerProvider*>(self)->make(requestValue, events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformNativeViewMakerTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewMakerTable table{.make = &NativeViewMakerProvider::makeEntry};
        return table;
    }
};

} // namespace haylen::platform
