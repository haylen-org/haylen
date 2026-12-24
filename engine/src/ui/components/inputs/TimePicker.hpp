#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"
#include "ui/components/PopupField.hpp"

namespace haylen::ui {

class Painter;

// A field with a time of the day, written in the clock of the language of the catalog, that opens a grid of the hours over a grid of the minutes, with the periods before and after noon between them for a language whose clock counts twelve hours.
class TimePicker final : public Component {
  public:
    // The time that the person picked, written as `HH:MM` on a clock of twenty-four hours.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("TimePickerChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    static void describe(KindBuilder<TimePicker>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void completeProperties(const PropertyReader& reader) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    [[nodiscard]] float measureLeastWidth(Context& context) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // A cell of the grids: an hour, a period or a minute, with the minutes from midnight that a press picks, its text and where it lies.
    struct Cell {
        int minutes = 0;
        bool period = false;
        bool minute = false;
        math::Rect2D area;
    };

    static constexpr int kColumns = 6;
    static constexpr int kMinutesPerDay = 24 * 60;
    // The time of a cell or of the field alone, written at UTC since the time of a picker belongs to no day.
    static constexpr localization::FormatterClient::DateOptions kTimeOptions{.parts = localization::FormatterClient::DateParts::Time, .timeZone = localization::FormatterClient::TimeZone::Offset};

    // Reads a time written as `HH:MM` on a clock of twenty-four hours, or nothing for an empty text.
    [[nodiscard]] static std::optional<int> parse(const PropertyReader& reader, std::string_view text);

    // Follows the language, and reads the clock of the language and the names of its periods again when it changed.
    void followLanguage(Context& context);

    // Lays out the cells of the grids in the box, which `measureGrids` measures.
    void placeCells(Context& context, const math::Rect2D& box);
    [[nodiscard]] math::Vec2 measureGrids(Context& context) const;
    [[nodiscard]] int getChosenMinutes() const noexcept;
    [[nodiscard]] bool isChosen(const Cell& cell) const noexcept;
    void writeCell(std::string& out, const Cell& cell) const;

    // Follows the language and the time, and writes the text of the field and the names of the cells that screen readers read again when either changed.
    void followText(Context& context);

    // Draws the grids while they are open, and returns the cell that the person picked.
    [[nodiscard]] std::optional<Cell> drawGrids(Context& context);
    void paintGrids(Painter& painter, Context& context) const;
    void paintRing(Painter& painter, Context& context, const math::Rect2D& area, ItemStack::Id item) const;

    std::string value;
    TextValue placeholder;
    int minuteStep = 5;

    std::optional<int> time;

    Popup popup{"##clock"};
    PopupField field;

    // The text of the field and the names of the cells, with the language, the time and the step they were written for.
    std::string shownText;
    std::string textLanguage;
    std::optional<int> textTime;
    std::vector<std::string> cellNames;
    std::optional<std::string> clockLanguage;
    bool twelveHours = false;
    std::array<std::string, 2> periodNames;
    std::string namesLanguage;
    std::optional<int> namedTime;
    int namedStep = 0;

    // The cells of the open grids, with their items and what the pointer does to them.
    std::vector<Cell> cells;
    std::vector<ItemStack::Id> cellItems;
    std::vector<InteractionState> cellStates;
};

} // namespace haylen::ui
