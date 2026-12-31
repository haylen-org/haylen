#include "text/LayoutBuilder.hpp"

#include <algorithm>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/BidiParagraph.hpp"

namespace haylen::text {

LayoutBuilder::LayoutBuilder(const RichTextDocument& source, const RichTextOptions& layoutOptions, const RichTextRegistry& textRegistry, Workspace& storage, Layout& laid) : LayoutBuilder(source, layoutOptions, &textRegistry, layoutOptions.family.get(), nullptr, std::nullopt, storage, laid) {}

LayoutBuilder::LayoutBuilder(const RichTextDocument& source, const RichTextOptions& layoutOptions, const RichTextRegistry* textRegistry, const FontFamily* baseFamily, Font* baseFont, std::optional<std::u32string_view> plain, Workspace& storage, Layout& laid) : document(source), options(layoutOptions), registry(textRegistry), family(baseFamily), loneFont(baseFont), plainText(plain), workspace(storage), layout(laid) {}

void LayoutBuilder::layoutPlainText(std::string_view text, const Style& style, const FontFamily* baseFamily, Font* baseFont, Workspace& storage, Layout& laid) {
    RichTextDocument& plain = storage.plain;
    plain.styles.resize(1);
    plain.styles.front() = RichTextDocument::Style{.underline = style.underline, .strike = style.strike};
    core::Utf8::decode(text, storage.plainText);

    // A plain layout serves its text in every color, so its lines are white and take the color of the style as they draw.
    const RichTextOptions plainOptions{.size = style.size, .bold = style.bold, .italic = style.italic, .color = math::Color::white(), .maxWidth = style.maxWidth, .balance = style.balance, .align = style.align, .direction = style.direction, .language = style.language, .lineSpacing = style.lineSpacing, .lineHeight = style.lineHeight, .ligatures = style.ligatures, .code = style.code};
    LayoutBuilder(plain, plainOptions, nullptr, baseFamily, baseFont, storage.plainText, storage, laid).build();
}

// A paragraph of plain text ends before its separator, and the carriage return of CRLF stays at the end of its paragraph, where it draws nothing, so the characters keep counting the code points of the text.
std::size_t LayoutBuilder::findParagraphEnd(std::u32string_view text, std::size_t start) noexcept {
    std::size_t end = start;
    while (end < text.size()) {
        const bool crlf = text[end] == U'\r' && end + 1 < text.size() && text[end + 1] == U'\n';
        if (Segmenter::isParagraphSeparator(text[end]) && !crlf) {
            break;
        }

        ++end;
    }

    return end;
}

void LayoutBuilder::Source::clear() noexcept {
    text.clear();
    styles.clear();
    objects.clear();
    pauses.clear();
}

void LayoutBuilder::Flow::clear() noexcept {
    text.clear();
    dropCapText.clear();
    rightToLeft = false;
    pieces.clear();
    glyphs.clear();
    lines.clear();
    hyphens.clear();
    order.clear();
    dropCap.clear();
    dropCapOrder.clear();
    marker.clear();
    markerOrder.clear();
    dropCapAscent = 0.0F;
    dropCapDescent = 0.0F;
    dropCapCapHeight = 0.0F;
    dropCapBaseline = 0.0F;
    dropCapReach = 0.0F;
    dropCapShift = 0.0F;
    hangShift = 0.0F;
    emptyAscent = 0.0F;
    emptyDescent = 0.0F;
    naturalWidth = 0.0F;
    minWidth = 0.0F;
}

void LayoutBuilder::Block::clear() noexcept {
    paragraph = nullptr;
    flow.clear();
    table.reset();
    height = 0.0F;
    trailing = 0.0F;
    naturalWidth = 0.0F;
    minWidth = 0.0F;
}

LayoutBuilder::Block& LayoutBuilder::Blocks::add() {
    if (count == items.size()) {
        items.emplace_back();
    }

    Block& block = items[count++];
    block.clear();
    return block;
}

void LayoutBuilder::Blocks::clear() noexcept {
    count = 0;
}

const LayoutBuilder::Block* LayoutBuilder::Blocks::begin() const noexcept {
    return items.data();
}

const LayoutBuilder::Block* LayoutBuilder::Blocks::end() const noexcept {
    return items.data() + count;
}

const LayoutBuilder::Block& LayoutBuilder::Blocks::back() const noexcept {
    return items[count - 1];
}

void LayoutBuilder::clear(Layout& laid) noexcept {
    laid.looks.clear();
    laid.glyphs.clear();
    laid.boxes.clear();
    laid.images.clear();
    laid.links.clear();
    laid.hints.clear();
    laid.characters.clear();
    laid.lines.clear();
    laid.size = {};
    laid.minWidth = 0.0F;
    laid.lineCount = 0;
    laid.waitingForImages = false;
    laid.waitingForFonts = false;
    laid.families.clear();
}

float LayoutBuilder::getIndentUnit() const noexcept {
    return options.size * options.scale * kIndentEms;
}

Direction LayoutBuilder::getDirection(const RichTextDocument::Paragraph& paragraph) const noexcept {
    return paragraph.direction.value_or(options.direction);
}

Alignment LayoutBuilder::resolveAlign(Alignment align, bool rightToLeft, bool lastLine) noexcept {
    switch (align) {
    case Alignment::Start:
        return rightToLeft ? Alignment::Right : Alignment::Left;
    case Alignment::End:
        return rightToLeft ? Alignment::Left : Alignment::Right;
    case Alignment::Fill:
        return lastLine ? resolveAlign(Alignment::Start, rightToLeft, false) : Alignment::Fill;
    case Alignment::Left:
    case Alignment::Center:
    case Alignment::Right:
        break;
    }

    return align;
}

float LayoutBuilder::alignOffset(Alignment align, float room, float width) noexcept {
    switch (align) {
    case Alignment::Center:
        return (room - width) * 0.5F;
    case Alignment::Right:
        return room - width;
    default:
        return 0.0F;
    }
}

const LayoutBuilder::StyleFont& LayoutBuilder::getStyleFont(std::size_t style) {
    std::optional<StyleFont>& cached = workspace.styleFonts[style];
    if (cached) {
        return *cached;
    }

    const RichTextDocument::Style& described = document.styles[style];
    const bool bold = described.bold || options.bold;
    const bool italic = described.italic || options.italic;
    const float size = described.size.value_or(options.size) * described.sizeFactor * options.scale;
    if (described.font.empty() && family == nullptr) {
        cached = StyleFont{.face = {.font = loneFont, .syntheticBold = bold, .syntheticItalic = italic}, .bold = bold, .italic = italic, .size = size};
        return *cached;
    }

    const FontFamily* chosen = family;
    if (!described.font.empty()) {
        auto found = std::ranges::find(families, std::string_view(described.font), &std::pair<std::string_view, const FontFamily*>::first);
        if (found == families.end()) {
            std::shared_ptr<FontFamily> named = options.fonts ? options.fonts(described.font) : nullptr;
            if (!named) {
                throw std::invalid_argument("The rich text uses the font \"" + described.font + "\", which no family of its \"fonts\" option or of the font library has. Add the family with \"text.addFontFamily\" or to the \"fonts\" option.");
            }

            layout.families.push_back(std::move(named));
            found = families.emplace(families.end(), described.font, layout.families.back().get());
        }

        chosen = found->second;
    }

    cached = StyleFont{.family = chosen, .face = chosen->select(bold, italic, described.mono), .bold = bold, .italic = italic, .size = size};
    return *cached;
}

// Synthetic bold spreads the glyphs of a distance field font along their baselines by its weight, which keeps at least half the width of the counter of the letter o, so a heavy face keeps its holes open, and draws a bitmap font twice one native pixel apart.
std::size_t LayoutBuilder::getLook(std::size_t style, const FontFamily::Selection& face) {
    const auto key = std::make_pair(style, static_cast<const Font*>(face.font));
    if (const auto found = std::ranges::find(workspace.looks, key); found != workspace.looks.end()) {
        return static_cast<std::size_t>(found - workspace.looks.begin());
    }

    const RichTextDocument::Style& described = document.styles[style];
    const float size = getStyleFont(style).size;
    const bool field = face.font->isDistanceField();
    Layout::Look look{
        .font = face.font,
        .size = size,
        .outlineWidth = described.outlineWidth * options.scale,
        .outlineColor = described.outlineColor,
        .weight = face.syntheticBold && field ? getSyntheticWeight(*face.font, size) : 0.0F,
        .emboldenOffset = face.syntheticBold && !field ? size / face.font->getNativeSize() : 0.0F,
        .skew = face.syntheticItalic ? kSyntheticSkew : 0.0F,
    };

    if (described.shadow) {
        RichTextDocument::Shadow shadow = *described.shadow;
        shadow.offset = shadow.offset * options.scale;
        shadow.blur *= options.scale;
        look.shadow = shadow;
    }

    if (described.glow) {
        RichTextDocument::Glow glow = *described.glow;
        glow.width *= options.scale;
        look.glow = glow;
    }

    look.gradient = described.gradient;

    layout.looks.push_back(look);
    workspace.looks.push_back(key);
    return layout.looks.size() - 1;
}

float LayoutBuilder::getSyntheticWeight(const Font& font, float size) noexcept {
    const float counter = font.getCounterWidth(size);
    return counter > 0.0F ? std::min(size * kSyntheticWeight, counter * kCounterShare) : size * kSyntheticWeight;
}

math::Color LayoutBuilder::getColor(const RichTextDocument::Style& style, math::Color color) noexcept {
    math::Color drawn = style.color.value_or(color);
    drawn.a *= style.alpha;
    return drawn;
}

// An underline or a strike covers characters of one style, so its first character names the style that colors it.
void LayoutBuilder::recolor(const RichTextDocument& document, math::Color color, Layout& laid) {
    for (Layout::Glyph& glyph : laid.glyphs) {
        glyph.color = getColor(document.styles[glyph.style], color);
    }

    for (Layout::Box& box : laid.boxes) {
        if (box.kind == Layout::Box::Kind::Underline || box.kind == Layout::Box::Kind::Strike) {
            box.color = getColor(document.styles[laid.characters[box.firstCharacter].style], color);
        }
    }

    std::size_t box = 0;
    recolorRules(document, document.paragraphs, color, laid, box);
}

void LayoutBuilder::recolorRules(const RichTextDocument& document, const std::vector<RichTextDocument::Paragraph>& paragraphs, math::Color color, Layout& laid, std::size_t& box) {
    for (const RichTextDocument::Paragraph& paragraph : paragraphs) {
        if (paragraph.kind == RichTextDocument::Paragraph::Kind::Table) {
            for (const RichTextDocument::Cell& cell : document.tables[paragraph.table].cells) {
                recolorRules(document, cell.paragraphs, color, laid, box);
            }
        } else if (paragraph.kind == RichTextDocument::Paragraph::Kind::Rule) {
            while (laid.boxes[box].kind != Layout::Box::Kind::Rule) {
                ++box;
            }

            laid.boxes[box++].color = paragraph.ruleColor.value_or(color);
        }
    }
}

// Shapes one run of a font, script and direction. The glyphs come in visual order, so the clusters of a right-to-left run count down, and every cluster becomes a piece in reading order that keeps its glyphs in visual order. A cluster whose code points draw nothing, such as a tab or another control character, keeps no glyph and takes no room.
void LayoutBuilder::shapeRun(const Source& source, std::size_t begin, std::size_t end, const FontFamily::Selection& face, std::uint8_t level, std::uint32_t script, std::vector<Piece>& pieces, std::vector<PlacedGlyph>& glyphs) {
    const std::size_t style = source.styles[begin];
    const StyleFont& font = getStyleFont(style);
    Font& drawing = *face.font;
    const std::size_t look = getLook(style, face);
    const Layout::Look& drawn = layout.looks[look];
    const float factor = font.size / drawing.getNativeSize();

    // Code keeps a glyph for every letter, so it never takes ligatures.
    std::vector<Font::ShapedGlyph>& shapedGlyphs = workspace.shapedGlyphs;
    shapedGlyphs.clear();
    const bool ligatures = options.ligatures && !isCode(style);

    // The families of the engine share the faces of the system with those of the app, whose shapers of plugins those faces hold.
    const bool pluginShapers = font.family == nullptr || font.family->getFaces().pluginShapers;
    drawing.shape({.text = source.text, .begin = begin, .end = end, .script = script, .language = options.language, .rightToLeft = level % 2 != 0, .ligatures = ligatures, .pluginShapers = pluginShapers}, shapedGlyphs);

    // The glyphs of a cluster keep their visual order, which sorting by cluster and then by place keeps without the buffer a stable sort takes.
    std::vector<std::size_t>& byCluster = workspace.clusterOrder;
    byCluster.resize(shapedGlyphs.size());
    std::iota(byCluster.begin(), byCluster.end(), std::size_t{0});
    std::ranges::sort(byCluster, {}, [&shapedGlyphs](std::size_t index) { return std::make_pair(shapedGlyphs[index].cluster, index); });

    std::size_t next = 0;
    while (next < byCluster.size()) {
        const std::size_t cluster = shapedGlyphs[byCluster[next]].cluster;
        std::size_t last = next;
        while (last < byCluster.size() && shapedGlyphs[byCluster[last]].cluster == cluster) {
            ++last;
        }

        Piece piece{.kind = Piece::Kind::Cluster, .style = style, .look = look, .begin = cluster, .end = last < byCluster.size() ? shapedGlyphs[byCluster[last]].cluster : end, .firstGlyph = glyphs.size(), .level = level};
        const auto codePoints = std::u32string_view(source.text).substr(piece.begin, piece.end - piece.begin);
        const bool visible = !std::ranges::all_of(codePoints, &Segmenter::isInvisible);

        // The cluster reaches as high and as low as the metrics of its font, or as its ink where a glyph, such as a stacked mark, passes them.
        float pen = 0.0F;
        float inkTop = 0.0F;
        float inkBottom = 0.0F;
        for (; visible && next < last; ++next) {
            const Font::ShapedGlyph& shaped = shapedGlyphs[byCluster[next]];
            const Font::Glyph& glyph = drawing.getGlyph(shaped.index);
            const math::Vec2 offset = math::Vec2{pen, 0.0F} + shaped.offset * factor;
            if (!glyph.ink.isEmpty()) {
                inkTop = std::min(inkTop, offset.y + glyph.ink.y * factor);
                inkBottom = std::max(inkBottom, offset.y + glyph.ink.getBottom() * factor);
            }

            glyphs.push_back({.glyph = glyph, .index = shaped.index, .factor = factor, .offset = offset});
            pen += shaped.advance * factor;
        }

        next = last;
        const float ascent = drawing.getAscent(font.size);
        piece.glyphCount = glyphs.size() - piece.firstGlyph;
        piece.advance = visible ? pen + drawn.weight * 2.0F + drawn.emboldenOffset : 0.0F;
        piece.ascent = std::max(ascent, -inkTop);
        piece.descent = std::max(drawing.getLineHeight(font.size) - ascent, inkBottom);
        piece.space = std::ranges::all_of(codePoints, &Segmenter::isSpace);

        // The place of a letter whose font is still looked up stays empty.
        if (face.blank) {
            glyphs.resize(piece.firstGlyph);
            piece.glyphCount = 0;
        }

        pieces.push_back(std::move(piece));
    }
}

bool LayoutBuilder::isCode(std::size_t style) const noexcept {
    return options.code || document.styles[style].mono;
}

// Every grapheme cluster picks the font that draws it, spaces and punctuation keeping the font before them, and runs of one style, font, level and script shape together with the whole paragraph as their context. Objects and line breaks stand alone, and a pause stays with the piece after it, so a line never wraps between them. Runs of code break only between their tokens.
void LayoutBuilder::shape(const Source& source, const BidiParagraph& bidi, std::vector<Piece>& pieces, std::vector<PlacedGlyph>& glyphs) {
    const std::u32string_view text = source.text;
    std::vector<std::uint32_t>& scripts = workspace.scripts;
    std::vector<bool>& graphemes = workspace.graphemes;
    std::vector<Segmenter::Break>& breaks = workspace.breaks;
    workspace.segmenter.findScripts(text, scripts);
    workspace.segmenter.findGraphemeStarts(text, graphemes);
    workspace.segmenter.findLineBreaks(text, options.language, breaks);
    for (std::size_t codeBegin = 0; codeBegin < text.size();) {
        std::size_t codeEnd = codeBegin;
        while (codeEnd < text.size() && isCode(source.styles[codeEnd])) {
            ++codeEnd;
        }

        if (codeEnd > codeBegin) {
            Segmenter::keepCode(text, codeBegin, codeEnd, breaks);
        }

        codeBegin = codeEnd + 1;
    }

    // A code point makes at most one piece and most often one glyph, so the lists take their room once.
    pieces.clear();
    pieces.reserve(text.size() + source.pauses.size());
    glyphs.reserve(glyphs.size() + text.size());
    std::size_t nextPause = 0;
    // clang-format off
    const auto add = [&](Piece piece) {
        piece.breakBefore = piece.begin > 0 ? breaks[piece.begin - 1] : Segmenter::Break::Never;
        const std::size_t firstPause = pieces.size();

        for (; nextPause < source.pauses.size() && source.pauses[nextPause].first <= piece.begin; ++nextPause) {
            pieces.push_back({.kind = Piece::Kind::Pause, .style = piece.style, .begin = piece.begin, .end = piece.begin, .pause = source.pauses[nextPause].second});
        }

        if (pieces.size() > firstPause) {
            pieces[firstPause].breakBefore = std::exchange(piece.breakBefore, Segmenter::Break::Never);
        }

        pieces.push_back(std::move(piece));
    };
    // clang-format on

    std::vector<Piece>& shaped = workspace.shaped;
    std::size_t runBegin = 0;
    FontFamily::Selection runFace;
    Font* previous = nullptr;
    std::size_t index = 0;
    while (index < text.size()) {
        std::size_t clusterEnd = index + 1;
        while (clusterEnd < text.size() && !graphemes[clusterEnd]) {
            ++clusterEnd;
        }

        const std::u32string_view cluster = text.substr(index, clusterEnd - index);
        const bool object = text[index] == kObject && source.objects.contains(index);
        const bool lineBreak = text[index] == kLineSeparator;

        FontFamily::Selection face;
        if (!object && !lineBreak) {
            const StyleFont& font = getStyleFont(source.styles[index]);
            const bool common = std::ranges::all_of(cluster, &Segmenter::isCommon);
            face = font.family != nullptr ? font.family->resolve(font.face, cluster, font.bold, font.italic, common ? previous : nullptr) : font.face;
            previous = face.font;
            layout.waitingForFonts = layout.waitingForFonts || face.loading;
        }

        // A run ends before an object, a line break, or a change of style, font, level or script.
        const bool continues = index > runBegin && !object && !lineBreak && face.font == runFace.font && face.blank == runFace.blank && source.styles[index] == source.styles[runBegin] && bidi.getLevel(index) == bidi.getLevel(runBegin) && scripts[index] == scripts[runBegin];
        if (!continues && index > runBegin && runFace.font != nullptr) {
            shaped.clear();
            shapeRun(source, runBegin, index, runFace, bidi.getLevel(runBegin), scripts[runBegin], shaped, glyphs);

            for (Piece& piece : shaped) {
                add(std::move(piece));
            }
        }

        if (!continues) {
            runBegin = index;
            runFace = face;
        }

        if (object) {
            Piece piece = measureImage(*source.objects.at(index));
            piece.begin = index;
            piece.end = clusterEnd;
            piece.level = bidi.getLevel(index);
            add(std::move(piece));
            runBegin = clusterEnd;
            runFace = {};
        } else if (lineBreak) {
            add({.kind = Piece::Kind::LineBreak, .style = source.styles[index], .begin = index, .end = clusterEnd, .level = bidi.getLevel(index)});
            runBegin = clusterEnd;
            runFace = {};
        }

        index = clusterEnd;
    }

    if (runFace.font != nullptr && runBegin < text.size()) {
        shaped.clear();
        shapeRun(source, runBegin, text.size(), runFace, bidi.getLevel(runBegin), scripts[runBegin], shaped, glyphs);

        for (Piece& piece : shaped) {
            add(std::move(piece));
        }
    }

    for (; nextPause < source.pauses.size(); ++nextPause) {
        pieces.push_back({.kind = Piece::Kind::Pause, .begin = text.size(), .end = text.size(), .pause = source.pauses[nextPause].second});
    }
}

// Centered objects center on the middle of the text of their style, and top and bottom ones take their place once the line knows its height.
LayoutBuilder::Piece LayoutBuilder::measureObject(std::size_t style, graphics::Texture texture, math::Rect2D source, math::Vec2 extent, math::Color tint, RichTextDocument::VerticalAlign align) {
    const StyleFont& font = getStyleFont(style);
    const float ascent = font.face.font->getAscent(font.size);
    const float descent = font.face.font->getLineHeight(font.size) - ascent;
    Piece piece{.kind = Piece::Kind::Image, .style = style, .advance = extent.x, .texture = std::move(texture), .source = source, .extent = extent, .tint = tint, .align = align};

    using Align = RichTextDocument::VerticalAlign;
    if (align == Align::Baseline) {
        piece.ascent = extent.y;
    } else if (align == Align::Center) {
        piece.lift = (ascent - descent) * 0.5F;
        piece.ascent = piece.lift + extent.y * 0.5F;
        piece.descent = extent.y * 0.5F - piece.lift;
    }

    return piece;
}

// An image keeps the shape of its region when the markup gives only one side, and an icon without a size of its own is as tall as its text.
LayoutBuilder::Piece LayoutBuilder::measureImage(const RichTextDocument::Inline& item) {
    // clang-format off
    const auto fit = [this](math::Vec2 natural, std::optional<float> width, std::optional<float> height) {
        const float ratio = natural.y > 0.0F ? natural.x / natural.y : 1.0F;

        if (width && height) {
            return math::Vec2{*width, *height} * options.scale;
        }

        if (width) {
            return math::Vec2{*width, ratio > 0.0F ? *width / ratio : 0.0F} * options.scale;
        }

        if (height) {
            return math::Vec2{*height * ratio, *height} * options.scale;
        }

        return natural;
    };
    // clang-format on

    if (item.kind == RichTextDocument::Inline::Kind::Image) {
        const RichTextDocument::Image& image = document.images[item.object];
        if (!options.images) {
            throw std::invalid_argument("The rich text has no image source for \"[img=" + image.path + "]\".");
        }

        graphics::Texture texture = options.images(image.path);
        if (!texture.isValid()) {
            layout.waitingForImages = true;
        }

        const math::Rect2D source = image.region.value_or(texture.isValid() ? math::Rect2D{0.0F, 0.0F, texture.getSize().x, texture.getSize().y} : math::Rect2D{});
        const math::Vec2 extent = fit(source.getSize() * options.scale, image.width, image.height);
        return measureObject(item.style, std::move(texture), source, extent, image.color, image.align);
    }

    const RichTextDocument::Icon& icon = document.icons[item.object];
    const RichTextRegistry::Icon* registered = registry != nullptr ? registry->findIcon(icon.name) : nullptr;
    if (registered == nullptr) {
        throw std::invalid_argument("The rich text uses the icon \"" + icon.name + "\", which is not there. Add the icon with \"text.addIcon\".");
    }

    const math::Vec2 shape = registered->source.getSize();
    const float textSize = getStyleFont(item.style).size;
    const math::Vec2 natural = registered->size.isZero() ? math::Vec2{shape.y > 0.0F ? textSize * shape.x / shape.y : textSize, textSize} : registered->size * options.scale;
    return measureObject(item.style, registered->texture, registered->source, fit(natural, icon.width, icon.height), icon.color, icon.align);
}

// A drop cap or a list marker reads in the direction of its paragraph and never wraps, so it keeps its pieces in reading order and the order they stand in from the left.
void LayoutBuilder::shapeAside(Flow& flow, std::u32string_view text, std::size_t style, std::vector<Piece>& pieces, std::vector<std::size_t>& order) {
    Source& source = workspace.aside;
    source.clear();
    source.text.assign(text);
    source.styles.assign(text.size(), style);

    BidiParagraph& bidi = workspace.asideBidi;
    bidi.analyze(source.text, flow.rightToLeft ? Direction::RightToLeft : Direction::LeftToRight);
    shape(source, bidi, pieces, flow.glyphs);
    order.clear();
    orderPieces(pieces, 0, pieces.size(), bidi, order);
}

// A line may wrap, or must end, before a piece where the Unicode line breaking rules say so, and a pause stays with what follows it, so the line breaks before the pause.
Segmenter::Break LayoutBuilder::breakBefore(const std::vector<Piece>& pieces, std::size_t index) noexcept {
    return index > 0 && pieces[index - 1].kind != Piece::Kind::Pause ? pieces[index].breakBefore : Segmenter::Break::Never;
}

// The breaks that end a segment, where an overflow break and a hyphenated one stay inside their word.
bool LayoutBuilder::isBreak(Segmenter::Break kind) noexcept {
    return kind == Segmenter::Break::Allowed || kind == Segmenter::Break::Mandatory;
}

// Adds the drawable pieces of a line from left to right to the order: the runs of the line in the order the bidirectional algorithm shows them, each read forward or backward by the direction of its level.
void LayoutBuilder::orderPieces(const std::vector<Piece>& pieces, std::size_t begin, std::size_t end, const BidiParagraph& bidi, std::vector<std::size_t>& order) {
    std::size_t first = end;
    std::size_t last = begin;
    for (std::size_t index = begin; index < end; ++index) {
        if (pieces[index].kind != Piece::Kind::Pause) {
            first = std::min(first, index);
            last = index + 1;
        }
    }

    if (first >= last) {
        return;
    }

    std::vector<BidiParagraph::Run>& runs = workspace.runs;
    bidi.findVisualRuns(pieces[first].begin, pieces[last - 1].end, runs);
    for (const BidiParagraph::Run& run : runs) {
        const std::size_t start = order.size();

        for (std::size_t index = first; index < last; ++index) {
            const Piece& piece = pieces[index];
            const bool drawable = piece.kind == Piece::Kind::Cluster || piece.kind == Piece::Kind::Image;
            if (drawable && piece.begin >= run.begin && piece.begin < run.end) {
                order.push_back(index);
            }
        }

        if (run.level % 2 != 0) {
            std::reverse(order.begin() + static_cast<std::ptrdiff_t>(start), order.end());
        }
    }
}

void LayoutBuilder::closeLine(Flow& flow, Line& line, float& top) const {
    using Align = RichTextDocument::VerticalAlign;
    float ascent = 0.0F;
    float descent = 0.0F;
    bool measured = false;
    for (std::size_t index = line.begin; index < line.end; ++index) {
        const Piece& piece = flow.pieces[index];
        if (piece.kind == Piece::Kind::Cluster || (piece.kind == Piece::Kind::Image && piece.align != Align::Top && piece.align != Align::Bottom)) {
            ascent = std::max(ascent, piece.ascent);
            descent = std::max(descent, piece.descent);
            measured = true;
        }
    }

    if (!measured) {
        ascent = flow.emptyAscent;
        descent = flow.emptyDescent;
    }

    for (std::size_t index = line.begin; index < line.end; ++index) {
        const Piece& piece = flow.pieces[index];
        if (piece.kind == Piece::Kind::Image && piece.align == Align::Top) {
            descent = std::max(descent, piece.extent.y - ascent);
        } else if (piece.kind == Piece::Kind::Image && piece.align == Align::Bottom) {
            ascent = std::max(ascent, piece.extent.y - descent);
        }
    }

    line.ascent = std::max(ascent, uniformAscent);
    line.descent = std::max(descent, uniformDescent);
    line.top = top;
    top += (line.ascent + line.descent) * options.lineSpacing;
    flow.lines.push_back(line);
}

// Lines wrap as far as they go, and then the balance of the text evens them out where it asks for it.
void LayoutBuilder::breakLines(Flow& flow, float available) {
    wrapLines(flow, available, {});

    if (available <= 0.0F || flow.lines.size() < 2) {
        return;
    }

    switch (options.balance) {
    case Balance::None:
        break;
    case Balance::LastLine:
        keepLastWords(flow, available);
        break;
    case Balance::AllLines:
        evenLines(flow, available);
        break;
    }
}

// A line that ends its paragraph or a line break and holds one word alone takes the last word of the wrapped line before it, when that line keeps a word of its own and both words fit on the last line, so the lines wrap again with a break before that word.
void LayoutBuilder::keepLastWords(Flow& flow, float available) {
    const std::vector<Piece>& pieces = flow.pieces;
    std::vector<std::size_t>& forcedBreaks = workspace.forcedBreaks;
    forcedBreaks.clear();
    for (std::size_t index = 1; index < flow.lines.size(); ++index) {
        const Line& line = flow.lines[index];
        const Line& previous = flow.lines[index - 1];
        if (line.wrapped || !previous.wrapped || countWords(pieces, line) != 1) {
            continue;
        }

        std::size_t firstVisible = previous.begin;
        while (firstVisible < previous.end && !isVisible(pieces[firstVisible])) {
            ++firstVisible;
        }

        std::size_t word = previous.end - 1;
        while (word > firstVisible && breakBefore(pieces, word) != Segmenter::Break::Allowed) {
            --word;
        }

        if (word <= firstVisible) {
            continue;
        }

        float width = 0.0F;
        for (std::size_t piece = word; piece < line.visibleEnd; ++piece) {
            width += pieces[piece].advance;
        }

        if (width <= available - line.shift) {
            forcedBreaks.push_back(word);
        }
    }

    if (!forcedBreaks.empty()) {
        wrapLines(flow, available, forcedBreaks);
    }
}

// The narrowest width that keeps the count of lines, which halving the range between the widest unbreakable run and the available width finds. A run wider than the available width splits, so the search never goes past that width.
void LayoutBuilder::evenLines(Flow& flow, float available) {
    const std::size_t count = flow.lines.size();
    float narrow = std::min(flow.minWidth, available);
    float wide = available;
    for (int step = 0; step < kBalanceSteps; ++step) {
        const float middle = (narrow + wide) * 0.5F;
        wrapLines(flow, middle, {});

        if (flow.lines.size() > count) {
            narrow = middle;
        } else {
            wide = middle;
        }
    }

    wrapLines(flow, wide, {});
}

// A word starts at a piece that draws after a break a line may take between words.
std::size_t LayoutBuilder::countWords(const std::vector<Piece>& pieces, const Line& line) noexcept {
    std::size_t words = 0;
    bool apart = true;
    for (std::size_t index = line.begin; index < line.visibleEnd; ++index) {
        apart = apart || (index > line.begin && breakBefore(pieces, index) == Segmenter::Break::Allowed);
        if (apart && isVisible(pieces[index])) {
            ++words;
            apart = false;
        }
    }

    return words;
}

bool LayoutBuilder::isVisible(const Piece& piece) noexcept {
    return (piece.kind == Piece::Kind::Cluster && !piece.space) || piece.kind == Piece::Kind::Image;
}

// Greedy wrapping between segments, the runs of pieces from one break opportunity to the next, which also ends a line before every forced break. A segment wider than a whole line wraps at the last overflow break that fits, such as after a slash of a path, or between its clusters where it has none, and every line keeps at least one piece. A segment that does not fit in the rest of its line splits at the last hyphenated break whose hyphen still fits there, or moves to the next line and splits there when it is wider than that line too. A mandatory break, such as the one after a vertical tab or a form feed, ends the line. Lines beside a drop cap and the lines after the first of a hanging indent are shorter. The narrowest the paragraph can get is its widest run of pieces between breaks of any kind, overflow breaks included, with the hyphen of a hyphenated one.
void LayoutBuilder::wrapLines(Flow& flow, float available, std::span<const std::size_t> forced) {
    const std::vector<Piece>& pieces = flow.pieces;
    const bool bounded = available > 0.0F;
    float top = 0.0F;
    float penX = 0.0F;
    Line line;
    std::size_t nextForced = 0;
    flow.lines.clear();

    // clang-format off
    const auto start = [&](std::size_t begin) {
        const float hang = flow.lines.empty() ? 0.0F : flow.hangShift;

        if (flow.lines.size() == 1 && !flow.dropCap.empty()) {
            placeDropCap(flow);
        }

        const bool besideDropCap = !flow.dropCap.empty() && (flow.lines.empty() || top < flow.dropCapReach);
        line = Line{.begin = begin, .end = begin, .visibleEnd = begin, .top = top, .shift = std::max(besideDropCap ? flow.dropCapShift : 0.0F, hang)};
        penX = 0.0F;
    };
    // clang-format on

    start(0);
    std::size_t cursor = 0;
    while (cursor < pieces.size()) {
        if (pieces[cursor].kind == Piece::Kind::LineBreak) {
            line.end = cursor + 1;
            closeLine(flow, line, top);
            start(cursor + 1);
            ++cursor;
            continue;
        }

        if (line.end > line.begin && breakBefore(pieces, cursor) == Segmenter::Break::Mandatory) {
            closeLine(flow, line, top);
            start(cursor);
        }

        while (nextForced < forced.size() && forced[nextForced] < cursor) {
            ++nextForced;
        }

        if (line.end > line.begin && nextForced < forced.size() && forced[nextForced] == cursor) {
            line.wrapped = true;
            closeLine(flow, line, top);
            start(cursor);
        }

        std::size_t segmentEnd = cursor + 1;
        while (segmentEnd < pieces.size() && pieces[segmentEnd].kind != Piece::Kind::LineBreak && !isBreak(breakBefore(pieces, segmentEnd))) {
            ++segmentEnd;
        }

        float total = 0.0F;
        float visible = 0.0F;
        float part = 0.0F;
        std::size_t visibleEnd = cursor;
        for (std::size_t index = cursor; index < segmentEnd; ++index) {
            total += pieces[index].advance;
            const Segmenter::Break joint = index > cursor ? breakBefore(pieces, index) : Segmenter::Break::Never;
            if (joint == Segmenter::Break::Hyphenated) {
                flow.minWidth = std::max(flow.minWidth, part + flow.hyphens[findHyphen(flow, index - 1)].advance);
            }

            const bool parted = joint == Segmenter::Break::Overflow || joint == Segmenter::Break::Hyphenated;
            part = parted ? pieces[index].advance : part + pieces[index].advance;
            if (isVisible(pieces[index])) {
                visible = total;
                visibleEnd = index + 1;
                flow.minWidth = std::max(flow.minWidth, part);
            }
        }

        if (bounded && penX + visible > available - line.shift) {
            const std::size_t split = splitWord(flow, line, cursor, segmentEnd, penX, available - line.shift);
            if (split > cursor) {
                closeLine(flow, line, top);
                start(split);
                cursor = split;
                continue;
            }
        }

        if (bounded && line.end > line.begin && penX + visible > available - line.shift) {
            line.wrapped = true;
            closeLine(flow, line, top);
            start(cursor);

            // A segment wider than its new line too looks for its hyphenated breaks again, which have the whole line now.
            if (visible > available - line.shift) {
                continue;
            }
        }

        if (bounded && line.end == line.begin && visible > available - line.shift) {
            std::size_t fit = cursor + 1;
            float width = pieces[cursor].advance;
            std::size_t joint = cursor;
            float jointWidth = 0.0F;
            while (fit < segmentEnd && width + pieces[fit].advance <= available - line.shift) {
                if (breakBefore(pieces, fit) == Segmenter::Break::Overflow) {
                    joint = fit;
                    jointWidth = width;
                }

                width += pieces[fit].advance;
                ++fit;
            }

            if (fit < segmentEnd && breakBefore(pieces, fit) == Segmenter::Break::Overflow) {
                joint = fit;
                jointWidth = width;
            }

            if (fit < segmentEnd && joint > cursor) {
                fit = joint;
                width = jointWidth;
            }

            if (fit < segmentEnd) {
                line.end = fit;
                line.visibleEnd = fit;
                line.width = width;
                line.wrapped = true;
                closeLine(flow, line, top);
                start(fit);
                cursor = fit;
                continue;
            }
        }

        line.end = segmentEnd;
        if (visible > 0.0F) {
            line.width = penX + visible;
            line.visibleEnd = visibleEnd;
        }

        penX += total;
        cursor = segmentEnd;
    }

    closeLine(flow, line, top);
}

// Ends the line at the last hyphenated break of a segment that fits in the room with its hyphen, and returns the piece that the next line starts at, or the start of the segment where none fits.
std::size_t LayoutBuilder::splitWord(Flow& flow, Line& line, std::size_t begin, std::size_t end, float pen, float room) {
    std::size_t split = begin;
    float width = pen;
    for (std::size_t index = begin + 1; index < end; ++index) {
        width += flow.pieces[index - 1].advance;
        if (width > room) {
            break;
        }

        if (breakBefore(flow.pieces, index) != Segmenter::Break::Hyphenated) {
            continue;
        }

        const std::size_t hyphen = findHyphen(flow, index - 1);
        const float ended = width + flow.hyphens[hyphen].advance;
        if (ended <= room) {
            split = index;
            line.end = index;
            line.visibleEnd = index;
            line.width = ended;
            line.wrapped = true;
            line.hyphen = hyphen;
        }
    }

    return split;
}

// The hyphen that a line shows after a piece, in the look and the direction of the piece, or in the font of its style where the font of the piece holds no hyphen. The paragraph keeps one for each look and direction.
std::size_t LayoutBuilder::findHyphen(Flow& flow, std::size_t piece) {
    const Piece& before = flow.pieces[piece];
    FontFamily::Selection face = getStyleFont(before.style).face;
    if (before.kind == Piece::Kind::Cluster) {
        Font* font = layout.looks[before.look].font;
        face = font == face.font || (!font->hasGlyph(kHyphen) && !font->hasGlyph(U'-')) ? face : FontFamily::Selection{.font = font};
    }

    const std::size_t look = getLook(before.style, face);
    const auto kept = std::ranges::find_if(flow.hyphens, [&](const Piece& hyphen) { return hyphen.look == look && hyphen.level == before.level; });
    if (kept != flow.hyphens.end()) {
        return static_cast<std::size_t>(kept - flow.hyphens.begin());
    }

    Source& source = workspace.aside;
    source.clear();
    source.text.assign(1, face.font->hasGlyph(kHyphen) ? kHyphen : U'-');
    source.styles.assign(1, before.style);
    shapeRun(source, 0, 1, face, before.level, kCommonScript, flow.hyphens, flow.glyphs);
    return flow.hyphens.size() - 1;
}

// The top of the drop cap lines up with the capitals of the first line, and the lines whose capitals start above its foot stand beside it.
void LayoutBuilder::placeDropCap(Flow& flow) {
    const Line& first = flow.lines.front();
    float capHeight = 0.0F;
    for (std::size_t index = first.begin; index < first.end; ++index) {
        const Piece& piece = flow.pieces[index];
        if (piece.kind == Piece::Kind::Cluster) {
            const StyleFont& font = getStyleFont(piece.style);
            capHeight = std::max(capHeight, font.face.font->getCapHeight(font.size));
        }
    }

    const float capitalsTop = capHeight > 0.0F ? first.ascent - capHeight : 0.0F;
    flow.dropCapBaseline = first.top + capitalsTop + flow.dropCapCapHeight;
    flow.dropCapReach = flow.dropCapBaseline - capitalsTop;
}

void LayoutBuilder::measureText(float width, Blocks& blocks) {
    if (!plainText) {
        measureBlocks(document.paragraphs, width, blocks);
        return;
    }

    blocks.clear();
    const std::u32string_view text = *plainText;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = findParagraphEnd(text, start);
        measurePlainParagraph(text.substr(start, end - start), width, blocks.add());
        start = end + 1;
    }
}

