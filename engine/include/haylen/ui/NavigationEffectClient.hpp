// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `cf160971bff3770eb3d047e90d61f0388d634276332363e97bb95683c50b917c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.NavigationEffect`, which calls the table of its provider. How a screen of the navigation looks at a point of its transition, which `haylen.ui.NavigationEffects` keeps by name, such as an effect that flips the screens like cards. The navigation asks it in every frame of a transition for each screen that comes or goes, and draws the screen, with the surface of its presentation, moved by the offset of the pose and scaled around its center, faded and tinted by the rest of it.
class NavigationEffectClient final {
  public:
    // Where a screen stands in its transition.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_EFFECT_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.NavigationEffect.Frame";

        float distance{};
        haylen::math::Vec2 across{};
        float below{};
        bool above{};
        bool reducedMotion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationEffectFrame toC(const Frame& value) noexcept {
            HaylenUiNavigationEffectFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.distance = value.distance;
            result.across = haylen::core::ContractValues::toC(value.across);
            result.below = value.below;
            result.above = value.above;
            result.reducedMotion = value.reducedMotion;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenUiNavigationEffectFrame& value) noexcept {
            Frame result;
            result.distance = value.distance;
            result.across = haylen::core::ContractValues::fromC(value.across);
            result.below = value.below;
            result.above = value.above;
            result.reducedMotion = value.reducedMotion;
            result.next = value.header.next;
            return result;
        }
    };

    // How the screen draws. Every field counts, so the pose of a screen where it rests has no offset, a scale of 1 on both axes, an opacity of 1 and a white tint.
    struct Pose {
        static constexpr std::uint64_t kType = HAYLEN_UI_NAVIGATION_EFFECT_POSE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.NavigationEffect.Pose";

        haylen::math::Vec2 offset{};
        haylen::math::Vec2 scale{};
        float opacity{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiNavigationEffectPose toC(const Pose& value) noexcept {
            HaylenUiNavigationEffectPose result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.scale = haylen::core::ContractValues::toC(value.scale);
            result.opacity = value.opacity;
            result.tint = haylen::core::ContractValues::toC(value.tint);
            return result;
        }
        [[nodiscard]] static Pose fromC(const HaylenUiNavigationEffectPose& value) noexcept {
            Pose result;
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.scale = haylen::core::ContractValues::fromC(value.scale);
            result.opacity = value.opacity;
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.NavigationEffect";

    NavigationEffectClient() = default;
    explicit NavigationEffectClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiNavigationEffectTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->pose == nullptr) {
            return "the function \"pose\"";
        }
        return {};
    }

    [[nodiscard]] NavigationEffectClient::Pose pose(const NavigationEffectClient::Frame& frame) const {
        const HaylenUiNavigationEffectFrame frameValue = NavigationEffectClient::Frame::toC(frame);
        HaylenUiNavigationEffectPose result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pose(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "pose");
        return NavigationEffectClient::Pose::fromC(result);
    }

  private:
    const HaylenUiNavigationEffectTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
