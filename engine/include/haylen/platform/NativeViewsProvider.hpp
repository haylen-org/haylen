// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8b6ed2d1d399e4d5a60753659e99d1a32a36ac9e293cfe426450276475745193`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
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

    [[nodiscard]] virtual NativeViewsClient::Stacking getStacking() noexcept = 0;
    [[nodiscard]] virtual NativeOverlayClient openOverlay() = 0;
    [[nodiscard]] virtual NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) = 0;

  protected:
    NativeViewsProvider() = default;

  private:
    static uint32_t getStackingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "getStacking", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<NativeViewsProvider*>(self)->getStacking()); });
    }

    static HaylenResult openOverlayEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "openOverlay", {}}, [&] { *result = static_cast<NativeViewsProvider*>(self)->openOverlay().getObject(); });
    }

    static HaylenResult createEntry(void* self, HaylenCallback events, const HaylenPlatformNativeViewsOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeViewsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_NATIVE_VIEWS_OPTIONS_TYPE, "haylen.platform.NativeViews.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<NativeViewsProvider*>(self)->getKnownChains(), NativeViewsClient::kName, "create");
            *result = static_cast<NativeViewsProvider*>(self)->create(events, NativeViewsClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformNativeViewsTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewsTable table{.getStacking = &NativeViewsProvider::getStackingEntry, .openOverlay = &NativeViewsProvider::openOverlayEntry, .create = &NativeViewsProvider::createEntry};
        return table;
    }
};

} // namespace haylen::platform
