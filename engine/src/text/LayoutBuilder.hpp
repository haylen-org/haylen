#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/BidiParagraph.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/Segmenter.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::text {

// Lays a rich text document out: it shapes every paragraph into clusters with the fonts of their styles and scripts, breaks paragraphs into lines where the Unicode rules allow, orders every line for display by the Unicode Bidirectional Algorithm, sizes tables, and places glyphs, boxes, images and hit areas. Plain text lays out the same way as a document of one run per line.
class LayoutBuilder final {
  public:
    struct Workspace;

    // A builder that lays the document out into the layout, keeping its lists of what it works on in the workspace.
    LayoutBuilder(const RichTextDocument& source, const RichTextOptions& layoutOptions, const RichTextRegistry& textRegistry, Workspace& storage, Layout& laid);

    // Clears the layout, keeping the room of its lists, and lays the document out into it.
    void build();

    // Lays plain text out into the layout with a family, or with a lone font when there is no family, where every paragraph separator of the text ends a paragraph and CRLF counts as one.
    static void layoutPlainText(std::string_view text, const Style& style, const FontFamily* baseFamily, Font* baseFont, Workspace& storage, Layout& laid);

    // Draws a laid out document in another color where its markup names none, in the places it has.
    static void recolor(const RichTextDocument& document, math::Color color, Layout& laid);

  private:
    // One unit a line holds in reading order: a cluster of glyphs, an inline image or icon, a line break, or a pause of the reveal before the next character. Code points count in the text of the paragraph, the glyphs of a cluster stand in visual order from its left edge, and the break before it is what the Unicode rules allow there.
    struct Piece {
        enum class Kind : std::uint8_t {
            Cluster,
            Image,
            LineBreak,
            Pause,
        };

        Kind kind = Kind::Cluster;
        std::size_t style = 0;
        std::size_t look = 0;
        std::size_t begin = 0;
        std::size_t end = 0;
        std::size_t firstGlyph = 0;
        std::size_t glyphCount = 0;
        float advance = 0.0F;
        float ascent = 0.0F;
        float descent = 0.0F;
        std::uint8_t level = 0;
        bool space = false;
        Segmenter::Break breakBefore = Segmenter::Break::Never;
        graphics::Texture texture{};
        math::Rect2D source{};
        math::Vec2 extent{};
        math::Color tint = math::Color::white();
        RichTextDocument::VerticalAlign align = RichTextDocument::VerticalAlign::Center;
        float lift = 0.0F;
        float pause = 0.0F;
    };

    // A glyph of a cluster at the scale of its text, where the offset places its pen from the left edge of the cluster.
    struct PlacedGlyph {
        Font::Glyph glyph;
        std::uint32_t index = 0;
        float factor = 1.0F;
        math::Vec2 offset{};
    };

    // The pieces a line holds, the width up to its last visible piece, its ascent and descent, where it starts below the paragraph top, how far a drop cap pushes it, whether it wrapped, which lets filled lines stretch, the hyphen that it ends with where it splits a word, and where its drawable pieces from left to right stand in the order of its paragraph.
    struct Line {
        std::size_t begin = 0;
        std::size_t end = 0;
        std::size_t visibleEnd = 0;
        float width = 0.0F;
        float ascent = 0.0F;
        float descent = 0.0F;
        float top = 0.0F;
        float shift = 0.0F;
        bool wrapped = false;
        std::optional<std::size_t> hyphen{};
        std::size_t orderBegin = 0;
        std::size_t orderEnd = 0;
    };

    // The text of a paragraph with the style of every code point, the object behind each object replacement character and the pauses before code points.
    struct Source {
        std::u32string text;
        std::vector<std::size_t> styles;
        std::map<std::size_t, const RichTextDocument::Inline*> objects{};
        std::vector<std::pair<std::size_t, float>> pauses{};

        void clear() noexcept;
    };