void LayoutBuilder::measureBlocks(const std::vector<RichTextDocument::Paragraph>& paragraphs, float width, Blocks& blocks) {
    blocks.clear();
    for (const RichTextDocument::Paragraph& paragraph : paragraphs) {
        Block& block = blocks.add();
        switch (paragraph.kind) {
        case RichTextDocument::Paragraph::Kind::Text:
            measureParagraph(paragraph, width, block);
            break;
        case RichTextDocument::Paragraph::Kind::Rule:
            measureRule(paragraph, block);
            break;
        case RichTextDocument::Paragraph::Kind::Table:
            measureTable(paragraph, width, block);
            break;
        }
    }
}

void LayoutBuilder::measureParagraph(const RichTextDocument::Paragraph& paragraph, float width, Block& block) {
    // The paragraph becomes one text, where an object replacement character stands for each image or icon and a line separator for each line break.
    Source& source = workspace.source;
    source.clear();
    for (const RichTextDocument::Inline& item : paragraph.inlines) {
        switch (item.kind) {
        case RichTextDocument::Inline::Kind::Text:
            source.text += item.text;
            source.styles.insert(source.styles.end(), item.text.size(), item.style);
            break;
        case RichTextDocument::Inline::Kind::Image:
        case RichTextDocument::Inline::Kind::Icon:
            source.objects.emplace(source.text.size(), &item);
            source.text += kObject;
            source.styles.push_back(item.style);
            break;
        case RichTextDocument::Inline::Kind::LineBreak:
            source.text += kLineSeparator;
            source.styles.push_back(item.style);
            break;
        case RichTextDocument::Inline::Kind::Pause:
            source.pauses.emplace_back(source.text.size(), item.seconds);
            break;
        }
    }

    measureFlow(paragraph, paragraph.inlines.empty() ? std::nullopt : std::optional(paragraph.inlines.front().style), width, block);
}

