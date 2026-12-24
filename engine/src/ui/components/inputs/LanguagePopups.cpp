#include "ui/components/inputs/LanguagePopups.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "haylen/math/Insets.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/PopupList.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

// Every suggestion whose label holds the characters of the word in order takes a row, the best match first and the order of the provider between matches as good.
bool LanguagePopups::showSuggestions(std::vector<LanguageProvider::Suggestion> value, std::string_view word) {
    suggestions = std::move(value);
    actions.clear();
    showingActions = false;
    opening = true;
    return filter(word);
}

bool LanguagePopups::showActions(std::vector<LanguageProvider::Action> value) {
    actions = std::move(value);
    suggestions.clear();
    showingActions = true;
    opening = true;
    rows.clear();
    for (std::size_t index = 0; index < actions.size(); ++index) {
        rows.push_back({.index = index});
    }

    chosen = 0;
    first = 0;
    return isOpen();
}

bool LanguagePopups::filter(std::string_view word) {
    rows.clear();
    for (std::size_t index = 0; index < suggestions.size(); ++index) {
        const std::optional<int> score = FuzzyMatch::score(word, suggestions[index].label, matched);
        if (!score) {
            continue;
        }

        Row row{.index = index, .score = *score, .placeCount = matched.count};
        std::copy_n(matched.places.begin(), matched.count, row.places.begin());
        rows.push_back(row);
    }

    std::ranges::stable_sort(rows, std::ranges::greater{}, &Row::score);
    if (rows.size() > kMaxRows) {
        rows.resize(kMaxRows);
    }

    chosen = 0;
    first = 0;
    return isOpen();
}

void LanguagePopups::close() {
    rows.clear();
    suggestions.clear();
    actions.clear();
    opening = false;
}

void LanguagePopups::move(int step) {
    if (rows.empty()) {
        return;
    }

    const auto count = static_cast<std::ptrdiff_t>(rows.size());
    const std::ptrdiff_t next = (static_cast<std::ptrdiff_t>(chosen) + step % count + count) % count;
    chosen = static_cast<std::size_t>(next);
}

const LanguageProvider::Suggestion& LanguagePopups::getChosenSuggestion() const {
    return suggestions.at(rows.at(chosen).index);
}

const LanguageProvider::Action& LanguagePopups::getChosenAction() const {
    return actions.at(rows.at(chosen).index);
}

std::string_view LanguagePopups::getLabel(const Row& row) const {
    return showingActions ? std::string_view(actions[row.index].title) : std::string_view(suggestions[row.index].label);
}

