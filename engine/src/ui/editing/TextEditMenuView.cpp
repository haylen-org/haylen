#include "ui/editing/TextEditMenuView.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

TextEditMenuView::TextEditMenuView(Context& drawingContext, GuiLayer& pointerLayer, TextSession& textSession) : context(drawingContext), layer(pointerLayer), session(textSession), surface(std::make_shared<PointerRegion>()) {
    for (std::shared_ptr<PointerRegion>& region : regions) {
        region = std::make_shared<PointerRegion>();
        region->setInterest({.tap = true});
    }
}

// The menu draws with the surface, the rows and the highlight of the other menus of the UI, and a screen reader reaches each command as a button. It draws in a pane of its own right over the pane of its field, so it lies over the window, the sheet or the popup that holds the field, while its shadow crosses the frame that takes the pointer.
void TextEditMenuView::draw(const math::Rect2D& screen) {
    const std::optional<TextSession::EditMenu>& shown = session.getEditMenu();
    if (!shown) {
        return;
    }

    const TextSession::EditMenu& menu = *shown;
    const float padding = context.getMetric(Theme::Metric::MenuPadding);
    const float rowPadding = context.getMetric(Theme::Metric::RowPadding);
    const float height = context.getMetric(Theme::Metric::ListRowHeight) * 0.75F;
    std::array<float, kTexts.size()> widths{};
    float total = 0.0F;
    float widest = 0.0F;
    for (std::size_t index = 0; index < menu.commands.size(); ++index) {
        const std::string_view label = context.getText(kTexts[static_cast<std::size_t>(menu.commands[index])]);
        widths[index] = Typography::measure(context, Theme::Font::Body, label).x + rowPadding * 2.0F;
        total += widths[index];
        widest = std::max(widest, widths[index]);
    }

    const auto count = static_cast<float>(menu.commands.size());
    const math::Vec2 content = menu.atPoint ? math::Vec2{widest, height * count} : math::Vec2{total, height};
    const math::Rect2D frame = place(screen, content + math::Vec2{padding * 2.0F, padding * 2.0F}, menu);
    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    const std::array<float, 4> rowRadii = Surfaces::getRadii(Surfaces::getInnerRadius(radius, padding));
    context.beginPane({.id = Panes::makeId("textEditMenu"), .area = frame, .clip = context.getBackend().getDisplayRect(), .over = session.getFieldPane()});
    layer.showRegion(surface, frame, context.getPointerPane());
    surface->getState().settle();
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Surfaces::drawShadow(painter, context, frame, radius);
    Surfaces::draw(painter, context, Theme::Surface::Menu, frame, context.getColor(Theme::Color::Raised), context.getColor(Theme::Color::Border), radius);

    // A row runs in the direction of the UI and keeps a line between its commands.
    std::optional<platform::TextInput::EditCommand> picked;
    float along = 0.0F;
    for (std::size_t index = 0; index < menu.commands.size(); ++index) {
        const platform::TextInput::EditCommand command = menu.commands[index];
        const EngineTexts::Id text = kTexts[static_cast<std::size_t>(command)];
        const std::string_view label = context.getText(text);
        const math::Vec2 start{frame.x + padding, frame.y + padding};
        const math::Rect2D laid = menu.atPoint ? math::Rect2D{start.x, start.y + height * static_cast<float>(index), widest, height} : math::Rect2D{start.x + along, start.y, widths[index], height};
        const math::Rect2D item = context.mirror(laid, frame);
        along += widths[index];

        const Widgets::Interaction state = Widgets::interactRegion(context, layer, regions[static_cast<std::size_t>(command)], item, context.getId(core::EnumNames<EngineTexts::Id>::name(text)));
        context.getAccessibility().addButton(context, state.id, item, label);
        ListRow::paintHighlight(painter, context, item, state.state, false, rowRadii);
        Typography::drawAligned(painter, context, Theme::Font::Body, item, context.getColor(Theme::Color::Text), label, Alignment::Center);
        if (!menu.atPoint && index > 0) {
            const float edge = context.isRightToLeft() ? item.getRight() : item.x;
            Widgets::line(painter, {edge, item.y + height * 0.25F}, {edge, item.getBottom() - height * 0.25F}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));
        }

        if (state.clicked || context.getAccessibility().takePress(state.id)) {
            picked = command;
        }
    }

    context.play(list);
    context.endPane();
    session.setEditMenuArea(frame);
    if (!picked) {
        return;
    }

    const ItemStack::Id field = menu.field;
    context.playSound(Theme::Sound::Press);
    session.closeEditMenu();
    context.getBackend().runEditCommand(field, *picked);
}

math::Rect2D TextEditMenuView::place(const math::Rect2D& screen, math::Vec2 size, const TextSession::EditMenu& menu) const {
    const math::Rect2D& target = menu.target;
    math::Vec2 corner;
    if (menu.atPoint) {
        const bool toLeft = context.isRightToLeft() ? target.x - size.x >= screen.x : target.x + size.x > screen.getRight();
        corner.x = toLeft ? target.x - size.x : target.x;
        corner.y = target.y + size.y > screen.getBottom() ? target.y - size.y : target.y;
    } else {
        const float gap = context.getMetric(Theme::Metric::ItemSpacing);
        corner.x = target.getCenter().x - size.x * 0.5F;
        corner.y = target.y - gap - size.y;
        if (corner.y < screen.y) {
            corner.y = target.getBottom() + gap;
        }
    }

    corner.x = std::clamp(corner.x, screen.x, std::max(screen.x, screen.getRight() - size.x));
    corner.y = std::clamp(corner.y, screen.y, std::max(screen.y, screen.getBottom() - size.y));
    return {corner.x, corner.y, size.x, size.y};
}

} // namespace haylen::ui