// A paragraph of plain text takes the one style of the text and the settings of a paragraph of rich text without any of its own.
void LayoutBuilder::measurePlainParagraph(std::u32string_view text, float width, Block& block) {
    Source& source = workspace.source;
    source.clear();
    source.text.assign(text);
    source.styles.assign(text.size(), 0);
    measureFlow(workspace.plainParagraph, text.empty() ? std::nullopt : std::optional<std::size_t>(0), width, block);
}

// An empty line is as tall as the text of its paragraph would be, in the style of its first part, or as the base text when it has none.
void LayoutBuilder::measureFlow(const RichTextDocument::Paragraph& paragraph, std::optional<std::size_t> firstStyle, float width, Block& block) {
    block.paragraph = &paragraph;
    Flow& flow = block.flow;
    const Source& source = workspace.source;
    BidiParagraph& bidi = workspace.bidi;
    bidi.analyze(source.text, getDirection(paragraph));
    flow.rightToLeft = bidi.isRightToLeft();
    shape(source, bidi, flow.pieces, flow.glyphs);
    flow.text = source.text;

    const Font* emptyFont = family != nullptr ? family->getFaces().regular.get() : loneFont;
    float emptySize = options.size * options.scale;
    if (firstStyle) {
        const StyleFont& first = getStyleFont(*firstStyle);
        emptyFont = first.face.font;
        emptySize = first.size;
    }

    flow.emptyAscent = emptyFont->getAscent(emptySize);
    flow.emptyDescent = emptyFont->getLineHeight(emptySize) - flow.emptyAscent;

    if (paragraph.dropCap) {
        flow.dropCapText = paragraph.dropCap->text;
        shapeAside(flow, paragraph.dropCap->text, paragraph.dropCap->style, flow.dropCap, flow.dropCapOrder);
        float dropCapWidth = 0.0F;
        for (const Piece& piece : flow.dropCap) {
            const StyleFont& font = getStyleFont(piece.style);
            dropCapWidth += piece.advance;
            flow.dropCapAscent = std::max(flow.dropCapAscent, piece.ascent);
            flow.dropCapDescent = std::max(flow.dropCapDescent, piece.descent);
            flow.dropCapCapHeight = std::max(flow.dropCapCapHeight, font.face.font->getCapHeight(font.size));
        }

        flow.dropCapShift = dropCapWidth + paragraph.dropCap->margin * options.scale;
    }

    if (!paragraph.marker.empty()) {
        shapeAside(flow, paragraph.marker, paragraph.markerStyle, flow.marker, flow.markerOrder);
    }

    const float indent = paragraph.indent * getIndentUnit();
    flow.hangShift = paragraph.hang * getIndentUnit();
    breakLines(flow, width > 0.0F ? std::max(width - indent, 1.0F) : 0.0F);

    for (Line& line : flow.lines) {
        line.orderBegin = flow.order.size();
        orderPieces(flow.pieces, line.begin, line.end, bidi, flow.order);
        line.orderEnd = flow.order.size();
        flow.naturalWidth = std::max(flow.naturalWidth, line.shift + line.width);
    }

    if (!flow.dropCap.empty()) {
        placeDropCap(flow);
    }

    const Line& last = flow.lines.back();
    const float linesHeight = last.top + (last.ascent + last.descent) * options.lineSpacing;
    const float dropCapBottom = flow.dropCap.empty() ? 0.0F : flow.dropCapBaseline + flow.dropCapDescent;
    block.height = std::max(linesHeight, dropCapBottom);
    block.trailing = linesHeight >= dropCapBottom ? (last.ascent + last.descent) * (options.lineSpacing - 1.0F) : 0.0F;
    block.naturalWidth = indent + flow.naturalWidth;
    block.minWidth = indent + std::max(flow.minWidth, flow.dropCapShift);
}

