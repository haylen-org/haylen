#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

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
#include "ui/components/collections/ShownRows.hpp"

namespace haylen::ui {

// Rows of cells under a header. Columns with a width keep it and the others share the rest.
class Table final : public Component {
  public:
    // The row that the person chose.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("TableSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item");
        }
    };

    static void describe(KindBuilder<Table>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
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
    // Returns the width each column without a width of its own gets, an even share of what the others leave.
    [[nodiscard]] float getFlexibleWidth(float total) const;
    void addPart(Context& context, ItemStack::Id row, const Row& entry, const math::Rect2D& area) const;

    std::vector<Column> columns;
    std::vector<Row> rows;
    std::string selected;
    ShownRows shown;
};

} // namespace haylen::ui
