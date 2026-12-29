#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/SidewaysScroll.hpp"
#include "ui/components/collections/RowWindow.hpp"
#include "ui/components/collections/ShownRows.hpp"

namespace haylen::ui {

// Rows of cells under a header. Columns with a width keep it, which grows with the text scale, and the others share the rest, no narrower than their titles. Columns that do not fit the table scroll sideways.
class Table final : public Component {
  public:
    // The row that the person chose and how many quick clicks in one place chose it, 2 for a double click.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;
        int clicks = 1;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("TableSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item").field<&Selected::clicks>("clicks");
        }
    };

    static void describe(KindBuilder<Table>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

    // Left and right scroll a table sideways while its columns go on that way.
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return sideways.canMove(direction);
    }

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // What the sum of the widths of columns that fit may pass the table by, which rounding leaves.
    static constexpr double kFitSlack = 0.5;

    struct Column {
        TextValue text;
        std::optional<float> width;
        Alignment align = Alignment::Start;
    };

    struct Row {
        std::string id;
        std::vector<TextValue> cells;
    };

    void readColumns(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeColumns(std::string_view name) const;
    void readRows(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeRows(std::string_view name) const;
    [[nodiscard]] float measureWidth(Context& context) const;
    [[nodiscard]] float measureTitle(Context& context, const Column& column) const;
    // Gives every column its width in a table of a width and returns the sum of them, which is longer than the table while its columns do not fit.
    float placeColumns(Context& context, float total);
    void followSideways(Context& context, const math::Rect2D& bounds);
    void drawRow(Context& context, std::size_t index, const math::Rect2D& area);
    void addPart(Context& context, ItemStack::Id row, const Row& entry, const math::Rect2D& area) const;

    std::vector<Column> columns;
    std::vector<Row> rows;
    std::string selected;
    ShownRows shown;
    RowWindow window;

    // The widths of the columns as the table drew last, the least widths of those that share the rest, and the scroll of columns that do not fit with the offset that the paint holds.
    std::vector<float> widths;
    std::vector<float> minimums;
    SidewaysScroll sideways;
    float paintedOffset = 0.0F;
};

} // namespace haylen::ui