void LayoutBuilder::takeTallest(const Blocks& blocks) {
    for (const Block& block : blocks) {
        for (const Line& line : block.flow.lines) {
            uniformAscent = std::max(uniformAscent, line.ascent);
            uniformDescent = std::max(uniformDescent, line.descent);
        }

        if (!block.table) {
            continue;
        }

        for (const Blocks& cell : block.table->cells) {
            takeTallest(cell);
        }
    }
}

void LayoutBuilder::measureRule(const RichTextDocument::Paragraph& paragraph, Block& block) const {
    const float margin = options.size * options.scale * kRuleMarginEms;
    block.paragraph = &paragraph;
    block.height = paragraph.ruleThickness * options.scale + margin * 2.0F;
}

// Columns take the width their content wants. When the table would be wider than the text, each column gives up room in proportion to how far it can shrink before its widest word no longer fits. A table reads in its own direction, or else in the one that the options give tables, or else in that of its first paragraph, so its first column stands at the right of a right-to-left table.
void LayoutBuilder::measureTable(const RichTextDocument::Paragraph& paragraph, float width, Block& block) {
    const RichTextDocument::Table& table = document.tables[paragraph.table];
    const std::size_t columns = table.columns;
    std::vector<float> natural(columns, 0.0F);
    std::vector<float> minimum(columns, 0.0F);
    std::optional<bool> firstRightToLeft;
    Blocks unbounded;
    for (std::size_t index = 0; index < table.cells.size(); ++index) {
        const RichTextDocument::Cell& cell = table.cells[index];
        const float padding = cell.padding * options.scale * 2.0F;
        measureBlocks(cell.paragraphs, 0.0F, unbounded);
        for (const Block& measured : unbounded) {
            natural[index % columns] = std::max(natural[index % columns], measured.naturalWidth + padding);
            minimum[index % columns] = std::max(minimum[index % columns], measured.minWidth + padding);

            if (!firstRightToLeft && measured.paragraph->kind == RichTextDocument::Paragraph::Kind::Text) {
                firstRightToLeft = measured.flow.rightToLeft;
            }
        }
    }

    const float indent = paragraph.indent * getIndentUnit();
    const float available = width > 0.0F ? width - indent : 0.0F;
    const float naturalSum = std::accumulate(natural.begin(), natural.end(), 0.0F);
    const float minimumSum = std::accumulate(minimum.begin(), minimum.end(), 0.0F);
    const Direction own = getDirection(paragraph);
    const Direction direction = own == Direction::Auto ? options.tableDirection : own;
    TableBlock laid{.columns = natural, .rows = std::vector<float>((table.cells.size() + columns - 1) / columns, 0.0F), .rightToLeft = direction == Direction::Auto ? firstRightToLeft.value_or(false) : direction == Direction::RightToLeft};
    if (available > 0.0F && naturalSum > available) {
        const float share = minimumSum < available ? (available - minimumSum) / (naturalSum - minimumSum) : 0.0F;
        for (std::size_t column = 0; column < columns; ++column) {
            laid.columns[column] = minimum[column] + (natural[column] - minimum[column]) * share;
        }
    }

    for (std::size_t index = 0; index < table.cells.size(); ++index) {
        const RichTextDocument::Cell& cell = table.cells[index];
        const float padding = cell.padding * options.scale * 2.0F;
        Blocks& blocks = laid.cells.emplace_back();
        measureBlocks(cell.paragraphs, std::max(laid.columns[index % columns] - padding, 1.0F), blocks);
        float height = padding;
        for (const Block& measured : blocks) {
            height += measured.height;
        }

        if (!blocks.empty()) {
            height -= blocks.back().trailing;
        }

        laid.rows[index / columns] = std::max(laid.rows[index / columns], height);
    }

    block.paragraph = &paragraph;
    block.height = std::accumulate(laid.rows.begin(), laid.rows.end(), 0.0F);
    block.naturalWidth = indent + std::accumulate(laid.columns.begin(), laid.columns.end(), 0.0F);
    block.minWidth = indent + minimumSum;
    block.table = std::move(laid);
}

