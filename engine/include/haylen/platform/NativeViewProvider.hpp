// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d9047096a5d5d28381018f2535f705be735dd22a9890e0dd2cf477c032cf7360`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeView`, whose object fills the table of the contract with the functions of the class.
class NativeViewProvider {
  public:
    virtual ~NativeViewProvider() = default;

    NativeViewProvider(const NativeViewProvider&) = delete;
    NativeViewProvider& operator=(const NativeViewProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeViewClient getClient() noexcept {
        return NativeViewClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const NativeViewsClient::Frame& frame) = 0;
    virtual void setParams(std::string_view params) noexcept = 0;
    virtual void focus() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    NativeViewProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenPlatformNativeViewsFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, NativeViewClient::kName, "update", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_PLATFORM_NATIVE_VIEWS_FRAME_TYPE, "haylen.platform.NativeViews.Frame"}}}, [&] {
            core::ContractChain::requireKnown(frame->header.next, static_cast<NativeViewProvider*>(self)->getKnownChains(), NativeViewClient::kName, "update");
            static_cast<NativeViewProvider*>(self)->update(NativeViewsClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static void setParamsEntry(void* self, HaylenString params) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, NativeViewClient::kName, "setParams", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->setParams(core::ContractValues::fromC(params)); });
    }

    static void focusEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, NativeViewClient::kName, "focus", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->focus(); });
    }

    static void releaseEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, NativeViewClient::kName, "release", {}}, [&]() noexcept { static_cast<NativeViewProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformNativeViewTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeViewTable table{.update = &NativeViewProvider::updateEntry, .setParams = &NativeViewProvider::setParamsEntry, .focus = &NativeViewProvider::focusEntry, .release = &NativeViewProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
