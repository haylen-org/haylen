#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/text/SystemFonts.hpp"

namespace haylen::text {

class LayoutCache;

// The faces of one typeface: regular, bold, italic, bold italic and mono, plus fallback fonts for the code points a face lacks, such as an Arabic, Devanagari, CJK or symbol font, and the fonts of the system for what none of them holds. The shapers of plugins shape its text in every font, unless the family turns them off, as the families of the engine do. A style the family has no face for is synthesized from a face it has, which only fonts with a distance field do well.
class FontFamily final {
  public:
    struct Faces {
        std::shared_ptr<Font> regular;
        std::shared_ptr<Font> bold{};
        std::shared_ptr<Font> italic{};
        std::shared_ptr<Font> boldItalic{};
        std::shared_ptr<Font> mono{};
        std::vector<std::shared_ptr<Font>> fallbacks{};
        std::shared_ptr<SystemFonts> systemFonts{};
        bool pluginShapers = true;
    };

    // The face that draws a style, the styles it must synthesize because the family lacks the real face, whether a font of the system that draws the character is still to come, and whether the character keeps an empty place until the first lookup of it ends.
    struct Selection {
        Font* font = nullptr;
        bool syntheticBold = false;
        bool syntheticItalic = false;
        bool loading = false;
        bool blank = false;
    };

    explicit FontFamily(Faces familyFaces);
    ~FontFamily();

    FontFamily(const FontFamily&) = delete;
    FontFamily& operator=(const FontFamily&) = delete;

    [[nodiscard]] const Faces& getFaces() const noexcept {
        return faces;
    }

    // Picks the face for a style. Mono text uses the mono face, or the regular faces when the family has none, and the mono face synthesizes bold and italic.
    [[nodiscard]] Selection select(bool bold, bool italic, bool mono) const noexcept;

    // Picks the font that draws one character, a letter with the marks and joiners of its cluster: the selected face when it has every code point that shows, otherwise the first fallback that has them all, which synthesizes the requested styles, then the first font that has the letter itself, and otherwise the selected face, which draws its missing glyph. The fonts of the system that arrived count as fallbacks after those of the family, and a letter that no font holds asks the fonts of the system for one. A character that shows as an emoji by default, such as a face or a star, or through the variation selector U+FE0F first looks for a font that draws it as a color glyph, and one with U+FE0E for a font that draws it in the color of the text. Spaces, punctuation and digits pass the font of the text before them, which they keep when it is a fallback that has them, so a run of another script keeps its own spaces and punctuation.
    [[nodiscard]] Selection resolve(const Selection& face, std::u32string_view cluster, bool bold, bool italic, Font* previous = nullptr) const;

    // The sum of the revisions of the faces and fallbacks of the family, which grows whenever one of them changes.
    [[nodiscard]] std::uint64_t getRevision() const;

    // Lays UTF-8 text out like a font does, with the faces the bold and italic of the style pick and the fallbacks for what they lack. Layouts are cached by text and style, a layout that waited for a font of the system is laid out again once one arrives, and every layout is laid out again once a font of the family changed.
    [[nodiscard]] std::shared_ptr<const Layout> layout(std::string_view text, const Style& style);
    // Returns the size of the block that drawing the text covers, stretched by the scale of the style.
    [[nodiscard]] math::Vec2 measure(std::string_view text, const Style& style);

  private:
    static constexpr char32_t kTextPresentation = U'\U0000FE0E';
    static constexpr char32_t kEmojiPresentation = U'\U0000FE0F';

    static debug::ObjectCounter& counter;

    [[nodiscard]] static bool covers(Font& font, std::u32string_view cluster);

    // Returns the first fallback of the family, or font of the system, that the predicate accepts.
    template <typename Accept> [[nodiscard]] const std::shared_ptr<Font>* findFallback(Accept&& accept) const;

    Faces faces;
    std::unique_ptr<LayoutCache> layouts;
    std::uint64_t systemRevision = 0;
    std::uint64_t facesRevision = 0;
    debug::TrackedObject tracked{counter};
};

} // namespace haylen::text
