// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `85f88157ceed9c87e9e1c0951a343d4af2fecdd834f8ac7d18145f2605fa7448`.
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
        static constexpr std::uint64_t kType = HAYLEN_VIEWPORT_VIEWPORT_MAPPING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.viewport.Viewport.Mapping";

        haylen::math::Vec2 framebufferSize{};
        haylen::math::Vec2 designSize{};
        ScalingPolicy scaling{};
        haylen::math::Rect2D pixelRect{};
        haylen::math::Rect2D visibleRect{};
        haylen::math::Rect2D safeRect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenViewportViewportMapping toC(const Mapping& value) noexcept {
            HaylenViewportViewportMapping result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.framebufferSize = haylen::core::ContractValues::toC(value.framebufferSize);
            result.designSize = haylen::core::ContractValues::toC(value.designSize);
            result.scaling = static_cast<std::uint32_t>(value.scaling);
            result.pixelRect = haylen::core::ContractValues::toC(value.pixelRect);
            result.visibleRect = haylen::core::ContractValues::toC(value.visibleRect);
            result.safeRect = haylen::core::ContractValues::toC(value.safeRect);
            return result;
        }
        [[nodiscard]] static Mapping fromC(const HaylenViewportViewportMapping& value) noexcept {
            Mapping result;
            result.framebufferSize = haylen::core::ContractValues::fromC(value.framebufferSize);
            result.designSize = haylen::core::ContractValues::fromC(value.designSize);
            result.scaling = static_cast<ScalingPolicy>(value.scaling);
            result.pixelRect = haylen::core::ContractValues::fromC(value.pixelRect);
            result.visibleRect = haylen::core::ContractValues::fromC(value.visibleRect);
            result.safeRect = haylen::core::ContractValues::fromC(value.safeRect);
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

    void setScaling(ScalingPolicy scaling) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setScaling(self, static_cast<std::uint32_t>(scaling), failure.getError());
        failure.check(code, kName, "setScaling");
    }

    void setDesignSize(haylen::math::Vec2 size) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setDesignSize(self, haylen::core::ContractValues::toC(size), failure.getError());
        failure.check(code, kName, "setDesignSize");
    }

    [[nodiscard]] haylen::math::Vec2 toDesign(haylen::math::Vec2 point) const noexcept {
        return haylen::core::ContractValues::fromC(table->toDesign(self, haylen::core::ContractValues::toC(point)));
    }

    [[nodiscard]] haylen::math::Vec2 toFramebuffer(haylen::math::Vec2 point) const noexcept {
        return haylen::core::ContractValues::fromC(table->toFramebuffer(self, haylen::core::ContractValues::toC(point)));
    }

  private:
    const HaylenViewportViewportTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::viewport
