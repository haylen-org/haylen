// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b3055966e29263c683acc5f3f720fd8fd4ddce2d83b7872fcab08e87c2e5ae23`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.NativeOverlay`, whose object fills the table of the contract with the functions of the class.
class NativeOverlayProvider {
  public:
    virtual ~NativeOverlayProvider() = default;

    NativeOverlayProvider(const NativeOverlayProvider&) = delete;
    NativeOverlayProvider& operator=(const NativeOverlayProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeOverlayClient getClient() noexcept {
        return NativeOverlayClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeOverlayProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeOverlayProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const NativeOverlayClient::Frame& frame) = 0;
    [[nodiscard]] virtual GpuSurface getSurface() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    NativeOverlayProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenPlatformNativeOverlayFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeOverlayClient::kName, "update", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_PLATFORM_NATIVE_OVERLAY_FRAME_TYPE, "haylen.platform.NativeOverlay.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<NativeOverlayProvider*>(self)->getKnownChains(), NativeOverlayClient::kName, "update");
            static_cast<NativeOverlayProvider*>(self)->update(NativeOverlayClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static void getSurfaceEntry(void* self, HaylenPlatformGpuSurface* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeOverlayClient::kName, "getSurface", {}}, [&]() noexcept { *result = GpuSurface::toC(static_cast<NativeOverlayProvider*>(self)->getSurface()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeOverlayClient::kName, "release", {}}, [&]() noexcept { static_cast<NativeOverlayProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformNativeOverlayTable& getTable() noexcept {
        static constexpr HaylenPlatformNativeOverlayTable table{.update = &NativeOverlayProvider::updateEntry, .getSurface = &NativeOverlayProvider::getSurfaceEntry, .release = &NativeOverlayProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
