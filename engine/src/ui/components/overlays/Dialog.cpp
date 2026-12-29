#include "ui/components/overlays/Dialog.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Dialog::describe(KindBuilder<Dialog>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Dialog").parts({"surface", "title", "message", "button"}).event<Answered>();
    builder.property<&Dialog::title>("title", {.invalidation = measured});
    builder.property<&Dialog::message>("message", {.invalidation = measured});
    builder.property<&Dialog::glass>("glass", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
    builder.custom<&Dialog::readButtons, &Dialog::writeButtons>("buttons", {.invalidation = measured});
}

// The card keeps a margin inside the room it has and inside the safe area, and its content scrolls only when it is taller than that, which the sizes of the card decide rather than its edges, whose fractions round differently.
math::Vec2 Dialog::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const float margin = context.getMetric(Theme::Metric::PanelPadding);
    const math::Insets padding = getCardPadding(context);
    const float width = std::max(0.0F, std::min(context.getMetric(Theme::Metric::DialogWidth), availableWidth - margin * 2.0F));
    const float content = getContentHeight(layout, width - padding.getHorizontal()) + padding.getVertical();
    const float room = std::max(0.0F, context.getBackend().getLiftedSafeRect().height - margin * 2.0F);
    return {width, std::min(content, room)};
}

// The title, the message and the children stack down the column inside the padding from the top of the body, which the scroll of the body moves as it draws.
void Dialog::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const math::Insets padding = getCardPadding(context);

    // The frame draws its title and clips its body from its rounded edges, so the children lie at their places in the same frame.
    const math::Rect2D inner = layout.roundEdges(bounds).inset(padding);
    const float content = getContentHeight(layout, bounds.width - padding.getHorizontal()) + padding.getVertical();
    overflowing = content > bounds.height + 0.5F;

    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    float y = inner.y;
    if (!context.getText(title).empty()) {
        y += getTitleHeight(context, inner.width) + spacing;
    }

    if (!context.getText(message).empty()) {
        y += getMessageHeight(context, inner.width) + spacing;
    }

    for (Component* child : getLayoutChildren()) {
        const math::Vec2 size = child->measure(layout, Constraints::forWidth(inner.width));
        child->arrange(layout, {inner.x, y, inner.width, size.y});
        y += size.y + spacing;
    }
}

void Dialog::render(Context& context, const math::Rect2D& bounds) {
    drawContent(context, bounds, getCardPadding(context));
}

// Glass shows what lies behind it, which a shadow under it would darken. The surfaces of the answers, which follow the pointer, lie between the card and their labels, and only a link paints its label in the state of the pointer.
void Dialog::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getBounds();
    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    if (glass) {
        Surfaces::drawGlass(painter, context, bounds, context.getColor(Theme::Color::Border), radius);
    } else {
        Surfaces::drawShadow(painter, context, bounds, radius);
        Surfaces::draw(painter, context, Theme::Surface::Dialog, bounds, context.getColor(Theme::Color::Panel), context.getColor(Theme::Color::Border), radius);
    }

    painter.drawLayer(PaintLayer::Highlight);
    for (const Answer& button : buttons) {
        if (button.variant != Widgets::ButtonVariant::Link) {
            Widgets::paintButtonLabel(painter, context, button.place.translated(paintContext.getContent().getMin()), context.getText(button.text), nullptr, button.variant, {}, {}, button.state, Widgets::getButtonTextColor(context, button.variant, button.state));
        }
    }
}

void Dialog::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Vec2 corner = paintContext.getContent().getMin();
    for (const Answer& button : buttons) {
        const math::Rect2D place = button.place.translated(corner);
        Widgets::paintButtonSurface(painter, context, place, button.variant, false, button.state);
        if (button.variant == Widgets::ButtonVariant::Link) {
            Widgets::paintButtonLabel(painter, context, place, context.getText(button.text), nullptr, button.variant, {}, {}, button.state, Widgets::getButtonTextColor(context, button.variant, button.state));
        }
    }
}

