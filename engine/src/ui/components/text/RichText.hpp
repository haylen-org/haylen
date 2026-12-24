#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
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

// Rich text markup in a theme font, painted by the 2D renderer inside the clip of the UI in the language of the node, lined up with the side of the UI its alignment names. Links are focusable items that report `link` when activated and `linkHover` when the pointer enters or leaves them, hints show as tooltips, and images load through the UI.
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
    // Makes the rich text match the properties and the theme, keeping its effects and reveal while only the width changes.
    [[nodiscard]] text::RichText& refreshText(Context& context);
    void interactWithLinks(Context& context, math::Vec2 origin);
    void readLinkLabels();
    static void appendLinkText(const text::RichTextDocument& document, const std::vector<text::RichTextDocument::Paragraph>& paragraphs, std::vector<std::string>& labels);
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
    math::Vec2 paintOrigin;
    const Context* preparedFor = nullptr;
    std::uint64_t updatedFrame = 0;
    std::optional<std::size_t> hoveredLink;

    // Whether each link of the text met its first piece in the frame, kept between frames so they allocate nothing.
    std::vector<bool> reachedLinks;
    std::vector<std::string> linkLabels;
};

} // namespace haylen::ui