void LayoutBuilder::build() {
    clear(layout);
    workspace.styleFonts.assign(document.styles.size(), std::nullopt);
    workspace.looks.clear();
    if (options.family) {
        layout.families.push_back(options.family);
    }

    // Uniform lines take the tallest ascent and the tallest descent of every line of the text, table cells included, so the text breaks into lines again once it knows them.
    Blocks& blocks = workspace.blocks;
    measureText(options.maxWidth, blocks);
    if (options.lineHeight == LineHeight::Uniform) {
        takeTallest(blocks);
        measureText(options.maxWidth, blocks);
    }

    float width = std::max(options.maxWidth, 0.0F);
    if (options.maxWidth <= 0.0F) {
        for (const Block& block : blocks) {
            width = std::max(width, block.naturalWidth);
        }
    }

    std::size_t glyphs = 0;
    std::size_t characters = 0;
    for (const Block& block : blocks) {
        layout.minWidth = std::max(layout.minWidth, block.minWidth);
        layout.lineCount += block.table ? block.table->rows.size() : std::max<std::size_t>(block.flow.lines.size(), 1);
        glyphs += block.flow.glyphs.size();
        characters += block.flow.pieces.size() + block.flow.dropCap.size();
    }

    layout.glyphs.reserve(glyphs);
    layout.characters.reserve(characters);

    layout.size = {width, emitBlocks(blocks, {}, width)};
    findStarts(layout.links, &RichTextDocument::Style::link, document.links.size());
    findStarts(layout.hints, &RichTextDocument::Style::hint, document.hints.size());
}

