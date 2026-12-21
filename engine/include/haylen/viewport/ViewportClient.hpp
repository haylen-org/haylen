// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `916dbf5d38948ace8cd5ef23769a24d0a21e6e57939d3c91621b5cd3d3a93a87`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenViewport.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"

namespace haylen::viewport {

// The client of the service `haylen.viewport.Viewport`, which calls the table of its provider. Maps the design space of the app onto the framebuffer of its window, again at the start of every frame and whenever the scaling, the design size or the safe area changes.
class ViewportClient final {
  public:
    // How the design space maps onto the framebuffer now.
    struct Mapping {
        math::Vec2 framebufferSize{};
        math::Vec2 designSize{};
        ScalingPolicy scaling{};
        math::Rect2D pixelRect{};
        math::Rect2D visibleRect{};
        math::Rect2D safeRect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenViewportViewportMapping toC(const Mapping& value) noexcept {
            HaylenViewportViewportMapping result{};
            result.header.type = HAYLEN_VIEWPORT_VIEWPORT_MAPPING_TYPE;
            result.header.next = value.next;
            result.framebufferSize = core::ContractValues::toC(value.framebufferSize);
            result.designSize = core::ContractValues::toC(value.designSize);
            result.scaling = static_cast<std::uint32_t>(value.scaling);
            result.pixelRect = core::ContractValues::toC(value.pixelRect);
            result.visibleRect = core::ContractValues::toC(value.visibleRect);
            result.safeRect = core::ContractValues::toC(value.safeRect);
            return result;
        }
        [[nodiscard]] static Mapping fromC(const HaylenViewportViewportMapping& value) noexcept {
            Mapping result;
            result.framebufferSize = core::ContractValues::fromC(value.framebufferSize);
            result.designSize = core::ContractValues::fromC(value.designSize);
            result.scaling = static_cast<ScalingPolicy>(value.scaling);
            result.pixelRect = core::ContractValues::fromC(value.pixelRect);
            result.visibleRect = core::ContractValues::fromC(value.visibleRect);
            result.safeRect = core::ContractValues::fromC(value.safeRect);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.viewport.Viewport";

    ViewportClient() = default;
    explicit ViewportClient(HaylenObject object) noexcept : table(static_cast<const HaylenViewportViewportTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] ViewportClient::Mapping getMapping() const noexcept {
        HaylenViewportViewportMapping result{};
        table->getMapping(self, &result);
        return ViewportClient::Mapping::fromC(result);
    }

    void setScaling(ScalingPolicy scaling) const noexcept {
        table->setScaling(self, static_cast<std::uint32_t>(scaling));
    }

    void setDesignSize(math::Vec2 size) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDesignSize(self, core::ContractValues::toC(size), failure.getError());
        failure.check(code, kName, "setDesignSize");
    }

    [[nodiscard]] math::Vec2 toDesign(math::Vec2 point) const noexcept {
        return core::ContractValues::fromC(table->toDesign(self, core::ContractValues::toC(point)));
    }

    [[nodiscard]] math::Vec2 toFramebuffer(math::Vec2 point) const noexcept {
        return core::ContractValues::fromC(table->toFramebuffer(self, core::ContractValues::toC(point)));
    }

  private:
    const HaylenViewportViewportTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::viewport