    // A paragraph broken into lines, with the hyphens that its split words show, its drop cap and list marker pieces and their visual orders. The widest segment that cannot wrap is the narrowest the paragraph can get.
    struct Flow {
        std::u32string text;
        std::u32string dropCapText;
        bool rightToLeft = false;
        std::vector<Piece> pieces;
        std::vector<PlacedGlyph> glyphs;
        std::vector<Line> lines;
        std::vector<Piece> hyphens;
        std::vector<std::size_t> order;
        std::vector<Piece> dropCap;
        std::vector<std::size_t> dropCapOrder;
        std::vector<Piece> marker;
        std::vector<std::size_t> markerOrder;
        float dropCapAscent = 0.0F;
        float dropCapDescent = 0.0F;
        float dropCapCapHeight = 0.0F;
        float dropCapBaseline = 0.0F;
        float dropCapReach = 0.0F;
        float dropCapShift = 0.0F;
        float hangShift = 0.0F;
        float emptyAscent = 0.0F;
        float emptyDescent = 0.0F;
        float naturalWidth = 0.0F;
        float minWidth = 0.0F;

        // Empties the paragraph and keeps the room of its lists.
        void clear() noexcept;
    };

    struct Block;

    // The blocks of a column of text in storage that the next layout uses again: the list keeps every block it ever held with the room of its lists, and only the first ones count.
    class Blocks {
      public:
        // Returns a new empty block at the end.
        Block& add();
        void clear() noexcept;

        [[nodiscard]] std::size_t size() const noexcept {
            return count;
        }
        [[nodiscard]] bool empty() const noexcept {
            return count == 0;
        }
        [[nodiscard]] const Block* begin() const noexcept;
        [[nodiscard]] const Block* end() const noexcept;
        [[nodiscard]] const Block& back() const noexcept;

      private:
        std::vector<Block> items;
        std::size_t count = 0;
    };

    struct TableBlock {
        std::vector<float> columns;
        std::vector<float> rows;
        std::vector<Blocks> cells{};
        bool rightToLeft = false;
    };

    // A laid out paragraph, rule or table with its height and widths. The trailing space is the line spacing below its last line, which the last block of a column leaves out.
    struct Block {
        const RichTextDocument::Paragraph* paragraph = nullptr;
        Flow flow{};
        std::optional<TableBlock> table{};
        float height = 0.0F;
        float trailing = 0.0F;
        float naturalWidth = 0.0F;
        float minWidth = 0.0F;

        // Empties the block and keeps the room of the lists of its paragraph.
        void clear() noexcept;
    };

    // The family, face, styles and size a style draws with, where a lone font has no family and so no fallbacks.
    struct StyleFont {
        const FontFamily* family = nullptr;
        FontFamily::Selection face;
        bool bold = false;
        bool italic = false;
        float size = 0.0F;
    };

    // A drawable piece placed on its line, from left to right, with the width that its decorations cover, which holds the hyphen after it.
    struct Placed {
        std::size_t piece = 0;
        float x = 0.0F;
        float width = 0.0F;
        std::size_t character = 0;
    };

    // Synthetic bold spreads every stroke by this fraction of the text size to each side, at most this share of the width of the counter of the letter o, and synthetic italic leans glyphs by this shift per unit of height.
    static constexpr float kSyntheticWeight = 0.03F;
    static constexpr float kCounterShare = 0.25F;
    static constexpr float kSyntheticSkew = 0.2F;

    // Balancing every line halves the range of widths this many times, which finds the narrowest width within a 4096th of the available one.
    static constexpr int kBalanceSteps = 12;

    // One indent level, the gap between a list marker and its item and the space around a rule, as fractions of the base text size.
    static constexpr float kIndentEms = 1.5F;
    static constexpr float kMarkerGapEms = 0.4F;
    static constexpr float kRuleMarginEms = 0.4F;

    // Underlines and strikes sit at these fractions of the text size below and above the baseline, with this thickness.
    static constexpr float kUnderlineOffset = 0.1F;
    static constexpr float kStrikeOffset = 0.3F;
    static constexpr float kDecorationThickness = 0.06F;

    // An object replacement character stands for an image or an icon, and a line separator for a line break inside a paragraph.
    static constexpr char32_t kObject = U'\U0000FFFC';
    static constexpr char32_t kLineSeparator = U'\U00002028';

