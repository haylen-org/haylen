#include "ui/components/text/RichText.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void RichText::describe(KindBuilder<RichText>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("RichText").event<LinkOpened>().event<LinkHovered>();
    builder.property<&RichText::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.choice<&RichText::font>("font", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&RichText::color>("color", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<&RichText::textAlign>("textAlign", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&RichText::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&RichText::revealSpeed>("revealSpeed", {.invalidation = Invalidation::kNone, .min = 0.0, .flags = animated});
    builder.property<&RichText::visibleCharacters>("visibleCharacters", {.invalidation = Invalidation::kPaint, .min = -1, .flags = animated});
}

// Literal markup is read at once, so the node knows its links. The count of visible characters moves the reveal at the next draw whenever the app sets it, also to the value that it has, so 0 reveals a line again that shows already.
void RichText::completeProperties(const PropertyReader& reader) {
    if (reader.has("text")) {
        linked = text.key.empty() && !readDocument(text.literal).links.empty();
    }

    counted = counted || reader.has("visibleCharacters");
}

// The theme gives the family, size, style, ligatures and color and the node its language and the side start and end name, so a change of them lays the text out again and leaves its reveal where it stands, while a change of the color alone, such as one that a transition moves in every frame, keeps the layout. Text in the monospace role lays out as code. Paragraphs read in the direction of their first strong letter unless their markup sets one, and tables lay their columns in the direction of the node. The text takes the size of its role, so it lines up with labels in the same font. Fonts and images resolve through the context the options were made with.
text::RichText& RichText::refreshText(Context& context) {
    const std::string_view markup = context.getText(text);
    std::shared_ptr<text::FontFamily> family = context.getFontFamily(font);
    const float size = context.getFontSize(font);
    const bool bold = context.isFontBold(font);
    const bool italic = context.isFontItalic(font);
    const bool ligatures = context.hasLigatures(font);
    const bool code = font == Theme::Font::Monospace;
    const math::Color ink = context.getColor(color.value_or(Theme::Color::Text));
    const bool rightToLeft = context.isRightToLeft();
    const text::Direction direction = rightToLeft ? text::Direction::RightToLeft : text::Direction::LeftToRight;
    const bool sided = textAlign == text::Alignment::Start || textAlign == text::Alignment::End;
    const text::Alignment align = sided ? ((textAlign == text::Alignment::Start) != rightToLeft ? text::Alignment::Left : text::Alignment::Right) : textAlign;
    const text::RichTextOptions* current = richText ? &richText->getOptions() : nullptr;
    const bool sameOptions = current != nullptr && preparedFor == &context && current->family == family && current->size == size && current->bold == bold && current->italic == italic && current->align == align && current->tableDirection == direction && current->language == context.getLanguage() && current->revealSpeed == revealSpeed && current->ligatures == ligatures && current->code == code;

    // The same message in another language keeps the share of it that shows, which is read before anything lays the text out anew.
    const bool shown = richText != nullptr;
    const bool changed = shown && markup != shownMarkup;
    const std::optional<float> keptShare = changed && !text.key.empty() && isSameMessage() ? std::optional(richText->getVisibleRatio()) : std::nullopt;
    bool restarted = !shown || (current->revealSpeed > 0.0F && revealSpeed == 0.0F);
    if (!sameOptions) {
        Context* owner = &context;
        preparedFor = owner;
        text::RichTextOptions options{.family = std::move(family), .size = size, .bold = bold, .italic = italic, .color = ink, .align = align, .tableDirection = direction, .language = context.getLanguage(), .revealSpeed = revealSpeed, .ligatures = ligatures, .code = code, .pixelSnap = true};
        options.fonts = [owner](std::string_view name) { return owner->getFontFamily(name); };
        options.images = [owner](std::string_view path) { return owner->getImageAtScale(path, 1.0F); };
        if (richText) {
            richText->setOptions(std::move(options));
        } else {
            richText = std::make_shared<text::RichText>(std::string(), std::move(options), context.getTextRegistry());
            showMarkup(markup);
        }
    } else {
        richText->setColor(ink);
    }

    if (changed) {
        if (hoveredLink) {
            leftLink = richText->getDocument().links[*hoveredLink];
        }

        hoveredLink.reset();
        showMarkup(markup);
        if (keptShare && (revealSpeed > 0.0F || visibleCharacters < 0)) {
            richText->setVisibleRatio(*keptShare);
        } else {
            restarted = true;
        }
    }

    if (!isSameMessage()) {
        shownKey = text.key;
        shownArguments = text.arguments;
    }

    linked = !richText->getDocument().links.empty();

    // Text that starts over takes the count of the app again, and so does text whose reveal ended with its speed. The count of -1 ends the reveal of text that shows, while text that comes reveals from its start.
    const bool moves = std::exchange(counted, false);
    if (visibleCharacters >= 0 && (moves || restarted)) {
        richText->setVisibleCharacters(static_cast<std::size_t>(visibleCharacters));
    } else if (moves && shown) {
        richText->setVisibleCharacters(richText->getCharacterCount());
    }

    return *richText;
}

// The names of effects and fonts are known only here, so laying the text out finds the rest of what markup gets wrong. The next markup starts from nothing.
void RichText::showMarkup(std::string_view markup) {
    shownMarkup = markup;
    try {
        richText->setMarkup(shownMarkup);
        static_cast<void>(richText->getLayout(0.0F));
    } catch (const std::invalid_argument& error) {
        core::Log::warning("A \"richText\" shows its markup as plain text: {}", error.what());
        richText->setMarkup(text::RichText::escape(shownMarkup));
    }

    labels = readLabels(richText->getDocument());
}

text::RichTextDocument RichText::readDocument(std::string_view markup) {
    try {
        return text::RichText::parse(markup);
    } catch (const std::invalid_argument&) {
        return text::RichText::parse(text::RichText::escape(markup));
    }
}

bool RichText::isSameMessage() const noexcept {
    return text.key == shownKey && text.arguments == shownArguments;
}

// Text that fits on one line keeps its natural width, and longer text wraps at the width it gets. The text draws from the top of its bounds, so its first baseline is the one of its layout.
math::Vec2 RichText::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    text::RichText& prepared = refreshText(context);
    const float natural = prepared.getLayout(0.0F).size.x;
    const bool fits = !wrap || !(availableWidth > 0.0F) || natural <= availableWidth;
    const text::Layout& laid = prepared.getLayout(fits ? 0.0F : availableWidth);
    reportBaseline(Widgets::getFirstBaseline(context, font, laid));
    return laid.size;
}

void RichText::render(Context& context, const math::Rect2D& bounds) {
    text::RichText& prepared = refreshText(context);
    if (updatedFrame != context.getFrame()) {
        updatedFrame = context.getFrame();
        prepared.update(context.getDeltaSeconds());
    }

    if (prepared.isAnimating()) {
        context.requestFrame();
    }

    prepared.setMaxWidth(wrap ? bounds.width : 0.0F);

    // Text that does not wrap aligns as one block inside the bounds, where start and end follow the direction of the UI.
    const float room = bounds.width - prepared.getSize().x;
    const bool rightToLeft = context.isRightToLeft();
    const bool toRight = textAlign == text::Alignment::Right || (textAlign == text::Alignment::Start && rightToLeft) || (textAlign == text::Alignment::End && !rightToLeft);
    float shift = 0.0F;
    if (!wrap && textAlign == text::Alignment::Center) {
        shift = room * 0.5F;
    } else if (!wrap && toRight) {
        shift = room;
    }

    const math::Vec2 origin{bounds.x + shift, bounds.y};
    interactWithLinks(context, origin);
    showHint(context, origin);

    // The text records where it starts in the coordinates the node paints in, and the draw list replays the rich text as it stands in each frame, so its effects and its reveal move without a new recording.
    const math::Vec2 recorded = origin - (getBounds().getMin() - getLayoutBounds().getMin());
    if (recorded != paintOrigin) {
        paintOrigin = recorded;
        invalidatePaint();
    }
}

void RichText::paint(PaintContext&, Painter& painter) {
    painter.drawRichText(richText, paintOrigin);
}

// Every piece of a wrapped link reacts to the pointer, and only its first piece takes the focus, so the focus stops once per link. A link that the reveal has not reached is no target yet, and a request for the focus waits for the first link in reading order to show.
void RichText::interactWithLinks(Context& context, math::Vec2 origin) {
    const text::Layout& layout = richText->getLayout();
    const std::vector<std::string>& links = richText->getDocument().links;
    const std::size_t visible = richText->getVisibleCharacters();
    const auto leading = std::ranges::min_element(layout.links, {}, &text::Layout::Area::firstCharacter);
    const bool takesFocus = leading != layout.links.end() && leading->firstCharacter < visible && takeFocusRequest();
    reachedLinks.assign(links.size(), false);
    std::optional<std::size_t> pointed;
    std::optional<std::size_t> opened;

    for (std::size_t index = 0; index < layout.links.size(); ++index) {
        const text::Layout::Area& area = layout.links[index];
        if (area.firstCharacter >= visible) {
            continue;
        }

        const bool first = !reachedLinks[area.index];
        reachedLinks[area.index] = true;

        context.pushId(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::interact(context, area.rect.translated(origin), context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##link", first);
        context.popId();

        if (first) {
            context.getAccessibility().addPart(context, state.id, state.bounds, platform::AccessibilityElement::Role::Link, labels.links[area.index].text, 0);
        }

        if (first && takesFocus && area.index == leading->index) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        if (state.isHovered()) {
            pointed = area.index;
            context.getBackend().setCursor(platform::Window::Cursor::PointingHand);
        }

        if (state.clicked) {
            opened = area.index;
        }
    }

    reportLinks(context, links, pointed, opened);
}

// A quick tap enters a link and lifts from it in one frame, so the app hears that the pointer entered the link before it opens and that it left the link after.
void RichText::reportLinks(Context& context, const std::vector<std::string>& links, std::optional<std::size_t> pointed, std::optional<std::size_t> opened) {
    // The pointer leaves the link of a text that went before it enters one of the text that came.
    if (const std::optional<std::string> left = std::exchange(leftLink, std::nullopt)) {
        context.emit(*this, LinkHovered{.link = *left, .hovered = false});
    }

    const std::optional<std::size_t> before = std::exchange(hoveredLink, pointed);
    const bool changes = pointed != before;
    const bool opensLeft = opened && opened == before && opened != pointed;
    if (opensLeft) {
        context.emit(*this, LinkOpened{.link = links[*opened]});
    }

    if (changes && before) {
        context.emit(*this, LinkHovered{.link = links[*before], .hovered = false});
    }

    if (changes && pointed) {
        context.emit(*this, LinkHovered{.link = links[*pointed], .hovered = true});
    }

    if (opened && !opensLeft) {
        context.emit(*this, LinkOpened{.link = links[*opened]});
    }
}

// Reads the text and the text of each link the way a person sees them, without markup, where a new paragraph, a break or the next cell of a table stands between two words.
RichText::Labels RichText::readLabels(const text::RichTextDocument& document) {
    Labels labels;
    labels.links.resize(document.links.size());
    appendParagraphs(document, document.paragraphs, '\n', labels);
    return labels;
}

void RichText::appendParagraphs(const text::RichTextDocument& document, const std::vector<text::RichTextDocument::Paragraph>& paragraphs, char separator, Labels& labels) {
    using Paragraph = text::RichTextDocument::Paragraph;
    using Inline = text::RichTextDocument::Inline;
    for (const Paragraph& paragraph : paragraphs) {
        appendBreak(separator, labels);
        if (paragraph.kind == Paragraph::Kind::Table) {
            for (const text::RichTextDocument::Cell& cell : document.tables[paragraph.table].cells) {
                appendParagraphs(document, cell.paragraphs, ' ', labels);
            }

            continue;
        }

        if (paragraph.dropCap) {
            appendText(paragraph.dropCap->text, document.styles[paragraph.dropCap->style].link, labels);
        }

        for (const Inline& piece : paragraph.inlines) {
            if (piece.kind == Inline::Kind::Text) {
                appendText(piece.text, document.styles[piece.style].link, labels);
            } else if (piece.kind == Inline::Kind::LineBreak) {
                appendBreak(' ', labels);
            }
        }
    }
}

void RichText::appendBreak(char separator, Labels& labels) {
    ++labels.breaks;
    if (!labels.text.empty() && labels.text.back() != '\n' && labels.text.back() != ' ') {
        labels.text.push_back(separator);
    }
}

// The text of a link that goes on after a break keeps its words apart too.
void RichText::appendText(std::u32string_view piece, std::optional<std::size_t> link, Labels& labels) {
    std::string text;
    for (const char32_t codePoint : piece) {
        core::Utf8::append(text, codePoint);
    }

    labels.text += text;
    if (!link) {
        return;
    }

    LinkLabel& label = labels.links[*link];
    if (!label.text.empty() && label.breaks != labels.breaks) {
        label.text.push_back(' ');
    }

    label.text += text;
    label.breaks = labels.breaks;
}

void RichText::showHint(Context& context, math::Vec2 origin) {
    if (!getPointerState().isOver()) {
        return;
    }

    const std::size_t visible = richText->getVisibleCharacters();
    for (const text::Layout::Area& area : richText->getLayout().hints) {
        const math::Rect2D rect = area.rect.translated(origin);
        if (area.firstCharacter < visible && context.getBackend().isPointerIn(rect)) {
            showTooltip(context, richText->getDocument().hints[area.index]);
            return;
        }
    }
}

// Screen readers read the text of the markup without its tags, where the escapes `[lb]` and `[rb]` read as brackets.
bool RichText::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    const std::string_view markup = context.getText(text);
    element.role = platform::AccessibilityElement::Role::Text;
    if (richText != nullptr && shownMarkup == markup) {
        element.label.assign(labels.text);
    } else {
        element.label = readLabels(readDocument(markup)).text;
    }

    return true;
}

} // namespace haylen::ui