float LayoutBuilder::emitBlocks(const Blocks& blocks, math::Vec2 origin, float width) {
    float y = origin.y;
    for (const Block& block : blocks) {
        switch (block.paragraph->kind) {
        case RichTextDocument::Paragraph::Kind::Text:
            emitParagraph(block, {origin.x, y}, width);
            break;
        case RichTextDocument::Paragraph::Kind::Rule:
            emitRule(block, {origin.x, y}, width);
            break;
        case RichTextDocument::Paragraph::Kind::Table:
            emitTable(block, {origin.x, y}, width);
            break;
        }
        y += block.height;
    }

    return y - origin.y - (blocks.empty() ? 0.0F : blocks.back().trailing);
}

std::size_t LayoutBuilder::addCharacter(const Piece& piece, std::size_t offset, bool rightToLeft) {
    layout.characters.push_back({.begin = offset + piece.begin, .end = offset + piece.end, .style = piece.style, .rightToLeft = rightToLeft, .pause = std::exchange(pendingPause, 0.0F), .speed = document.styles[piece.style].revealSpeed});
    return layout.characters.size() - 1;
}

void LayoutBuilder::findStarts(std::vector<Layout::Area>& areas, std::optional<std::size_t> RichTextDocument::Style::* subject, std::size_t count) const {
    if (areas.empty()) {
        return;
    }

    // The characters run from the last to the first, so the first one of each subject stays.
    std::vector<std::size_t> starts(count, 0);
    for (std::size_t character = layout.characters.size(); character-- > 0;) {
        const std::optional<std::size_t>& covering = document.styles[layout.characters[character].style].*subject;
        if (covering) {
            starts[*covering] = character;
        }
    }

    for (Layout::Area& area : areas) {
        area.firstCharacter = starts[area.index];
    }
}