// The list hangs below the caret, or above it where the room below is short, and shows a window of its rows that follows the chosen one, so the arrows never move the chosen row out of sight.
bool LanguagePopups::draw(Context& context, const math::Rect2D& caret) {
    listFrame = {};
    documentationFrame = {};
    if (rows.empty()) {
        if (list.isOpen(context)) {
            list.close(context);
        }

        return false;
    }

    if (std::exchange(opening, false)) {
        list.open(context);
    } else if (!list.isOpen(context)) {
        close();
        return false;
    }

    const float padding = context.getMetric(Theme::Metric::MenuPadding);
    const float height = PopupList::getRowHeight(context, false);
    const std::size_t shown = std::min(rows.size(), kShownRows);
    const float width = context.getMetric(Theme::Metric::TooltipWidth) * kListWidth;
    const std::optional<math::Rect2D> box = list.begin(context, padding, {width, height * static_cast<float>(shown)}, caret, width + padding * 2.0F);
    if (!box) {
        return false;
    }

    listFrame = list.getFrame();
    context.blockPointer(listFrame);
    if (chosen < first) {
        first = chosen;
    } else if (chosen >= first + shown) {
        first = chosen + 1 - shown;
    }

    AccessibilityTree& accessibility = context.getAccessibility();
    accessibility.beginGroup(context, context.getId("##languageMenu"), listFrame, platform::AccessibilityElement::Role::Menu, {});
    const float rowRadius = Surfaces::getInnerRadius(context.getMetric(Theme::Metric::PanelRadius), padding);
    const std::array<float, 4> radii = Surfaces::getRadii(rowRadius);
    DrawList& drawList = context.getFrameDrawList();
    Painter painter(drawList);
    bool picked = false;
    for (std::size_t slot = 0; slot < shown; ++slot) {
        const std::size_t index = first + slot;
        const Row& row = rows[index];
        const math::Rect2D bounds{box->x, box->y + height * static_cast<float>(slot), box->width, height};
        context.pushId(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::interact(context, bounds, rowRadius, "##choice", false);
        accessibility.addPart(context, state.id, bounds, platform::AccessibilityElement::Role::MenuItem, getLabel(row), index == chosen ? platform::AccessibilityElement::Selected : 0);
        ListRow::paintHighlight(painter, context, bounds, state.state, index == chosen, radii);
        paintRow(painter, context, row, bounds);
        context.popId();
        if (state.clicked) {
            chosen = index;
            picked = true;
        }
    }

    accessibility.endGroup();
    context.play(drawList);
    list.end(context);

    // The documentation of the chosen suggestion shows beside the list, after it in reading order where the room allows.
    if (!showingActions) {
        const LanguageProvider::Suggestion& suggestion = suggestions[rows[chosen].index];
        if (!suggestion.documentation.empty()) {
            const PopupPlacement::Side side = context.isRightToLeft() ? PopupPlacement::Side::Left : PopupPlacement::Side::Right;
            documentationFrame = drawCard(context, {.title = suggestion.detail, .titleColors = {}, .body = suggestion.documentation, .anchor = listFrame, .side = side}, "##languageDocumentation");
        }
    }

    return picked;
}

// The mark of the kind stands before the label, whose matched characters take the accent color, and the detail ends the row in the muted color where room is left.
void LanguagePopups::paintRow(Painter& painter, Context& context, const Row& row, const math::Rect2D& bounds) {
    const float inset = context.getMetric(Theme::Metric::ControlPaddingX);
    const float lineHeight = Typography::getLineHeight(context, Theme::Font::Monospace);
    float x = bounds.x + inset;
    if (!showingActions) {
        const LanguageProvider::SuggestionKind kind = suggestions[row.index].kind;
        const math::Rect2D mark{x, bounds.y, lineHeight, bounds.height};
        Typography::drawAligned(painter, context, Theme::Font::Monospace, mark, context.getColor(getKindColor(kind)), getKindMark(kind), Alignment::Center);
        x += lineHeight + inset * 0.5F;
    }

    colors.clear();
    const math::Color accent = context.getColor(Theme::Color::Accent);
    for (std::size_t place = 0; place < row.placeCount; ++place) {
        const std::size_t at = row.places[place];
        if (!colors.empty() && colors.back().end == at) {
            colors.back().end = at + 1;
        } else {
            colors.push_back({.begin = at, .end = at + 1, .color = accent});
        }
    }

    const std::string_view label = getLabel(row);
    text::Style style = Typography::getStyle(context, Theme::Font::Monospace);
    style.color = context.getColor(Theme::Color::Text);
    const math::Vec2 measured = Typography::measure(context, Theme::Font::Monospace, label);
    const float top = bounds.y + (bounds.height - lineHeight) * 0.5F;
    Typography::drawLayout(painter, context, Theme::Font::Monospace, label, style, {x, top}, colors);
    x += measured.x + inset;

    const std::string_view detail = showingActions ? std::string_view() : std::string_view(suggestions[row.index].detail);
    const float room = bounds.getRight() - inset - x;
    if (detail.empty() || room <= 0.0F) {
        return;
    }

    const std::string_view elided = Typography::elide(context, Theme::Font::Caption, detail, room);
    Typography::drawAligned(painter, context, Theme::Font::Caption, {x, bounds.y, room, bounds.height}, context.getColor(Theme::Color::TextMuted), elided, Alignment::End);
}

bool LanguagePopups::contains(math::Vec2 point) const noexcept {
    return listFrame.contains(point) || documentationFrame.contains(point);
}

// The card takes the size of its text up to a width, and the theme paints the tooltip surface behind it, as it does for the tooltips of the nodes.
math::Rect2D LanguagePopups::drawCard(Context& context, const Card& card, std::string_view name) {
    const math::Insets padding = Surfaces::getPadding(context, Theme::Surface::Tooltip);
    const float spacing = context.getMetric(Theme::Metric::PanelPadding);
    const math::Vec2 inset{spacing + std::max(padding.left, padding.right), spacing + std::max(padding.top, padding.bottom)};
    const float wrap = context.getMetric(Theme::Metric::TooltipWidth) * kCardWidth;
    const math::Vec2 title = card.title.empty() ? math::Vec2{} : Typography::measureWithin(context, Theme::Font::Monospace, card.title, wrap);
    const math::Vec2 body = card.body.empty() ? math::Vec2{} : Typography::measureWithin(context, Theme::Font::Caption, card.body, wrap);
    const float gap = card.title.empty() || card.body.empty() ? 0.0F : spacing * 0.5F;
    const math::Vec2 size{std::max(title.x, body.x) + inset.x * 2.0F, title.y + gap + body.y + inset.y * 2.0F};
    const PopupPlacement::Request request{
        .anchor = card.anchor,
        .size = size,
        .area = context.getBackend().getPopupArea(),
        .side = card.side,
        .align = context.isRightToLeft() ? PopupPlacement::Align::End : PopupPlacement::Align::Start,
        .gap = kCardGap,
    };
    const math::Rect2D frame = PopupPlacement::place(request).frame;

    context.beginPane({.id = Panes::makeId("languageCard", context.getId(name)), .area = frame, .input = false, .stack = Panes::Stack::Front});
    DrawList& drawList = context.getFrameDrawList();
    Painter painter(drawList);
    Surfaces::drawShadow(painter, context, frame, context.getMetric(Theme::Metric::ControlRadius));
    Surfaces::draw(painter, context, Theme::Surface::Tooltip, frame, context.getColor(Theme::Color::Tooltip));
    const math::Color ink = context.getColor(Theme::Color::OnTooltip);
    if (!card.title.empty()) {
        text::Style style = Typography::getStyle(context, Theme::Font::Monospace, wrap);
        style.color = ink;
        Typography::drawLayout(painter, context, Theme::Font::Monospace, card.title, style, {frame.x + inset.x, frame.y + inset.y}, card.titleColors);
    }

    if (!card.body.empty()) {
        const math::Rect2D bodyBox{frame.x + inset.x, frame.y + inset.y + title.y + gap, body.x, body.y};
        Typography::drawParagraph(painter, context, Theme::Font::Caption, bodyBox, ink, card.body, Alignment::Start);
    }

    context.play(drawList);
    context.endPane();
    return frame;
}

Theme::Color LanguagePopups::getKindColor(LanguageProvider::SuggestionKind kind) noexcept {
    switch (kind) {
    case LanguageProvider::SuggestionKind::Keyword:
        return Theme::Color::CodeKeyword;
    case LanguageProvider::SuggestionKind::Function:
    case LanguageProvider::SuggestionKind::Method:
        return Theme::Color::CodeFunction;
    case LanguageProvider::SuggestionKind::Field:
        return Theme::Color::CodeProperty;
    case LanguageProvider::SuggestionKind::Constant:
        return Theme::Color::CodeConstant;
    case LanguageProvider::SuggestionKind::Module:
    case LanguageProvider::SuggestionKind::Type:
        return Theme::Color::CodeType;
    case LanguageProvider::SuggestionKind::Snippet:
        return Theme::Color::CodeDirective;
    case LanguageProvider::SuggestionKind::Variable:
        return Theme::Color::Text;
    case LanguageProvider::SuggestionKind::Text:
        break;
    }

    return Theme::Color::TextMuted;
}

// One character tells each kind apart, the case telling a type from text and a module from a method.
std::string_view LanguagePopups::getKindMark(LanguageProvider::SuggestionKind kind) noexcept {
    switch (kind) {
    case LanguageProvider::SuggestionKind::Keyword:
        return "k";
    case LanguageProvider::SuggestionKind::Function:
        return "f";
    case LanguageProvider::SuggestionKind::Method:
        return "m";
    case LanguageProvider::SuggestionKind::Field:
        return "p";
    case LanguageProvider::SuggestionKind::Variable:
        return "v";
    case LanguageProvider::SuggestionKind::Constant:
        return "c";
    case LanguageProvider::SuggestionKind::Module:
        return "M";
    case LanguageProvider::SuggestionKind::Type:
        return "T";
    case LanguageProvider::SuggestionKind::Snippet:
        return "s";
    case LanguageProvider::SuggestionKind::Text:
        break;
    }

    return "t";
}

} // namespace haylen::ui