void Dialog::readButtons(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    std::vector<Answer> parsed;
    std::set<std::string, std::less<>> ids;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string()) {
            reader.fail(name, "must hold objects with an id");
        }

        core::JsonValidator::requireKnownKeys(entry, {"id", "text", "variant"}, "\"dialog.buttons\"");
        Answer button{.id = entry.at("id").get<std::string>()};
        if (!ids.insert(button.id).second) {
            reader.fail(name, "uses the id \"" + button.id + "\" more than once");
        }

        if (const auto text = entry.find("text"); text != entry.end()) {
            button.text = TextValue::fromJson(*text, "dialog.buttons.text");
        }

        if (const auto variant = entry.find("variant"); variant != entry.end()) {
            const auto found = std::ranges::find_if(core::EnumNames<Widgets::ButtonVariant>::kNames, [&](const auto& choice) { return variant->is_string() && variant->get_ref<const std::string&>() == choice.first; });
            if (found == core::EnumNames<Widgets::ButtonVariant>::kNames.end()) {
                reader.fail(name, "has a variant other than \"default\", \"primary\", \"destructive\", \"toolbar\", \"icon\" or \"link\"");
            }

            button.variant = found->second;
        }

        parsed.push_back(std::move(button));
    }

    buttons = std::move(parsed);
}

core::Json Dialog::writeButtons(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Answer& button : buttons) {
        core::Json variant = PropertyWriter::toChoice(button.variant);
        core::Json entry{{"id", button.id}, {"text", PropertyWriter::toJson(button.text)}, {"variant", std::move(variant)}};
        list.push_back(std::move(entry));
    }

    return list;
}

math::Insets Dialog::getContentPadding(Context& context) const {
    return getStylePadding() + getCardPadding(context);
}

math::Insets Dialog::getCardPadding(Context& context) {
    const math::Insets image = Surfaces::getPadding(context, Theme::Surface::Dialog);
    const float panel = context.getMetric(Theme::Metric::PanelPadding);
    return {image.left + panel, image.top + panel, image.right + panel, image.bottom + panel};
}

float Dialog::getTextWidth(Context& context, float width) const {
    return LayoutContext(context).getDrawnWidth(width, getContentPadding(context).getHorizontal());
}

// An image of the title bar frames the title across the width, and its padding keeps the title inside its border.
float Dialog::getTitleHeight(Context& context, float width) const {
    const math::Insets bar = Surfaces::getPadding(context, Theme::Surface::TitleBar);
    return Typography::measureParagraph(context, Theme::Font::Heading, context.getText(title), getTextWidth(context, width) - bar.getHorizontal()).y + bar.getVertical();
}

float Dialog::getMessageHeight(Context& context, float width) const {
    return Typography::measureParagraph(context, Theme::Font::Body, context.getText(message), getTextWidth(context, width)).y;
}

float Dialog::getBodyHeight(LayoutContext& layout, float width) {
    Context& context = layout.getContext();
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    float height = 0.0F;
    const auto add = [&](float part) { height += part + (height > 0.0F ? spacing : 0.0F); };
    if (!context.getText(title).empty()) {
        add(getTitleHeight(context, width));
    }

    if (!context.getText(message).empty()) {
        add(getMessageHeight(context, width));
    }

    for (Component* child : getLayoutChildren()) {
        add(child->measure(layout, Constraints::forWidth(width)).y);
    }

    return height;
}

float Dialog::getContentHeight(LayoutContext& layout, float width) {
    Context& context = layout.getContext();
    const float body = getBodyHeight(layout, width);
    if (buttons.empty()) {
        return body;
    }

    return body + (body > 0.0F ? context.getMetric(Theme::Metric::ItemSpacing) : 0.0F) + getButtonsHeight(context, width);
}

// The answers line up in one row while they fit the width, and otherwise stack across it.
bool Dialog::isStacked(Context& context, float width) const {
    return getRowWidth(context) > width;
}

float Dialog::getRowWidth(Context& context) const {
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    float row = 0.0F;
    for (const Answer& button : buttons) {
        row += Widgets::measureButton(context, context.getText(button.text), false, button.variant, {}).x + (row > 0.0F ? spacing : 0.0F);
    }

    return row;
}