// Characters count in reading order while every line draws its pieces from left to right. The indent, the drop cap and the list marker stand on the side the paragraph starts, the left of left-to-right text and the right of right-to-left text.
void LayoutBuilder::emitParagraph(const Block& block, math::Vec2 origin, float width) {
    const RichTextDocument::Paragraph& paragraph = *block.paragraph;
    const Flow& flow = block.flow;
    const bool rightToLeft = flow.rightToLeft;
    const float indent = paragraph.indent * getIndentUnit();
    const Alignment align = paragraph.align.value_or(options.align);
    const float room = std::max(width - indent, 0.0F);
    const float left = rightToLeft ? origin.x : origin.x + indent;
    const std::size_t textStart = textOffset + flow.dropCapText.size();

    // The drop cap reads first and stands at the top of the paragraph.
    std::vector<std::size_t>& dropCharacters = workspace.dropCharacters;
    dropCharacters.assign(flow.dropCap.size(), 0);
    float dropWidth = 0.0F;
    for (std::size_t index = 0; index < flow.dropCap.size(); ++index) {
        dropCharacters[index] = addCharacter(flow.dropCap[index], textOffset, rightToLeft);
        dropWidth += flow.dropCap[index].advance;
    }

    float dropX = rightToLeft ? left + room - dropWidth : left;
    const float dropBottom = flow.dropCapBaseline + flow.dropCapDescent;
    for (const std::size_t index : flow.dropCapOrder) {
        const Piece& piece = flow.dropCap[index];
        emitPiece(flow, flow.dropCapText, piece, {dropX, origin.y + flow.dropCapBaseline}, origin.y, dropBottom, dropCharacters[index]);
        layout.characters[dropCharacters[index]].box = {dropX, origin.y, piece.advance, dropBottom};
        dropX += piece.advance;
    }

    std::size_t lineStart = 0;
    for (std::size_t lineIndex = 0; lineIndex < flow.lines.size(); ++lineIndex) {
        const Line& line = flow.lines[lineIndex];
        const bool lastLine = lineIndex + 1 == flow.lines.size() || !line.wrapped;
        const Alignment resolved = resolveAlign(align, rightToLeft, lastLine);
        const float lineRoom = room - line.shift;
        const float lineTop = origin.y + line.top;
        const float baseline = lineTop + line.ascent;
        const float lineHeight = line.ascent + line.descent;

        // Characters take their numbers in reading order before the line places them.
        std::vector<std::size_t>& characters = workspace.characters;
        characters.assign(line.end - line.begin, 0);
        const std::size_t firstCharacter = layout.characters.size();

        for (std::size_t index = line.begin; index < line.end; ++index) {
            const Piece& piece = flow.pieces[index];
            if (piece.kind == Piece::Kind::Pause) {
                pendingPause += piece.pause;
            } else if (piece.kind == Piece::Kind::Cluster || piece.kind == Piece::Kind::Image) {
                characters[index - line.begin] = addCharacter(piece, textStart, piece.level % 2 != 0);
            }
        }

        float spacing = 0.0F;
        if (resolved == Alignment::Fill) {
            const auto spaces = std::count_if(flow.pieces.begin() + static_cast<std::ptrdiff_t>(line.begin), flow.pieces.begin() + static_cast<std::ptrdiff_t>(line.visibleEnd), [](const Piece& piece) { return piece.space; });
            spacing = spaces > 0 ? (lineRoom - line.width) / static_cast<float>(spaces) : 0.0F;
        }

        // The spaces a wrapped line ends with stand past its end, which is the left of a right-to-left line, so the visible text keeps its alignment.
        float trailing = 0.0F;
        for (std::size_t index = line.visibleEnd; index < line.end; ++index) {
            trailing += flow.pieces[index].kind == Piece::Kind::Cluster ? flow.pieces[index].advance : 0.0F;
        }

        const float contentLeft = left + (rightToLeft ? 0.0F : line.shift) + alignOffset(resolved, lineRoom, line.width);
        float x = rightToLeft ? contentLeft - trailing : contentLeft;

        // A list marker stands a small gap before the start of the text of the first line, wherever the line aligns, and shows with the first character of its item.
        if (lineIndex == 0 && !flow.marker.empty()) {
            float markerWidth = 0.0F;
            for (const Piece& piece : flow.marker) {
                markerWidth += piece.advance;
            }

            const float gap = options.size * options.scale * kMarkerGapEms;
            const float shown = resolved == Alignment::Fill ? lineRoom : line.width;
            float markerX = rightToLeft ? contentLeft + shown + line.shift + gap : contentLeft - line.shift - markerWidth - gap;
            for (const std::size_t index : flow.markerOrder) {
                emitPiece(flow, paragraph.marker, flow.marker[index], {markerX, baseline}, lineTop, lineHeight, firstCharacter);
                markerX += flow.marker[index].advance;
            }
        }

        std::vector<Placed>& placed = workspace.placed;
        placed.clear();
        for (const std::size_t index : std::span(flow.order).subspan(line.orderBegin, line.orderEnd - line.orderBegin)) {
            const Piece& piece = flow.pieces[index];
            const std::size_t character = characters[index - line.begin];
            float advance = piece.advance + (piece.space && index < line.visibleEnd ? spacing : 0.0F);
            float pieceX = x;

            // The hyphen of a split word belongs to the last character of the line, whose box, lines and links cover it.
            if (line.hyphen && index + 1 == line.end) {
                Piece hyphen = flow.hyphens[*line.hyphen];
                const bool leading = piece.level % 2 != 0;
                hyphen.begin = piece.begin;
                emitPiece(flow, flow.text, hyphen, {leading ? x : x + advance, baseline}, lineTop, lineHeight, character);
                pieceX = leading ? x + hyphen.advance : x;
                advance += hyphen.advance;
            }

            emitPiece(flow, flow.text, piece, {pieceX, baseline}, lineTop, lineHeight, character);
            layout.characters[character].box = {x, lineTop, advance, lineHeight};
            placed.push_back({.piece = index, .x = x, .width = line.hyphen && index + 1 == line.end ? advance : piece.advance, .character = character});
            x += advance;
        }

        // The line holds the code points from where the one before it ended to the end of its last piece.
        std::size_t lineEnd = lineStart;
        for (std::size_t index = line.begin; index < line.end; ++index) {
            lineEnd = std::max(lineEnd, flow.pieces[index].end);
        }

        layout.lines.push_back({.box = {contentLeft, lineTop, resolved == Alignment::Fill ? lineRoom : line.width, lineHeight}, .baseline = baseline, .firstCharacter = firstCharacter, .endCharacter = layout.characters.size(), .begin = textStart + lineStart, .end = textStart + lineEnd, .rightToLeft = rightToLeft});
        lineStart = lineEnd;
        emitDecorations(flow, line, placed, baseline);
    }

    textOffset = textStart + flow.text.size() + 1;
}