    // The hyphen that a split word shows, or the hyphen-minus where the font lacks it, in the common script of Unicode, `Zyyy`.
    static constexpr char32_t kHyphen = U'\U00002010';
    static constexpr std::uint32_t kCommonScript = 0x5A797979;

    LayoutBuilder(const RichTextDocument& source, const RichTextOptions& layoutOptions, const RichTextRegistry* textRegistry, const FontFamily* baseFamily, Font* baseFont, std::optional<std::u32string_view> plain, Workspace& storage, Layout& laid);

    static void clear(Layout& laid) noexcept;
    [[nodiscard]] static std::size_t findParagraphEnd(std::u32string_view text, std::size_t start) noexcept;
    [[nodiscard]] static Segmenter::Break breakBefore(const std::vector<Piece>& pieces, std::size_t index) noexcept;
    [[nodiscard]] static bool isBreak(Segmenter::Break kind) noexcept;
    [[nodiscard]] static bool isVisible(const Piece& piece) noexcept;
    [[nodiscard]] static std::size_t countWords(const std::vector<Piece>& pieces, const Line& line) noexcept;
    [[nodiscard]] static Alignment resolveAlign(Alignment align, bool rightToLeft, bool lastLine) noexcept;
    [[nodiscard]] static float getSyntheticWeight(const Font& font, float size) noexcept;
    [[nodiscard]] static float alignOffset(Alignment align, float room, float width) noexcept;

    [[nodiscard]] const StyleFont& getStyleFont(std::size_t style);
    [[nodiscard]] std::size_t getLook(std::size_t style, const FontFamily::Selection& face);
    // The color of the text of a style, which is the color of the whole text where the markup names none.
    [[nodiscard]] static math::Color getColor(const RichTextDocument::Style& style, math::Color color) noexcept;

    // Colors the rules of the paragraphs and of the cells of their tables, whose boxes the layout holds in the order of the document.
    static void recolorRules(const RichTextDocument& document, const std::vector<RichTextDocument::Paragraph>& paragraphs, math::Color color, Layout& laid, std::size_t& box);
    [[nodiscard]] bool isCode(std::size_t style) const noexcept;
    [[nodiscard]] float getIndentUnit() const noexcept;
    [[nodiscard]] Direction getDirection(const RichTextDocument::Paragraph& paragraph) const noexcept;

    void orderPieces(const std::vector<Piece>& pieces, std::size_t begin, std::size_t end, const BidiParagraph& bidi, std::vector<std::size_t>& order);
    void shape(const Source& source, const BidiParagraph& bidi, std::vector<Piece>& pieces, std::vector<PlacedGlyph>& glyphs);
    void shapeRun(const Source& source, std::size_t begin, std::size_t end, const FontFamily::Selection& face, std::uint8_t level, std::uint32_t script, std::vector<Piece>& pieces, std::vector<PlacedGlyph>& glyphs);
    [[nodiscard]] Piece measureImage(const RichTextDocument::Inline& item);
    [[nodiscard]] Piece measureObject(std::size_t style, graphics::Texture texture, math::Rect2D source, math::Vec2 extent, math::Color tint, RichTextDocument::VerticalAlign align);
    void shapeAside(Flow& flow, std::u32string_view text, std::size_t style, std::vector<Piece>& pieces, std::vector<std::size_t>& order);

    void measureText(float width, Blocks& blocks);
    void measureBlocks(const std::vector<RichTextDocument::Paragraph>& paragraphs, float width, Blocks& blocks);
    void measureParagraph(const RichTextDocument::Paragraph& paragraph, float width, Block& block);
    void measurePlainParagraph(std::u32string_view text, float width, Block& block);
    void measureFlow(const RichTextDocument::Paragraph& paragraph, std::optional<std::size_t> firstStyle, float width, Block& block);
    void measureRule(const RichTextDocument::Paragraph& paragraph, Block& block) const;
    void measureTable(const RichTextDocument::Paragraph& paragraph, float width, Block& block);
    void takeTallest(const Blocks& blocks);
    void breakLines(Flow& flow, float available);
    void wrapLines(Flow& flow, float available, std::span<const std::size_t> forced);
    [[nodiscard]] std::size_t splitWord(Flow& flow, Line& line, std::size_t begin, std::size_t end, float pen, float room);
    [[nodiscard]] std::size_t findHyphen(Flow& flow, std::size_t piece);
    void keepLastWords(Flow& flow, float available);
    void evenLines(Flow& flow, float available);
    void placeDropCap(Flow& flow);
    void closeLine(Flow& flow, Line& line, float& top) const;

