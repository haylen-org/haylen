// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `4f86bbe62669f48cb6669ff99b482bca13403ca42007ca1ed98dbca1535e7c77`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.GuiAnchor`, which calls the table of its provider. Places a GUI on the screen in every frame from something the UI knows nothing of, such as a point of a world that a camera sees or a place on a map. The function `setAnchor` of `haylen.ui.Guis` gives one to a GUI.
class GuiAnchorClient final {
  public:
    // What the UI knows of the frame.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_UI_GUI_ANCHOR_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.GuiAnchor.Frame";

        haylen::math::Rect2D display{};
        haylen::math::Rect2D safe{};
        std::uint64_t number{};
        float seconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiGuiAnchorFrame toC(const Frame& value) noexcept {
            HaylenUiGuiAnchorFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.display = haylen::core::ContractValues::toC(value.display);
            result.safe = haylen::core::ContractValues::toC(value.safe);
            result.number = value.number;
            result.seconds = value.seconds;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenUiGuiAnchorFrame& value) noexcept {
            Frame result;
            result.display = haylen::core::ContractValues::fromC(value.display);
            result.safe = haylen::core::ContractValues::fromC(value.safe);
            result.number = value.number;
            result.seconds = value.seconds;
            result.next = value.header.next;
            return result;
        }
    };

    // A line with a dot at its end from the pivot of the GUI to a point, such as the part that a label above it names, which the UI draws under the GUI while the GUI shows by its point.
    struct Leader {
        static constexpr std::uint64_t kType = HAYLEN_UI_GUI_ANCHOR_LEADER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.GuiAnchor.Leader";

        haylen::math::Vec2 point{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        float width{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiGuiAnchorLeader toC(const Leader& value) noexcept {
            HaylenUiGuiAnchorLeader result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.color = haylen::core::ContractValues::toC(value.color);
            result.width = value.width;
            return result;
        }
        [[nodiscard]] static Leader fromC(const HaylenUiGuiAnchorLeader& value) noexcept {
            Leader result;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.width = value.width;
            result.next = value.header.next;
            return result;
        }
    };

    // Where the GUI goes in the frame. Every field counts, so a GUI at its own size has a scale and an opacity of 1.
    struct Spot {
        static constexpr std::uint64_t kType = HAYLEN_UI_GUI_ANCHOR_SPOT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.GuiAnchor.Spot";

        bool visible{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 pivot{};
        float scale{};
        float opacity{};
        float distance{};
        bool clampToScreen{};
        bool arrow{};
        haylen::math::Rect2D area{};
        bool moving{};
        GuiAnchorClient::Leader leader{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiGuiAnchorSpot toC(const Spot& value) noexcept {
            HaylenUiGuiAnchorSpot result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.visible = value.visible;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.pivot = haylen::core::ContractValues::toC(value.pivot);
            result.scale = value.scale;
            result.opacity = value.opacity;
            result.distance = value.distance;
            result.clampToScreen = value.clampToScreen;
            result.arrow = value.arrow;
            result.area = haylen::core::ContractValues::toC(value.area);
            result.moving = value.moving;
            result.leader = GuiAnchorClient::Leader::toC(value.leader);
            return result;
        }
        [[nodiscard]] static Spot fromC(const HaylenUiGuiAnchorSpot& value) noexcept {
            Spot result;
            result.visible = value.visible;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.pivot = haylen::core::ContractValues::fromC(value.pivot);
            result.scale = value.scale;
            result.opacity = value.opacity;
            result.distance = value.distance;
            result.clampToScreen = value.clampToScreen;
            result.arrow = value.arrow;
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.moving = value.moving;
            result.leader = GuiAnchorClient::Leader::fromC(value.leader);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.GuiAnchor";

    GuiAnchorClient() = default;
    explicit GuiAnchorClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiGuiAnchorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->locate == nullptr) {
            return "the function \"locate\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] GuiAnchorClient::Spot locate(const GuiAnchorClient::Frame& frame) const {
        const HaylenUiGuiAnchorFrame frameValue = GuiAnchorClient::Frame::toC(frame);
        HaylenUiGuiAnchorSpot result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->locate(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "locate");
        return GuiAnchorClient::Spot::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenUiGuiAnchorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
