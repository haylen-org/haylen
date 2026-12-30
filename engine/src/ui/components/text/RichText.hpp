#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Alignment.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// Rich text markup in a theme font, painted by the 2D renderer inside the clip of the UI in the language of the node, lined up with the side of the UI its alignment names. Links are focusable items that report `link` when activated and `linkHover` when the pointer enters or leaves them, hints show as tooltips, and images load through the UI. Markup that breaks its form shows as the text that it is, with its brackets, and the log says what is wrong with it, so the message of another person never stops the app.
class RichText final : public Component {
  public:
    // The link that the person activated, as the markup names it.
    struct LinkOpened {
        static constexpr std::string_view kName = "link";

        std::string link;

        static void describe(core::TypeBuilder<LinkOpened>& type) {
            type.name("RichTextLinkOpened").category(core::TypeDescriptor::Category::Event).field<&LinkOpened::link>("link");
        }
    };

    // The pointer that entered a link or left it.
    struct LinkHovered {
        static constexpr std::string_view kName = "linkHover";

        std::string link;
        bool hovered = false;

        static void describe(core::TypeBuilder<LinkHovered>& type) {
            type.name("RichTextLinkHovered").category(core::TypeDescriptor::Category::Event).field<&LinkHovered::link>("link").field<&LinkHovered::hovered>("hovered");
        }
    };

    static void describe(KindBuilder<RichText>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }
    // Only text with links takes the focus. Literal markup knows its links as soon as it is set, and a translation once it has been drawn.
    [[nodiscard]] bool isFocusable() const noexcept override {
        return linked;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // The text of a link, with the count of breaks before its last piece.
    struct LinkLabel {
        std::string text;
        std::size_t breaks = 0;
    };

    // What screen readers read: the whole text and the text that each link covers.
    struct Labels {
        std::string text;
        std::vector<LinkLabel> links;
        std::size_t breaks = 0;
    };

    // Makes the rich text match the properties and the theme, where only another text starts its effects and reveal over.
    [[nodiscard]] text::RichText& refreshText(Context& context);
    void showMarkup(std::string_view markup);

    // Reads the markup, or the text that it is when it breaks its form.
    [[nodiscard]] static text::RichTextDocument readDocument(std::string_view markup);

    // Whether the text still names the message of the catalog that shows, so other words of it are another language or a catalog that changed.
    [[nodiscard]] bool isSameMessage() const noexcept;
    void interactWithLinks(Context& context, math::Vec2 origin);
    void reportLinks(Context& context, const std::vector<std::string>& links, std::optional<std::size_t> pointed, std::optional<std::size_t> opened);
    [[nodiscard]] static Labels readLabels(const text::RichTextDocument& document);
    static void appendParagraphs(const text::RichTextDocument& document, const std::vector<text::RichTextDocument::Paragraph>& paragraphs, char separator, Labels& labels);
    static void appendBreak(char separator, Labels& labels);
    static void appendText(std::u32string_view piece, std::optional<std::size_t> link, Labels& labels);
    void showHint(Context& context, math::Vec2 origin);

    TextValue text;
    Theme::Font font = Theme::Font::Body;
    std::optional<Theme::Color> color;
    text::Alignment textAlign = text::Alignment::Start;
    bool wrap = true;
    float revealSpeed = 0.0F;
    int visibleCharacters = -1;
    bool counted = false;
    bool linked = false;
    std::shared_ptr<text::RichText> richText;

    // The markup that the text shows as the app gave it.
    std::string shownMarkup;

    // The message of the catalog that shows, with an empty key for a literal text.
    std::string shownKey;
    core::Variant shownArguments;
    math::Vec2 paintOrigin;
    const Context* preparedFor = nullptr;
    std::uint64_t updatedFrame = 0;
    std::optional<std::size_t> hoveredLink;
    std::optional<std::string> leftLink;

    // Whether each link of the text met its first piece in the frame, kept between frames so they allocate nothing.
    std::vector<bool> reachedLinks;
    Labels labels;
};

} // namespace haylen::ui