std::size_t Dialog::getFocusedButton() const {
    for (std::size_t index = buttons.size(); index > 0; --index) {
        if (buttons[index - 1].variant != Widgets::ButtonVariant::Destructive) {
            return index - 1;
        }
    }

    return buttons.size() - 1;
}

// A stacked answer takes at least the height of a control, and grows when its label wraps across the width.
float Dialog::getStackedButtonHeight(Context& context, const Answer& button, float width) {
    const float measured = Widgets::measureButton(context, context.getText(button.text), false, button.variant, {}, width).y;
    return std::max(measured, context.getMetric(Theme::Metric::ControlHeight));
}

float Dialog::getButtonsHeight(Context& context, float width) const {
    if (!isStacked(context, width)) {
        return context.getMetric(Theme::Metric::ControlHeight);
    }

    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    float height = 0.0F;
    for (const Answer& button : buttons) {
        height += getStackedButtonHeight(context, button, width) + (height > 0.0F ? spacing : 0.0F);
    }

    return height;
}

void Dialog::drawContent(Context& context, const math::Rect2D& frame, const math::Insets& padding) {
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float controlHeight = context.getMetric(Theme::Metric::ControlHeight);
    const math::Rect2D inner = frame.inset(padding);
    const float buttonsHeight = buttons.empty() ? 0.0F : getButtonsHeight(context, inner.width);

    // The title, the message and the children scroll in the room the buttons leave, across the whole width inside the frame, so the content scrolls under the padding of the dialog to its edge.
    const math::Insets edge = Surfaces::getFrame(context, Theme::Surface::Dialog);
    const math::Rect2D body = math::Rect2D::fromMinMax({frame.x + edge.left, inner.y}, {frame.getRight() - edge.right, std::max(inner.y, inner.getBottom() - (buttons.empty() ? 0.0F : buttonsHeight + spacing))});
    if (!body.isEmpty()) {
        drawBody(context, body, inner);
    }

    // Buttons line up at the bottom end, the right or the left of a right-to-left UI, or stack across the width when they do not fit in one row, with the last one, usually the main answer, at the end of the row or on top of the stack. The last answer that destroys nothing starts with the navigation focus. They draw in the order people read them, from the start of the row or the top of the stack, so the focus and screen readers move through them in that order.
    const float row = getRowWidth(context);
    const bool stacked = row > inner.width;
    const std::size_t count = buttons.size();
    const std::size_t focus = count > 0 ? getFocusedButton() : 0;
    float x = inner.getRight() - row;
    float y = inner.getBottom() - buttonsHeight;
    for (std::size_t order = 0; order < count; ++order) {
        const std::size_t index = stacked ? count - 1 - order : order;
        Answer& button = buttons[index];
        const std::string_view text = context.getText(button.text);
        math::Rect2D place;
        if (stacked) {
            const float height = getStackedButtonHeight(context, button, inner.width);
            place = {inner.x, y, inner.width, height};
            y += height + spacing;
        } else {
            const float width = Widgets::measureButton(context, text, false, button.variant, {}).x;
            place = context.mirror({x, inner.getBottom() - controlHeight, width, controlHeight}, inner);
            x += width + spacing;
        }

        // The place of an answer moves only with the layout of the card, which records its paint again.
        button.place = place.translated(-frame.getMin());

        context.pushId(button.id.c_str());
        const Widgets::Interaction press = Widgets::interact(context, place, context.getMetric(Theme::Metric::ControlRadius));
        button.state = press.state;
        context.getAccessibility().addPart(context, press.id, place, platform::AccessibilityElement::Role::Button, text, 0);

        if (index == focus && !focused) {
            focused = true;
            Widgets::focusItem(context, press.id, press.bounds);
        }

        context.popId();

        if (press.clicked) {
            context.playSound(Theme::Sound::Press);
            context.emit(*this, Answered{.button = button.id});
        }
    }
}

GestureInterest Dialog::getGestureInterest(const PointerEvent& down) const {
    const bool scrolls = overflowing && bodyArea.contains(down.position);
    return {.scrollsVertically = scrolls, .gliding = scrolls && scroll.isGliding()};
}

