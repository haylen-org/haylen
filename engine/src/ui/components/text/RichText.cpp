#include "ui/components/text/RichText.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/core/Utf8.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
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
    builder.choice<Theme::kFontNames, &RichText::font>("font", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&RichText::color>("color", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<core::EnumNames<text::Alignment>::kNames, &RichText::textAlign>("textAlign", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&RichText::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&RichText::revealSpeed>("revealSpeed", {.invalidation = Invalidation::kNone, .minimum = 0.0, .flags = animated});
    builder.property<&RichText::visibleCharacters>("visibleCharacters", {.invalidation = Invalidation::kPaint, .minimum = -1, .flags = animated});
}

// Literal markup is read at once, so malformed markup fails the change that brings it. A change of any property of the rich text applies its visible characters again at the next draw.
void RichText::completeProperties(const PropertyReader& reader) {
    if (reader.has("text")) {
        linked = text.key.empty() && !text::RichText::parse(text.literal).links.empty();
    }

    for (const KindDescriptor::Property& property : getKindDescriptor().getProperties()) {
        if (reader.has(property.getName())) {
            changed = true;
        }
    }
}

// The theme gives the family, size, style, ligatures and color and the node its language and the side start and end name, so a change of them lays the text out again, which starts its reveal over. Text in the monospace role lays out as code. Paragraphs read in the direction of their first strong letter unless their markup sets one. The text takes the size of its role, so it lines up with labels in the same font. Fonts and images resolve through the context the options were made with.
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
    const bool sided = textAlign == text::Alignment::Start || textAlign == text::Alignment::End;
    const text::Alignment align = sided ? ((textAlign == text::Alignment::Start) != rightToLeft ? text::Alignment::Left : text::Alignment::Right) : textAlign;
    const text::RichTextOptions* current = richText ? &richText->getOptions() : nullptr;
    const bool sameOptions = current != nullptr && preparedFor == &context && current->family == family && current->size == size && current->bold == bold && current->italic == italic && current->color == ink && current->align == align && current->language == context.getLanguage() && current->revealSpeed == revealSpeed && current->ligatures == ligatures && current->code == code;

    if (!sameOptions) {
        Context* owner = &context;
        preparedFor = owner;
        text::RichTextOptions options{.family = std::move(family), .size = size, .bold = bold, .italic = italic, .color = ink, .align = align, .language = context.getLanguage(), .revealSpeed = revealSpeed, .ligatures = ligatures, .code = code};
        options.fonts = [owner](std::string_view name) { return owner->getFontFamily(name); };
        options.images = [owner](std::string_view path) { return owner->getImageAtScale(path, 1.0F); };
        if (richText) {
            richText->setOptions(std::move(options));
        } else {
            richText = std::make_shared<text::RichText>(std::string(markup), std::move(options), context.getTextRegistry());
            readLinkLabels();
        }

        changed = true;
    }

    if (markup != richText->getMarkup()) {
        richText->setMarkup(std::string(markup));
        hoveredLink.reset();
        readLinkLabels();
    }

    linked = !richText->getDocument().links.empty();

    if (std::exchange(changed, false) && visibleCharacters >= 0) {
        richText->setVisibleCharacters(static_cast<std::size_t>(visibleCharacters));
    }

    return *richText;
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

void RichText::render(Context& context, const math::Rect& bounds) {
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

// Every piece of a wrapped link reacts to the pointer, and only its first piece takes the focus, so the focus stops once per link.
void RichText::interactWithLinks(Context& context, math::Vec2 origin) {
    const text::Layout& layout = richText->getLayout();
    const std::vector<std::string>& links = richText->getDocument().links;
    const bool takesFocus = takeFocusRequest();
    reachedLinks.assign(links.size(), false);
    std::optional<std::size_t> pointed;

    for (std::size_t index = 0; index < layout.links.size(); ++index) {
        const text::Layout::Area& area = layout.links[index];
        const bool first = !reachedLinks[area.index];
        reachedLinks[area.index] = true;

        ImGuiButtonFlags flags = ImGuiButtonFlags_None;
        if (!first) {
            flags = ImGuiButtonFlags_NoNavFocus;
        }

        ImGui::PushID(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::interact(context, area.rect.translated(origin), context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##link", flags);
        ImGui::PopID();

        if (first) {
            context.getAccessibility().addPart(context, state.id, state.bounds, platform::AccessibilityElement::Role::Link, linkLabels[area.index], 0);
        }

        if (first && takesFocus && area.index == 0) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        if (state.isHovered()) {
            pointed = area.index;
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (state.clicked) {
            context.emit(*this, LinkOpened{.link = links[area.index]});
        }
    }

    if (pointed == hoveredLink) {
        return;
    }

    if (hoveredLink) {
        context.emit(*this, LinkHovered{.link = links[*hoveredLink], .hovered = false});
    }

    if (pointed) {
        context.emit(*this, LinkHovered{.link = links[*pointed], .hovered = true});
    }

    hoveredLink = pointed;
}

// Screen readers read each link by the text it covers, wherever its pieces sit in the paragraphs and the cells of tables.
void RichText::readLinkLabels() {
    const text::RichTextDocument& document = richText->getDocument();
    linkLabels.assign(document.links.size(), std::string());
    appendLinkText(document, document.paragraphs, linkLabels);
}

void RichText::appendLinkText(const text::RichTextDocument& document, const std::vector<text::RichTextDocument::Paragraph>& paragraphs, std::vector<std::string>& labels) {
    for (const text::RichTextDocument::Paragraph& paragraph : paragraphs) {
        if (paragraph.kind == text::RichTextDocument::Paragraph::Kind::Table) {
            for (const text::RichTextDocument::Cell& cell : document.tables[paragraph.table].cells) {
                appendLinkText(document, cell.paragraphs, labels);
            }

            continue;
        }

        for (const text::RichTextDocument::Inline& piece : paragraph.inlines) {
            const std::optional<std::size_t> link = document.styles[piece.style].link;
            if (piece.kind != text::RichTextDocument::Inline::Kind::Text || !link) {
                continue;
            }

            for (const char32_t codePoint : piece.text) {
                core::Utf8::append(labels[*link], codePoint);
            }
        }
    }
}

void RichText::showHint(Context& context, math::Vec2 origin) {
    if (!getPointerState().isOver()) {
        return;
    }

    for (const text::Layout::Area& area : richText->getLayout().hints) {
        const math::Rect rect = area.rect.translated(origin);
        if (context.getBackend().isPointerIn(rect)) {
            const std::string& hint = richText->getDocument().hints[area.index];
            const ImVec2 textSize = ImGui::CalcTextSize(hint.c_str());
            const ImVec2 padding = ImGui::GetStyle().WindowPadding;
            context.getBackend().placeTooltip({textSize.x + padding.x * 2.0F, textSize.y + padding.y * 2.0F});
            ImGui::SetTooltip("%s", hint.c_str());
            return;
        }
    }
}

// Screen readers read the text of the markup without its tags, where the escapes "[lb]" and "[rb]" read as brackets.
bool RichText::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    const std::string_view markup = context.getText(text);
    for (std::size_t index = 0; index < markup.size(); ++index) {
        if (markup[index] != '[') {
            element.label.push_back(markup[index]);
            continue;
        }

        const std::size_t end = markup.find(']', index);
        if (end == std::string_view::npos) {
            break;
        }

        const std::string_view tag = markup.substr(index + 1, end - index - 1);
        if (tag == "lb" || tag == "rb") {
            element.label.push_back(tag == "lb" ? '[' : ']');
        }

        index = end;
    }

    return true;
}

} // namespace haylen::ui
