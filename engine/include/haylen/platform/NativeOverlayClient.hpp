// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `38a0b202919fb7c6e422f2a7fe1c3ecc90283c93e80a355a6121810423a88245`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/GpuSurface.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.NativeOverlay`, which calls the table of its provider. One overlay of `haylen.platform.NativeViews`, a transparent surface that the platform stacks right over the native view of its layer and that the GPU device of the app draws the content of the GUI over that view into. The engine drives it on the frame thread, and the one who opened it lets it go once with `release`, after the GPU device let go of its surface.
class NativeOverlayClient final {
  public:
    // Where an overlay lies in one frame.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_OVERLAY_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeOverlay.Frame";

        haylen::math::Rect2D rect{};
        std::uint32_t layer{};
        bool visible{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeOverlayFrame toC(const Frame& value) noexcept {
            HaylenPlatformNativeOverlayFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.rect = haylen::core::ContractValues::toC(value.rect);
            result.layer = value.layer;
            result.visible = value.visible;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformNativeOverlayFrame& value) noexcept {
            Frame result;
            result.rect = haylen::core::ContractValues::fromC(value.rect);
            result.layer = value.layer;
            result.visible = value.visible;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeOverlay";

    NativeOverlayClient() = default;
    explicit NativeOverlayClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeOverlayTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->update == nullptr) {
            return "the function \"update\"";
        }
        if (table->getSurface == nullptr) {
            return "the function \"getSurface\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void update(const NativeOverlayClient::Frame& frame) const {
        const HaylenPlatformNativeOverlayFrame frameValue = NativeOverlayClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &frameValue, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] GpuSurface getSurface() const noexcept {
        HaylenPlatformGpuSurface result{};
        table->getSurface(self, &result);
        return GpuSurface::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPlatformNativeOverlayTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
