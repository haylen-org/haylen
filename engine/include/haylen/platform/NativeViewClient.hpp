// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `64b1dd812b8e5692c6b2535cb4ad3526edc0586430e2aa19a221d29b5cd6e708`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.NativeView`, which calls the table of its provider. One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that.
class NativeViewClient final {
  public:
    // Where a view lies in one frame, in framebuffer pixels of the window.
    struct Frame {
        math::Rect2D rect{};
        math::Vec4 linear{};
        math::Vec2 translation{};
        math::Rect2D clip{};
        float clipRadius{};
        float opacity{};
        bool visible{};
        std::span<const HaylenRect> touchRegions{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewFrame toC(const Frame& value) noexcept {
            HaylenPlatformNativeViewFrame result{};
            result.header.type = HAYLEN_PLATFORM_NATIVE_VIEW_FRAME_TYPE;
            result.header.next = value.next;
            result.rect = core::ContractValues::toC(value.rect);
            result.linear = core::ContractValues::toC(value.linear);
            result.translation = core::ContractValues::toC(value.translation);
            result.clip = core::ContractValues::toC(value.clip);
            result.clipRadius = value.clipRadius;
            result.opacity = value.opacity;
            result.visible = value.visible;
            result.touchRegions = value.touchRegions.data();
            result.touchRegionsCount = value.touchRegions.size();
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenPlatformNativeViewFrame& value) noexcept {
            Frame result;
            result.rect = core::ContractValues::fromC(value.rect);
            result.linear = core::ContractValues::fromC(value.linear);
            result.translation = core::ContractValues::fromC(value.translation);
            result.clip = core::ContractValues::fromC(value.clip);
            result.clipRadius = value.clipRadius;
            result.opacity = value.opacity;
            result.visible = value.visible;
            result.touchRegions = value.touchRegionsCount == 0 ? std::span<const HaylenRect>() : std::span<const HaylenRect>(value.touchRegions, value.touchRegionsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeView";

    NativeViewClient() = default;
    explicit NativeViewClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void update(const NativeViewClient::Frame& frame) const {
        const HaylenPlatformNativeViewFrame frameValue = NativeViewClient::Frame::toC(frame);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &frameValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void setParams(std::string_view params) const noexcept {
        table->setParams(self, core::ContractValues::toC(params));
    }

    void focus() const noexcept {
        table->focus(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformNativeViewTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
