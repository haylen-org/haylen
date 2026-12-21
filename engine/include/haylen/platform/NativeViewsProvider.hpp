// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `a3d06f031883a5be202399e8b1043d0cb7b0f696a21a02ade25260177dc11389`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeViews`, whose object fills the table of the contract with the functions of the class.
class NativeViewsProvider {
  public:
    virtual ~NativeViewsProvider() = default;

    NativeViewsProvider(const NativeViewsProvider&) = delete;
    NativeViewsProvider& operator=(const NativeViewsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewsClient getClient() noexcept {
        return NativeViewsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) = 0;

  protected:
    NativeViewsProvider() = default;

  private:
    static HaylenResult createEntry(void* self, HaylenCallback events, const HaylenPlatformNativeViewsOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE, "haylen.platform.NativeViews.Options"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<NativeViewsProvider*>(self)->getKnownChains(), NativeViewsClient::kName, "create");
            *result = static_cast<NativeViewsProvider*>(self)->create(events, NativeViewsClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformNativeViewsTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewsTable table{.create = &NativeViewsProvider::createEntry};
        return table;
    }
};

} // namespace haylen::platform
