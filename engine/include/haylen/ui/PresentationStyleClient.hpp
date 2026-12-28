// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `36f46100213eec340f2d71cb5565ae620b8b354becefcffe22311ccc7ce65813`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.PresentationStyle`, which calls the table of its provider. How the presentations of a style lay out, look and move, which `haylen.ui.PresentationStyles` keeps by name, such as a panel that slides in from the end edge. The navigation reads the traits of the style once as it presents a screen, and in every frame that the presentation draws asks whether the style becomes another one on that frame, then asks the layout of the style it shows as.
class PresentationStyleClient final {
  public:
    // How the person drags the surface toward where it closes.
    enum class Drag : std::uint32_t {
        None,
        Down,
        Start,
        Detents,
    };

    // What every presentation of the style takes as it is presented.
    struct Traits {
        static constexpr std::uint64_t kType = HAYLEN_UI_PRESENTATION_STYLE_TRAITS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.PresentationStyle.Traits";

        std::string_view effect{};
        float duration{};
        bool modeless{};
        bool anchored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiPresentationStyleTraits toC(const Traits& value) noexcept {
            HaylenUiPresentationStyleTraits result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.effect = haylen::core::ContractValues::toC(value.effect);
            result.duration = value.duration;
            result.modeless = value.modeless;
            result.anchored = value.anchored;
            return result;
        }
        [[nodiscard]] static Traits fromC(const HaylenUiPresentationStyleTraits& value) noexcept {
            Traits result;
            result.effect = haylen::core::ContractValues::fromC(value.effect);
            result.duration = value.duration;
            result.modeless = value.modeless;
            result.anchored = value.anchored;
            result.next = value.header.next;
            return result;
        }
    };

    // What the layout of a presentation depends on, with the options of the presentation.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_UI_PRESENTATION_STYLE_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.PresentationStyle.Frame";

        haylen::math::Rect2D display{};
        haylen::math::Rect2D safe{};
        float pointsPerUnit{};
        float radius{};
        float contentHeight{};
        bool anchored{};
        haylen::math::Rect2D anchor{};
        bool rightToLeft{};
        bool compact{};
        float offset{};
        float top{};
        float highest{};
        float lowest{};
        bool modal{};
        float width{};
        float maxWidth{};
        float maxHeight{};
        bool grabber{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiPresentationStyleFrame toC(const Frame& value) noexcept {
            HaylenUiPresentationStyleFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.display = haylen::core::ContractValues::toC(value.display);
            result.safe = haylen::core::ContractValues::toC(value.safe);
            result.pointsPerUnit = value.pointsPerUnit;
            result.radius = value.radius;
            result.contentHeight = value.contentHeight;
            result.anchored = value.anchored;
            result.anchor = haylen::core::ContractValues::toC(value.anchor);
            result.rightToLeft = value.rightToLeft;
            result.compact = value.compact;
            result.offset = value.offset;
            result.top = value.top;
            result.highest = value.highest;
            result.lowest = value.lowest;
            result.modal = value.modal;
            result.width = value.width;
            result.maxWidth = value.maxWidth;
            result.maxHeight = value.maxHeight;
            result.grabber = value.grabber;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenUiPresentationStyleFrame& value) noexcept {
            Frame result;
            result.display = haylen::core::ContractValues::fromC(value.display);
            result.safe = haylen::core::ContractValues::fromC(value.safe);
            result.pointsPerUnit = value.pointsPerUnit;
            result.radius = value.radius;
            result.contentHeight = value.contentHeight;
            result.anchored = value.anchored;
            result.anchor = haylen::core::ContractValues::fromC(value.anchor);
            result.rightToLeft = value.rightToLeft;
            result.compact = value.compact;
            result.offset = value.offset;
            result.top = value.top;
            result.highest = value.highest;
            result.lowest = value.lowest;
            result.modal = value.modal;
            result.width = value.width;
            result.maxWidth = value.maxWidth;
            result.maxHeight = value.maxHeight;
            result.grabber = value.grabber;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a presentation lays out its screen and how it looks.
    struct Layout {
        static constexpr std::uint64_t kType = HAYLEN_UI_PRESENTATION_STYLE_LAYOUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.PresentationStyle.Layout";

        haylen::math::Rect2D area{};
        haylen::math::Rect2D surface{};
        haylen::math::Vec4 radii{};
        haylen::math::Rect2D grabber{};
        bool arrow{};
        haylen::math::Vec2 arrowTip{};
        bool arrowUp{};
        float behindScale{};
        bool backdrop{};
        bool shadow{};
        bool background{};
        PresentationStyleClient::Drag drag{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiPresentationStyleLayout toC(const Layout& value) noexcept {
            HaylenUiPresentationStyleLayout result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.area = haylen::core::ContractValues::toC(value.area);
            result.surface = haylen::core::ContractValues::toC(value.surface);
            result.radii = haylen::core::ContractValues::toC(value.radii);
            result.grabber = haylen::core::ContractValues::toC(value.grabber);
            result.arrow = value.arrow;
            result.arrowTip = haylen::core::ContractValues::toC(value.arrowTip);
            result.arrowUp = value.arrowUp;
            result.behindScale = value.behindScale;
            result.backdrop = value.backdrop;
            result.shadow = value.shadow;
            result.background = value.background;
            result.drag = static_cast<std::uint32_t>(value.drag);
            return result;
        }
        [[nodiscard]] static Layout fromC(const HaylenUiPresentationStyleLayout& value) noexcept {
            Layout result;
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.surface = haylen::core::ContractValues::fromC(value.surface);
            result.radii = haylen::core::ContractValues::fromC(value.radii);
            result.grabber = haylen::core::ContractValues::fromC(value.grabber);
            result.arrow = value.arrow;
            result.arrowTip = haylen::core::ContractValues::fromC(value.arrowTip);
            result.arrowUp = value.arrowUp;
            result.behindScale = value.behindScale;
            result.backdrop = value.backdrop;
            result.shadow = value.shadow;
            result.background = value.background;
            result.drag = static_cast<PresentationStyleClient::Drag>(value.drag);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.PresentationStyle";

    PresentationStyleClient() = default;
    explicit PresentationStyleClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiPresentationStyleTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->describe == nullptr) {
            return "the function \"describe\"";
        }
        if (table->layout == nullptr) {
            return "the function \"layout\"";
        }
        return {};
    }

    [[nodiscard]] PresentationStyleClient::Traits describe() const {
        HaylenUiPresentationStyleTraits result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, &result, failure.getError());
        failure.check(code, kName, "describe");
        return PresentationStyleClient::Traits::fromC(result);
    }

    [[nodiscard]] std::string_view adapt(const PresentationStyleClient::Frame& frame) const {
        if (table->adapt == nullptr) {
            return {};
        }
        const HaylenUiPresentationStyleFrame frameValue = PresentationStyleClient::Frame::toC(frame);
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->adapt(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "adapt");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] PresentationStyleClient::Layout layout(const PresentationStyleClient::Frame& frame) const {
        const HaylenUiPresentationStyleFrame frameValue = PresentationStyleClient::Frame::toC(frame);
        HaylenUiPresentationStyleLayout result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->layout(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "layout");
        return PresentationStyleClient::Layout::fromC(result);
    }

  private:
    const HaylenUiPresentationStyleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::PresentationStyleClient::Drag> : EnumTable<haylen::ui::PresentationStyleClient::Drag> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"down", Value::Down}, {"start", Value::Start}, {"detents", Value::Detents}}};
};

} // namespace haylen::core