    float emitBlocks(const Blocks& blocks, math::Vec2 origin, float width);
    void emitParagraph(const Block& block, math::Vec2 origin, float width);
    void emitRule(const Block& block, math::Vec2 origin, float width);
    void emitTable(const Block& block, math::Vec2 origin, float width);
    void emitPiece(const Flow& flow, std::u32string_view text, const Piece& piece, math::Vec2 pen, float lineTop, float lineHeight, std::size_t character);
    void emitDecorations(const Flow& flow, const Line& line, const std::vector<Placed>& placed, float baseline);
    void addBox(Layout::Box::Kind kind, const math::Rect2D& rect, math::Color color, std::size_t firstCharacter, std::size_t lastCharacter, bool rightToLeft = false);
    [[nodiscard]] std::size_t addCharacter(const Piece& piece, std::size_t offset, bool rightToLeft);

    // Gives every rectangle of a link or a hint the first character of the whole of it, where a drop cap reads before the rest of its paragraph.
    void findStarts(std::vector<Layout::Area>& areas, std::optional<std::size_t> RichTextDocument::Style::* subject, std::size_t count) const;

    const RichTextDocument& document;
    const RichTextOptions& options;
    const RichTextRegistry* registry;
    const FontFamily* family;
    Font* loneFont;

    // The plain text a builder lays out instead of the paragraphs of its document.
    std::optional<std::u32string_view> plainText;

    Workspace& workspace;
    Layout& layout;

    // The families that the styles name, each by the name in the document, which the layout keeps alive. A plain text names none and allocates nothing for them.
    std::vector<std::pair<std::string_view, const FontFamily*>> families;
    float pendingPause = 0.0F;
    std::size_t textOffset = 0;

    // The ascent and descent that every line takes at least, the tallest of the text with a uniform line height and zero otherwise.
    float uniformAscent = 0.0F;
    float uniformDescent = 0.0F;
};

// The storage a builder lays text out in, which the layout cache of a font or a family keeps between layouts, so laying out new text allocates nothing once its lists have grown to the sizes in use. A paragraph keeps its bidirectional analysis and its source apart from those of its drop cap or list marker, which are shaped while it is measured.
struct LayoutBuilder::Workspace {
    explicit Workspace(std::shared_ptr<const LanguageSegmenters> segmenters) : segmenter(std::move(segmenters)) {}

    Segmenter segmenter;
    BidiParagraph bidi;
    BidiParagraph asideBidi;
    Source source;
    Source aside;
    std::vector<std::uint32_t> scripts;
    std::vector<bool> graphemes;
    std::vector<Segmenter::Break> breaks;
    std::vector<Piece> shaped;
    std::vector<Font::ShapedGlyph> shapedGlyphs;
    std::vector<std::size_t> clusterOrder;
    std::vector<std::size_t> forcedBreaks;
    std::vector<BidiParagraph::Run> runs;
    std::vector<std::optional<StyleFont>> styleFonts;

    // The style and font of every look of the layout, in the order of its looks.
    std::vector<std::pair<std::size_t, const Font*>> looks;

    Blocks blocks;
    std::vector<std::size_t> dropCharacters;
    std::vector<std::size_t> characters;
    std::vector<Placed> placed;

    // Plain text decoded into code points, the document of its one style and the paragraph every plain paragraph lays out as.
    std::u32string plainText;
    RichTextDocument plain;
    RichTextDocument::Paragraph plainParagraph;

    // The layout that fitting text in its box tries a size in.
    Layout trial;
};

} // namespace haylen::text
