#include "ui/components/collections/GridCollection.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include <imgui.h>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

GridCollection::GridCollection(bool sorting, bool indenting) : sorts(sorting), indents(indenting) {}

void GridCollection::readColumns(PropertyReader& reader, std::string_view name, Invalidation what) {
    columns.read(reader, name, what, sorts);
}

core::Json GridCollection::writeColumns(std::string_view) const {
    return columns.write(sorts);
}

// New columns give the collection the type of their rows.
void GridCollection::completeProperties(const PropertyReader& reader) {
    Collection::completeProperties(reader);
    if (columns.size() == 0) {
        reader.fail("columns", "must hold at least one column");
    }

    if (reader.has("columns")) {
        setTypes(columns.buildTypes(indents));
    }
}

math::Vec2 GridCollection::measureContent(LayoutContext& layoutPass, const Constraints& constraints) {
    const math::Vec2 shown = Collection::measureContent(layoutPass, constraints);
    return {shown.x, shown.y + GridColumns::getHeaderHeight(layoutPass.getContext())};
}

void GridCollection::arrangeContent(LayoutContext& layoutPass, const math::Rect& bounds) {
    const float header = std::min(bounds.height, GridColumns::getHeaderHeight(layoutPass.getContext()));
    Collection::arrangeContent(layoutPass, {bounds.x, bounds.y + header, bounds.width, bounds.height - header});
}

// The header draws before the rows, so its titles come first in the order of the focus, and the rows take the rest of the grid. A scroll bar that comes or goes as the rows draw moves the titles from the next frame, as it moves the cells.
void GridCollection::render(Context& context, const math::Rect& bounds) {
    const math::Rect header = getHeader(context, bounds);
    drawHeader(context, header);
    Collection::render(context, {bounds.x, header.getBottom(), bounds.width, bounds.getBottom() - header.getBottom()});

    const math::Rect next = getHeader(context, bounds).translated(-bounds.getMin());
    if (next != paintedHeader) {
        invalidatePaint();
    }
}

math::Rect GridCollection::getHeader(Context& context, const math::Rect& content) const {
    const math::Rect span = getCellSpan(context, content);
    return {span.x, content.y, span.width, std::min(content.height, GridColumns::getHeaderHeight(context))};
}

// A sortable title is a button, which screen readers read as selected while the rows are sorted by its column, and any other title reads as a heading.
void GridCollection::drawHeader(Context& context, const math::Rect& header) {
    AccessibilityTree& accessibility = context.getAccessibility();
    const std::optional<Sort> sort = getSort();
    pendingStates.assign(columns.size(), InteractionState{});
    for (std::size_t column = 0; column < columns.size(); ++column) {
        const GridColumns::Column& entry = columns.get(column);
        const math::Rect area = columns.getColumn(context, column, header);
        ImGui::PushID(entry.key.data(), entry.key.data() + entry.key.size());
        if (!entry.sortable) {
            if (accessibility.isEnabled()) {
                accessibility.addElement(context, ImGui::GetID("##title"), area, platform::AccessibilityElement::Role::Heading, context.getText(entry.text));
            }

            ImGui::PopID();
            continue;
        }

        const Widgets::Interaction state = ListRow::interact(context, area);
        if (accessibility.isEnabled()) {
            const std::uint8_t states = sort && sort->column == column ? platform::AccessibilityElement::Selected : 0;
            accessibility.addPart(context, state.id, area, platform::AccessibilityElement::Role::Button, context.getText(entry.text), states);
        }

        ImGui::PopID();
        pendingStates[column] = state.state;

        if (state.clicked) {
            context.playSound(Theme::Sound::Press);
            sortBy(context, column);
        }
    }

    if (pendingStates != headerStates) {
        std::swap(pendingStates, headerStates);
        invalidateHighlight();
    }
}

void GridCollection::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& content = paintContext.getContent();
    const math::Rect header = getHeader(context, content);
    paintedHeader = header.translated(-content.getMin());
    Surfaces::drawBox(painter, context, {content.x, header.y, content.width, header.height}, getPartStyle("header"));

    const std::optional<Sort> sort = getSort();
    columns.paintHeader(painter, context, header, sort ? std::optional<std::size_t>(sort->column) : std::nullopt, sort && sort->descending);
}

void GridCollection::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    columns.paintHeaderHighlight(painter, context, getHeader(context, paintContext.getContent()), headerStates);
}

} // namespace haylen::ui