// The content keeps the padding of the dialog, scrolls as an area of the display list, moved by the offset of the body, and fades out along the edges of the body where it continues.
void Dialog::drawBody(Context& context, const math::Rect2D& body, const math::Rect2D& inner) {
    bodyArea = body;
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const math::Rect2D column{inner.x, body.y, inner.width, body.height};
    context.pushClip(body);

    // The part of a body that scrolls that the on-screen keyboard covers joins the end of the content, so what lies under the keyboard scrolls above it, and no fade shows along that empty room.
    const float cover = overflowing ? context.getBackend().getKeyboardCover(body) : 0.0F;
    const double shown = overflowing ? std::clamp(scroll.getOffset(), 0.0, scroll.getMaximum()) : 0.0;
    const double rest = std::max(0.0, scroll.getMaximum() - static_cast<double>(cover) - shown);
    const LayoutContext layout(context);
    const float start = body.y - layout.roundY(static_cast<float>(shown));
    const math::Vec2 moved = getBounds().getMin() - getLayoutBounds().getMin() + math::Vec2{0.0F, start - body.y};
    ScrollFade::Rows rows(body, false);
    for (const Component* child : getLayoutChildren()) {
        rows.add(child->getLayoutBounds().translated(moved));
    }

    const bool faded = overflowing && ScrollFade::begin(context, rows.getFadedArea(context), false, shown, rest);
    float y = start;

    // The title and the message move with the scroll of the body, so they record into a list of the frame that plays inside it.
    DrawList& texts = context.getFrameDrawList();
    Painter painter(texts);
    if (const std::string_view titleText = context.getText(title); !titleText.empty()) {
        const math::Insets bar = Surfaces::getPadding(context, Theme::Surface::TitleBar);
        const float height = getTitleHeight(context, column.width);
        const math::Rect2D band{column.x, y, column.width, height};
        if (const Theme::Image* image = context.getSurface(Theme::Surface::TitleBar)) {
            Surfaces::drawNineSlice(painter, context, *image, band, context.getColor(Theme::Color::Raised));
        }

        Typography::drawParagraph(painter, context, Theme::Font::Heading, band.inset(bar), context.getColor(Theme::Color::Text), titleText, Alignment::Start);
        y += height + spacing;
    }

    if (const std::string_view messageText = context.getText(message); !messageText.empty()) {
        const float height = getMessageHeight(context, column.width);
        Typography::drawParagraph(painter, context, Theme::Font::Body, {column.x, y, column.width, height}, context.getColor(Theme::Color::TextMuted), messageText, Alignment::Start);
        y += height + spacing;
    }

    context.play(texts);

    // The children were arranged from the top of the body in the layout, and its scroll moves that top.
    FocusNavigator& focus = context.getFocus();
    const std::size_t firstTarget = focus.getTargetCount();
    context.pushTranslation({0.0F, start - body.y});
    for (Component* child : getLayoutChildren()) {
        child->draw(context);
        y += child->getArrangedRect().height + spacing;
    }

    context.popTranslation();

    if (faded) {
        ScrollFade::end(context);
    }

    context.popClip();
    if (!overflowing) {
        return;
    }

    // The body takes the wheel and the finger while the pointer lies over it, and the focus that lands on a control in it brings the control into view.
    const double reach = std::max(0.0F, y - spacing - start + cover - body.height);
    const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
    const bool overBody = getPointerState().isOver() && pointer && body.contains(*pointer);
    const double offset = scroll.update(context, context.getId("##body"), body, reach, body.height, overBody, std::nullopt);
    if (const std::optional<double> revealed = focus.revealIn(firstTarget, body, false, offset, reach, ScrollFade::getLength(context, body, false))) {
        scroll.jumpTo(*revealed);
    }

    scroll.addFocus(context, context.getId("##body"), body, firstTarget);
}

bool Dialog::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Dialog;
    element.label.assign(context.getText(title));
    element.value.assign(context.getText(message));
    return true;
}

} // namespace haylen::ui