void LayoutBuilder::emitPiece(const Flow& flow, std::u32string_view text, const Piece& piece, math::Vec2 pen, float lineTop, float lineHeight, std::size_t character) {
    if (piece.kind == Piece::Kind::Image) {
        using Align = RichTextDocument::VerticalAlign;
        float top = pen.y - piece.lift - piece.extent.y * 0.5F;
        if (piece.align == Align::Top) {
            top = lineTop;
        } else if (piece.align == Align::Bottom) {
            top = lineTop + lineHeight - piece.extent.y;
        } else if (piece.align == Align::Baseline) {
            top = pen.y - piece.extent.y;
        }

        if (piece.texture.isValid() && !piece.extent.isZero()) {
            math::Color tint = piece.tint;
            tint.a *= document.styles[piece.style].alpha;
            layout.images.push_back({.texture = piece.texture, .rect = {pen.x, top, piece.extent.x, piece.extent.y}, .source = piece.source, .color = tint, .character = character});
        }

        return;
    }

    const Layout::Look& look = layout.looks[piece.look];
    for (std::size_t index = piece.firstGlyph; index < piece.firstGlyph + piece.glyphCount; ++index) {
        const PlacedGlyph& placed = flow.glyphs[index];
        if (!placed.glyph.visible) {
            continue;
        }

        layout.glyphs.push_back({
            .look = piece.look,
            .style = piece.style,
            .character = character,
            .index = placed.index,
            .codePoint = text[piece.begin],
            .position = {pen.x + look.weight + placed.offset.x + placed.glyph.offset.x * placed.factor, pen.y + placed.offset.y + placed.glyph.offset.y * placed.factor},
            .size = placed.glyph.source.getSize() * placed.factor,
            .baseline = pen.y + placed.offset.y,
            .source = placed.glyph.source,
            .page = placed.glyph.page,
            .color = getColor(document.styles[piece.style], options.color),
            .image = placed.glyph.image,
        });
    }
}

// Backgrounds, underlines, strikes, links and hints each merge the neighboring pieces of a line that share them into one rectangle, up to the last visible piece. Backgrounds and lines also split where the direction changes, so each grows with the reveal from the side its text starts.
void LayoutBuilder::emitDecorations(const Flow& flow, const Line& line, const std::vector<Placed>& placed, float baseline) {
    const float lineTop = baseline - line.ascent;
    const float lineHeight = line.ascent + line.descent;

    // clang-format off
    const auto runs = [&](const auto& keyOf, bool byDirection, const auto& emit) {
        std::size_t begin = 0;
        while (begin < placed.size()) {
            const Piece& first = flow.pieces[placed[begin].piece];
            const auto key = keyOf(first);
            std::size_t end = begin + 1;
            std::size_t lowest = placed[begin].character;
            std::size_t highest = placed[begin].character;
            while (end < placed.size() && placed[end].piece < line.visibleEnd && keyOf(flow.pieces[placed[end].piece]) == key && (!byDirection || flow.pieces[placed[end].piece].level == first.level)) {
                lowest = std::min(lowest, placed[end].character);
                highest = std::max(highest, placed[end].character);
                ++end;
            }

            if (key && placed[begin].piece < line.visibleEnd) {
                const float x = placed[begin].x;
                const float right = placed[end - 1].x + placed[end - 1].width;
                emit(*key, math::Rect2D{x, lineTop, right - x, lineHeight}, lowest, highest, first.level % 2 != 0);
            }

            begin = end;
        }
    };
    // clang-format on

    const auto styleOf = [this](const Piece& piece) -> const RichTextDocument::Style& { return document.styles[piece.style]; };
    runs([&](const Piece& piece) { return styleOf(piece).background; }, true, [&](math::Color color, const math::Rect2D& rect, std::size_t first, std::size_t last, bool rightToLeft) { addBox(Layout::Box::Kind::Background, rect, color, first, last, rightToLeft); });

    // clang-format off
    const auto decorate = [&](bool underline) {
        runs([&](const Piece& piece) -> std::optional<std::size_t> {
            const RichTextDocument::Style& style = styleOf(piece);
            const bool shown = underline ? style.underline || (style.link && options.underlineLinks) : style.strike;
            return shown ? std::optional<std::size_t>(piece.style) : std::nullopt;
        }, true, [&](std::size_t style, const math::Rect2D& rect, std::size_t first, std::size_t last, bool rightToLeft) {
            const float size = getStyleFont(style).size;
            const float thickness = std::max(1.0F, size * kDecorationThickness);
            const float y = underline ? baseline + size * kUnderlineOffset : baseline - size * kStrikeOffset;
            addBox(underline ? Layout::Box::Kind::Underline : Layout::Box::Kind::Strike, {rect.x, y - thickness * 0.5F, rect.width, thickness}, getColor(document.styles[style], options.color), first, last, rightToLeft);
        });
    };
    // clang-format on
    decorate(true);
    decorate(false);

    runs([&](const Piece& piece) { return styleOf(piece).link; }, false, [&](std::size_t link, const math::Rect2D& rect, std::size_t, std::size_t, bool) { layout.links.push_back({.rect = rect, .index = link}); });
    runs([&](const Piece& piece) { return styleOf(piece).hint; }, false, [&](std::size_t hint, const math::Rect2D& rect, std::size_t, std::size_t, bool) { layout.hints.push_back({.rect = rect, .index = hint}); });
}

void LayoutBuilder::addBox(Layout::Box::Kind kind, const math::Rect2D& rect, math::Color color, std::size_t firstCharacter, std::size_t lastCharacter, bool rightToLeft) {
    layout.boxes.push_back({.kind = kind, .rect = rect, .color = color, .firstCharacter = firstCharacter, .lastCharacter = lastCharacter, .rightToLeft = rightToLeft});
}

// A rule shows once the reveal reaches it, centered unless its paragraph aligns it, and its indent stands on the side its direction starts.
void LayoutBuilder::emitRule(const Block& block, math::Vec2 origin, float width) {
    const RichTextDocument::Paragraph& paragraph = *block.paragraph;
    const bool rightToLeft = getDirection(paragraph) == Direction::RightToLeft;
    const float indent = paragraph.indent * getIndentUnit();
    const float room = std::max(width - indent, 0.0F);
    const float length = room * paragraph.ruleWidth;
    const float left = rightToLeft ? origin.x : origin.x + indent;
    const float x = left + alignOffset(resolveAlign(paragraph.align.value_or(Alignment::Center), rightToLeft, false), room, length);
    const float margin = options.size * options.scale * kRuleMarginEms;
    const std::size_t next = layout.characters.size();
    addBox(Layout::Box::Kind::Rule, {x, origin.y + margin, length, paragraph.ruleThickness * options.scale}, paragraph.ruleColor.value_or(options.color), next, next);
}

void LayoutBuilder::emitTable(const Block& block, math::Vec2 origin, float width) {
    const RichTextDocument::Paragraph& paragraph = *block.paragraph;
    const RichTextDocument::Table& table = document.tables[paragraph.table];
    const TableBlock& laid = *block.table;
    const float indent = paragraph.indent * getIndentUnit();
    const float tableWidth = std::accumulate(laid.columns.begin(), laid.columns.end(), 0.0F);
    const float left = laid.rightToLeft ? origin.x + std::max(width - indent, tableWidth) - tableWidth : origin.x + indent;
    const float border = std::max(1.0F, options.scale);

    for (std::size_t index = 0; index < table.cells.size(); ++index) {
        const RichTextDocument::Cell& cell = table.cells[index];
        const std::size_t column = index % table.columns;
        const std::size_t row = index / table.columns;
        const float before = std::accumulate(laid.columns.begin(), laid.columns.begin() + static_cast<std::ptrdiff_t>(column), 0.0F);
        const float x = laid.rightToLeft ? left + tableWidth - before - laid.columns[column] : left + before;
        const float y = origin.y + std::accumulate(laid.rows.begin(), laid.rows.begin() + static_cast<std::ptrdiff_t>(row), 0.0F);
        const math::Rect2D area{x, y, laid.columns[column], laid.rows[row]};
        const std::size_t next = layout.characters.size();

        if (cell.background) {
            addBox(Layout::Box::Kind::CellBackground, area, *cell.background, next, next);
        }

        if (cell.border) {
            for (const math::Rect2D& edge : {math::Rect2D{area.x, area.y, area.width, border}, math::Rect2D{area.x, area.getBottom() - border, area.width, border}, math::Rect2D{area.x, area.y, border, area.height}, math::Rect2D{area.getRight() - border, area.y, border, area.height}}) {
                addBox(Layout::Box::Kind::CellBorder, edge, *cell.border, next, next);
            }
        }

        const float padding = cell.padding * options.scale;
        emitBlocks(laid.cells[index], {area.x + padding, area.y + padding}, std::max(area.width - padding * 2.0F, 0.0F));
    }
}

} // namespace haylen::text
