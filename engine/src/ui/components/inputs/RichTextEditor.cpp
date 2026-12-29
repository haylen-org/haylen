#include "ui/components/inputs/RichTextEditor.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/History.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

void RichTextEditor::describe(KindBuilder<RichTextEditor>& builder) {
    builder.name("RichTextEditor").parts({"surface", "text", "gutter", "scrollbar"});
    describeEditor(builder);
    builder.event<Formatted>();
    builder.custom<&RichTextEditor::readMarkup, &RichTextEditor::writeMarkup>("markup", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
}

RichTextEditor::RichTextEditor() : TextEditor(Defaults{.wrap = true, .lineNumbers = false, .font = Theme::Font::Body}) {
    record();
}

const text::History& RichTextEditor::getHistory() const noexcept {
    return getEditing().getHistory();
}

// Markup replaces the text with a new history, and a text that stays the same keeps its history while the formatting of its earlier revisions goes away.
void RichTextEditor::readMarkup(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (!reader.has(name)) {
        return;
    }

    std::string markup;
    reader.read(name, what, markup);
    Imported imported = importMarkup(reader, name, markup);
    if (!resetText(imported.text)) {
        formatting.snapshots.clear();
    }

    formatting.table = std::move(imported.table);
    formatting.spans.clear();
    for (const text::RangeSet::Range& span : imported.spans) {
        formatting.spans.add(span);
    }

    formatting.lists = std::move(imported.lists);
    formatting.shown = getEditing().getDocument();
    ++listsStamp;
    typingStyle.reset();
    record();
}

// Every paragraph of the markup is a line, and a line break inside a paragraph starts another line. The reader names the property in the sentence of a problem.
RichTextEditor::Imported RichTextEditor::importMarkup(const PropertyReader& reader, std::string_view name, std::string_view markup) {
    using Paragraph = text::RichTextDocument::Paragraph;
    using Inline = text::RichTextDocument::Inline;
    text::RichTextDocument document;
    try {
        document = text::RichText::parse(markup);
    } catch (const std::invalid_argument& problem) {
        const std::string_view sentence = problem.what();
        reader.fail(name, "holds markup that does not read: " + std::string(sentence.substr(0, sentence.ends_with('.') ? sentence.size() - 1 : sentence.size())));
    }

    Imported imported;
    for (std::size_t index = 0; index < document.paragraphs.size(); ++index) {
        const Paragraph& paragraph = document.paragraphs[index];
        if (paragraph.kind != Paragraph::Kind::Text || paragraph.dropCap || paragraph.align || paragraph.direction) {
            reader.fail(name, "holds a rule, a table, a drop cap or a paragraph with its own alignment or direction, which the rich text editor does not edit");
        }

        ListKind list = ListKind::None;
        if (!paragraph.marker.empty() && paragraph.marker.back() != U'.') {
            list = ListKind::Bullet;
        } else if (!paragraph.marker.empty() && paragraph.marker.front() >= U'0' && paragraph.marker.front() <= U'9') {
            list = ListKind::Numbered;
        } else if (!paragraph.marker.empty()) {
            reader.fail(name, "holds a list counted in letters or roman numerals, while the numbered lists of the rich text editor count in digits");
        }

        const float level = list == ListKind::None ? 0.0F : 1.0F;
        if (paragraph.indent != level || paragraph.hang != 0.0F) {
            reader.fail(name, "holds an indented paragraph or a nested list, which the rich text editor does not edit");
        }

        if (index > 0) {
            imported.text += '\n';
        }

        imported.lists.push_back(list);
        for (const Inline& piece : paragraph.inlines) {
            if (piece.kind == Inline::Kind::LineBreak) {
                imported.text += '\n';
                imported.lists.push_back(ListKind::None);
                continue;
            }

            if (piece.kind != Inline::Kind::Text) {
                reader.fail(name, "holds an image, an icon or a pause, which the rich text editor does not edit");
            }

            const std::size_t from = imported.text.size();
            for (const char32_t codePoint : piece.text) {
                core::Utf8::append(imported.text, codePoint);
            }

            const std::uint32_t value = intern(imported.table, importStyle(reader, name, document, document.styles[piece.style]));
            const std::size_t to = imported.text.size();
            if (value == 0 || from == to) {
                continue;
            }

            if (!imported.spans.empty() && imported.spans.back().to == from && imported.spans.back().value == value) {
                imported.spans.back().to = to;
            } else {
                imported.spans.push_back({.from = from, .to = to, .value = value});
            }
        }
    }

    return imported;
}

RichTextEditor::SpanStyle RichTextEditor::importStyle(const PropertyReader& reader, std::string_view name, const text::RichTextDocument& document, const text::RichTextDocument::Style& importedStyle) {
    const bool kept = !importedStyle.mono && !importedStyle.background && importedStyle.outlineWidth == 0.0F && !importedStyle.shadow && !importedStyle.glow && !importedStyle.gradient && importedStyle.alpha == 1.0F && !importedStyle.hint && importedStyle.effects.empty() && importedStyle.revealSpeed == 1.0F && importedStyle.sizeFactor == 1.0F;
    if (!kept) {
        reader.fail(name, "holds a style that the rich text editor does not edit, which edits bold, italic, underlined and struck text, colors, fonts, sizes in points and links");
    }

    return {
        .bold = importedStyle.bold,
        .italic = importedStyle.italic,
        .underline = importedStyle.underline,
        .strike = importedStyle.strike,
        .color = importedStyle.color ? importedStyle.color->toHex() : std::string(),
        .font = importedStyle.font,
        .size = importedStyle.size,
        .link = importedStyle.link ? document.links[*importedStyle.link] : std::string(),
    };
}

std::uint32_t RichTextEditor::intern(std::vector<SpanStyle>& table, const SpanStyle& spanStyle) {
    const auto known = std::ranges::find(table, spanStyle);
    if (known != table.end()) {
        return static_cast<std::uint32_t>(known - table.begin());
    }

    table.push_back(spanStyle);
    return static_cast<std::uint32_t>(table.size() - 1);
}

// Runs of items of one list share a block of markup, and an empty item, which the markup keeps only as a block of its own, and a last empty line after a list, which the markup keeps only inside a paragraph block, stand alone.
core::Json RichTextEditor::writeMarkup(std::string_view) const {
    const text::Document& document = getEditing().getDocument();
    const std::size_t count = document.getLineCount();
    std::string out;
    std::string lineText;
    std::vector<text::RangeSet::Range> ranges;
    ListKind open = ListKind::None;
    std::size_t number = 0;
    for (std::size_t line = 0; line < count; ++line) {
        const std::size_t begin = document.getLineStart(line);
        lineText.clear();
        document.appendText(begin, document.getLineEnd(line), lineText);
        const ListKind kind = formatting.lists[line];
        const ListKind before = line > 0 ? formatting.lists[line - 1] : ListKind::None;
        number = kind != ListKind::Numbered ? 0 : before == ListKind::Numbered ? number + 1 : 1;

        const bool continues = kind != ListKind::None && kind == open && !lineText.empty();
        if (open != ListKind::None && !continues) {
            out += open == ListKind::Bullet ? kBulletClose : kNumberedClose;
            open = ListKind::None;
        }

        if (line > 0) {
            out += '\n';
        }

        if (kind == ListKind::None && lineText.empty() && line + 1 == count && before != ListKind::None) {
            out += "[p][/p]";
            continue;
        }

        if (kind != ListKind::None && !continues) {
            writeListOpen(kind, number, out);
            open = kind;
        }

        writeSpans(begin, lineText, ranges, out);
        if (kind != ListKind::None && lineText.empty()) {
            out += kind == ListKind::Bullet ? kBulletClose : kNumberedClose;
            open = ListKind::None;
        }
    }

    if (open != ListKind::None) {
        out += open == ListKind::Bullet ? kBulletClose : kNumberedClose;
    }

    return out;
}

void RichTextEditor::writeLine(std::size_t line, std::string_view text, std::string& out) {
    out.clear();
    const ListKind kind = formatting.lists[line];
    if (kind != ListKind::None) {
        writeListOpen(kind, kind == ListKind::Numbered ? findNumber(line) : 0, out);
    }

    writeSpans(getEditing().getDocument().getLineStart(line), text, found, out);
    if (kind != ListKind::None) {
        out += kind == ListKind::Bullet ? kBulletClose : kNumberedClose;
    }
}

void RichTextEditor::writeListOpen(ListKind kind, std::size_t number, std::string& out) {
    if (kind == ListKind::Bullet) {
        out += kBulletOpen;
    } else if (number > 1) {
        std::format_to(std::back_inserter(out), "[ol start={}]", number);
    } else {
        out += kNumberedOpen;
    }
}

void RichTextEditor::writeSpans(std::size_t begin, std::string_view text, std::vector<text::RangeSet::Range>& ranges, std::string& out) const {
    const std::size_t end = begin + text.size();
    ranges.clear();
    formatting.spans.findOverlapping(begin, end, ranges);
    std::size_t cursor = begin;
    for (const text::RangeSet::Range& range : ranges) {
        const std::size_t from = std::max(range.from, begin);
        const std::size_t to = std::min(range.to, end);
        if (from >= to) {
            continue;
        }

        const SpanStyle& spanStyle = formatting.table[range.value];
        writeEscaped(text.substr(cursor - begin, from - cursor), out);
        writeOpen(spanStyle, out);
        writeEscaped(text.substr(from - begin, to - from), out);
        writeClose(spanStyle, out);
        cursor = to;
    }

    writeEscaped(text.substr(cursor - begin), out);
}

// The tags open from the link to the strike and close in the opposite order.
void RichTextEditor::writeOpen(const SpanStyle& spanStyle, std::string& out) {
    if (!spanStyle.link.empty()) {
        out += "[url=";
        out += spanStyle.link;
        out += ']';
    }

    if (!spanStyle.font.empty()) {
        out += "[font=\"";
        out += spanStyle.font;
        out += "\"]";
    }

    if (spanStyle.size) {
        std::format_to(std::back_inserter(out), "[size={}]", *spanStyle.size);
    }

    if (!spanStyle.color.empty()) {
        out += "[color=";
        out += spanStyle.color;
        out += ']';
    }

    out += spanStyle.bold ? "[b]" : "";
    out += spanStyle.italic ? "[i]" : "";
    out += spanStyle.underline ? "[u]" : "";
    out += spanStyle.strike ? "[s]" : "";
}

void RichTextEditor::writeClose(const SpanStyle& spanStyle, std::string& out) {
    out += spanStyle.strike ? "[/s]" : "";
    out += spanStyle.underline ? "[/u]" : "";
    out += spanStyle.italic ? "[/i]" : "";
    out += spanStyle.bold ? "[/b]" : "";
    out += spanStyle.color.empty() ? "" : "[/color]";
    out += spanStyle.size ? "[/size]" : "";
    out += spanStyle.font.empty() ? "" : "[/font]";
    out += spanStyle.link.empty() ? "" : "[/url]";
}

void RichTextEditor::writeEscaped(std::string_view text, std::string& out) {
    for (const char character : text) {
        if (character == '[') {
            out += "[lb]";
        } else if (character == ']') {
            out += "[rb]";
        } else {
            out += character;
        }
    }
}

// A numbered line counts the numbered lines right above it, and the lines that the view lays out one after another count on from the one before.
std::size_t RichTextEditor::findNumber(std::size_t line) {
    if (numbering.counted && numbering.stamp == listsStamp && numbering.line + 1 == line) {
        numbering.line = line;
        ++numbering.number;
        return numbering.number;
    }

    std::size_t first = line;
    while (first > 0 && formatting.lists[first - 1] == ListKind::Numbered) {
        --first;
    }

    numbering = {.line = line, .number = line - first + 1, .stamp = listsStamp, .counted = true};
    return numbering.number;
}

// Lines of the same markup share their rich text, and a layout that still waited for a font or an image is taken again until it has them.
std::shared_ptr<const text::Layout> RichTextEditor::shapeLine(Context& context, std::size_t line, std::string_view text, const text::Style& lineStyle) {
    prepareOptions(context, lineStyle);
    writeLine(line, text, lineMarkup);
    auto shaped = shapedLines.find(lineMarkup);
    if (shaped == shapedLines.end()) {
        shaped = shapedLines.emplace(lineMarkup, ShapedLine{.text = std::make_shared<text::RichText>(lineMarkup, shapedOptions, context.getTextRegistry())}).first;
    }

    ShapedLine& entry = shaped->second;
    entry.frame = context.getFrame();
    const float width = lineStyle.wrap ? lineStyle.maxWidth : 0.0F;
    if (!entry.layout || entry.width != width || entry.layout->waitingForFonts || entry.layout->waitingForImages) {
        entry.text->setMaxWidth(width);
        entry.layout = std::make_shared<const text::Layout>(entry.text->getLayout());
        entry.width = width;
    }

    return entry.layout;
}

// The lines take the family, the size, the weight and the color of the font of the editor, and resolve the fonts that their spans name through the context.
void RichTextEditor::prepareOptions(Context& context, const text::Style& lineStyle) {
    std::shared_ptr<text::FontFamily> family = context.getFontFamily(getFont());
    const math::Color ink = context.getColor(Theme::Color::Text);
    const text::RichTextOptions& kept = shapedOptions;
    const bool same = shapedContext == &context && kept.family == family && kept.size == lineStyle.size && kept.bold == lineStyle.bold && kept.italic == lineStyle.italic && kept.color == ink && kept.align == lineStyle.align && kept.direction == lineStyle.direction && kept.language == lineStyle.language && kept.ligatures == lineStyle.ligatures && kept.code == lineStyle.code;
    if (same) {
        return;
    }

    const Context* owner = &context;
    shapedContext = owner;
    shapedOptions = {.family = std::move(family), .size = lineStyle.size, .bold = lineStyle.bold, .italic = lineStyle.italic, .color = ink, .balance = text::Balance::None, .align = lineStyle.align, .direction = lineStyle.direction, .language = lineStyle.language, .lineSpacing = lineStyle.lineSpacing, .underlineLinks = true, .ligatures = lineStyle.ligatures, .code = lineStyle.code, .pixelSnap = true};
    shapedOptions.fonts = [owner](std::string_view name) { return owner->getFontFamily(name); };
    shapedLines.clear();
}

// The lines that the view laid out in this frame keep their rich text, and the others let it go.
bool RichTextEditor::keepLineLooks(Context& context) {
    const std::span<const TextEditorView::Line> lines = getView().getLines();
    bool changed = shownCount != lines.size();
    if (shownTexts.size() < lines.size()) {
        shownTexts.resize(lines.size());
    }

    for (std::size_t index = 0; index < lines.size(); ++index) {
        const TextEditorView::Line& line = lines[index];
        writeLine(line.index, line.text, lineMarkup);
        const auto shaped = shapedLines.find(lineMarkup);
        std::shared_ptr<text::RichText> shown = shaped != shapedLines.end() ? shaped->second.text : nullptr;
        if (shownTexts[index] != shown) {
            shownTexts[index] = std::move(shown);
            changed = true;
        }
    }

    shownCount = lines.size();
    const std::uint64_t frame = context.getFrame();
    std::erase_if(shapedLines, [frame](const auto& entry) { return entry.second.frame != frame; });
    return changed;
}

bool RichTextEditor::paintLine(Painter& painter, Context&, std::size_t shown, math::Vec2 at) const {
    if (shown >= shownCount || !shownTexts[shown]) {
        return false;
    }

    painter.drawRichText(shownTexts[shown], at);
    return true;
}

// An edit that undo or redo reached takes back the formatting of its revision, and any other edit maps the spans through its changes, gives the text it typed the style typed there and splits or joins the lists with the lines.
void RichTextEditor::noteEdit(const text::ChangeSet& changes) {
    const std::uint64_t revision = getHistory().getRevision();
    if (revision == formatting.revision) {
        return;
    }

    if (const auto snapshot = formatting.snapshots.find(revision); snapshot != formatting.snapshots.end()) {
        restore(snapshot->second);
        formatting.revision = revision;
        return;
    }

    const std::vector<text::ChangeSet::Change>& list = changes.getChanges();
    typedStyles.clear();
    for (const text::ChangeSet::Change& change : list) {
        typedStyles.push_back(change.text.empty() ? 0 : findTypingStyle(change.from));
    }

    // The lines of a change replace the lines it covers from the last change to the first, so every change counts the lines of the document before the edit, and the lines it makes keep the list of its first line.
    for (auto change = list.rbegin(); change != list.rend(); ++change) {
        const std::size_t first = formatting.shown.getLineOf(change->from);
        const std::size_t last = formatting.shown.getLineOf(change->to);
        const auto added = static_cast<std::size_t>(std::ranges::count(change->text, '\n'));
        const auto at = formatting.lists.begin() + static_cast<std::ptrdiff_t>(first) + 1;
        const ListKind kind = formatting.lists[first];
        formatting.lists.erase(at, at + static_cast<std::ptrdiff_t>(last - first));
        formatting.lists.insert(formatting.lists.begin() + static_cast<std::ptrdiff_t>(first) + 1, added, kind);
    }

    ++listsStamp;
    formatting.spans.map(changes);
    std::ptrdiff_t shift = 0;
    for (std::size_t index = 0; index < list.size(); ++index) {
        const text::ChangeSet::Change& change = list[index];
        const auto from = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(change.from) + shift);
        if (!change.text.empty()) {
            const std::uint32_t typed = typedStyles[index];
            restyle(from, from + change.text.size(), [typed](std::uint32_t) { return typed; });
        }

        shift += static_cast<std::ptrdiff_t>(change.text.size()) - static_cast<std::ptrdiff_t>(change.to - change.from);
    }

    formatting.shown = getEditing().getDocument();
    record();
}

// The formatting of another document comes back as the editor left it, and a text that replaced the one shown starts plain.
void RichTextEditor::noteReplaced() {
    const std::string& name = getDocumentName();
    if (name != formattingName) {
        keptFormatting.insert_or_assign(formattingName, std::move(formatting));
        const auto kept = keptFormatting.find(name);
        if (kept != keptFormatting.end()) {
            formatting = std::move(kept->second);
            keptFormatting.erase(kept);
        } else {
            formatting = {};
        }

        formattingName = name;
    } else {
        formatting = {};
    }

    const text::Document& document = getEditing().getDocument();
    if (formatting.lists.size() != document.getLineCount()) {
        formatting.lists.assign(document.getLineCount(), ListKind::None);
    }

    formatting.shown = document;
    ++listsStamp;
    typingStyle.reset();
    if (!formatting.snapshots.contains(getHistory().getRevision())) {
        record();
    }
}

void RichTextEditor::noteSelection() {
    const text::Selection::Range& main = getEditing().getSelection().getMain();
    if (typingStyle && (!main.empty() || main.head != typingAt)) {
        typingStyle.reset();
    }
}

// The format at the caret reaches the app once it changes, so a toolbar shows the styles that typed text takes.
void RichTextEditor::prepareLines(Context& context) {
    const text::Selection::Range& main = getEditing().getSelection().getMain();
    const SpanStyle& spanStyle = formatting.table[main.empty() ? findTypingStyle(main.head) : findStyle(main.getFrom())];
    const ListKind list = formatting.lists[getEditing().getDocument().getLineOf(main.head)];
    if (reported && reportedStyle == spanStyle && reportedList == list) {
        return;
    }

    reported = true;
    reportedStyle = spanStyle;
    reportedList = list;
    context.emit(*this, Formatted{
                            .bold = spanStyle.bold,
                            .italic = spanStyle.italic,
                            .underline = spanStyle.underline,
                            .strike = spanStyle.strike,
                            .color = spanStyle.color,
                            .font = spanStyle.font,
                            .size = spanStyle.size.value_or(0.0F),
                            .link = spanStyle.link,
                            .list = std::string(core::EnumNames<ListKind>::name(list)),
                        });
}

std::uint32_t RichTextEditor::findStyle(std::size_t byte) {
    found.clear();
    formatting.spans.findOverlapping(byte, byte + 1, found);
    for (const text::RangeSet::Range& range : found) {
        if (range.from <= byte && byte < range.to) {
            return range.value;
        }
    }

    return 0;
}

// A position counts in the document that the formatting fits, which is the document before the edit that types there.
std::uint32_t RichTextEditor::findTypingStyle(std::size_t position) {
    if (typingStyle && typingAt == position) {
        return *typingStyle;
    }

    const text::Document& document = formatting.shown;
    const std::size_t line = document.getLineOf(position);
    if (document.getLineStart(line) == position) {
        return position < document.getLineEnd(line) ? findStyle(position) : 0;
    }

    const std::uint32_t value = findStyle(position - 1);
    if (formatting.table[value].link.empty() || findStyle(position) == value) {
        return value;
    }

    SpanStyle unlinked = formatting.table[value];
    unlinked.link.clear();
    return intern(formatting.table, unlinked);
}

// The spans that overlap or touch the range give way to the pieces outside it and to the pieces of the range in their new styles, and pieces of one style that touch join.
template <typename Change> void RichTextEditor::restyle(std::size_t from, std::size_t to, Change change) {
    if (from >= to) {
        return;
    }

    found.clear();
    formatting.spans.findOverlapping(from > 0 ? from - 1 : 0, to + 1, found);
    pieces.clear();
    std::size_t lowest = from;
    std::size_t highest = to;
    std::size_t cursor = from;
    for (const text::RangeSet::Range& range : found) {
        lowest = std::min(lowest, range.from);
        highest = std::max(highest, range.to);
        if (range.from < from) {
            pieces.push_back({.from = range.from, .to = std::min(range.to, from), .value = range.value});
        }

        const std::size_t inside = std::max(range.from, from);
        const std::size_t outside = std::min(range.to, to);
        if (inside < outside) {
            if (cursor < inside) {
                pieces.push_back({.from = cursor, .to = inside, .value = change(0)});
            }

            pieces.push_back({.from = inside, .to = outside, .value = change(range.value)});
            cursor = outside;
        }

        if (range.to > to) {
            pieces.push_back({.from = std::max(range.from, to), .to = range.to, .value = range.value});
        }
    }

    if (cursor < to) {
        pieces.push_back({.from = cursor, .to = to, .value = change(0)});
    }

    std::ranges::sort(pieces, {}, &text::RangeSet::Range::from);
    std::size_t kept = 0;
    for (const text::RangeSet::Range& piece : pieces) {
        if (piece.value == 0) {
            continue;
        }

        if (kept > 0 && pieces[kept - 1].to == piece.from && pieces[kept - 1].value == piece.value) {
            pieces[kept - 1].to = piece.to;
        } else {
            pieces[kept++] = piece;
        }
    }

    pieces.resize(kept);
    formatting.spans.replace(lowest, highest, pieces);
}

template <typename Test> bool RichTextEditor::isEverywhere(std::size_t from, std::size_t to, Test test) {
    if (from >= to) {
        return true;
    }

    found.clear();
    formatting.spans.findOverlapping(from, to, found);
    std::size_t cursor = from;
    for (const text::RangeSet::Range& range : found) {
        if (range.from > cursor && !test(formatting.table[0])) {
            return false;
        }

        if (!test(formatting.table[range.value])) {
            return false;
        }

        cursor = std::max(cursor, range.to);
    }

    return cursor >= to || test(formatting.table[0]);
}

// A caret alone keeps the style for the text typed there next, and every range of the selection takes it as one step of undo.
template <typename Change> void RichTextEditor::format(Context& context, Change change) {
    if (isReadOnly()) {
        return;
    }

    const text::Selection& selection = getEditing().getSelection();
    const text::Selection::Range& main = selection.getMain();
    if (main.empty() && selection.getRanges().size() == 1) {
        typingStyle = change(findTypingStyle(main.head));
        typingAt = main.head;
        invalidatePaint();
        return;
    }

    for (const text::Selection::Range& range : selection.getRanges()) {
        restyle(range.getFrom(), range.getTo(), change);
    }

    commitFormat(context);
}

void RichTextEditor::formatLists(Context& context, ListKind kind) {
    if (isReadOnly()) {
        return;
    }

    const text::Document& document = getEditing().getDocument();
    const std::vector<text::Selection::Range>& ranges = getEditing().getSelection().getRanges();
    bool every = true;
    for (const text::Selection::Range& range : ranges) {
        for (std::size_t line = document.getLineOf(range.getFrom()); line <= document.getLineOf(range.getTo()); ++line) {
            every = every && formatting.lists[line] == kind;
        }
    }

    const ListKind next = every ? ListKind::None : kind;
    for (const text::Selection::Range& range : ranges) {
        for (std::size_t line = document.getLineOf(range.getFrom()); line <= document.getLineOf(range.getTo()); ++line) {
            formatting.lists[line] = next;
        }
    }

    ++listsStamp;
    commitFormat(context);
}

// The step of undo holds no text, and the editor takes it as a change of its text, so it draws again and tells the app that the document changed.
void RichTextEditor::commitFormat(Context& context) {
    text::Editing& edits = getEditing();
    text::Editing::Result result = edits.replace(std::vector<text::ChangeSet::Change>{}, edits.getSelection(), text::Transaction::Kind::Format, context.getTime());
    record();
    result.textChanged = true;
    note(context, std::move(result));
    invalidatePaint();
}

void RichTextEditor::record() {
    const text::History& history = getHistory();
    formatting.revision = history.getRevision();
    Snapshot& snapshot = formatting.snapshots[formatting.revision];
    snapshot.spans.clear();
    formatting.spans.findStarting(0, std::numeric_limits<std::size_t>::max(), snapshot.spans);
    snapshot.lists = formatting.lists;
    noteMemory(kSnapshotRoom + snapshot.spans.size() * sizeof(text::RangeSet::Range) + snapshot.lists.size() * sizeof(ListKind));
    dropSnapshots();
}

// The history lets its oldest revisions go, and those between its last step and the newest one that typing joined or that an edit after an undo dropped, so only the ends of the snapshots are looked at.
void RichTextEditor::dropSnapshots() {
    const text::History& history = getHistory();
    std::map<std::uint64_t, Snapshot>& snapshots = formatting.snapshots;
    while (!history.hasRevision(snapshots.begin()->first)) {
        snapshots.erase(snapshots.begin());
    }

    auto before = std::prev(snapshots.end());
    while (before != snapshots.begin() && !history.hasRevision(std::prev(before)->first)) {
        snapshots.erase(std::prev(before));
    }
}

void RichTextEditor::restore(const Snapshot& snapshot) {
    formatting.spans.clear();
    for (const text::RangeSet::Range& span : snapshot.spans) {
        formatting.spans.add(span);
    }

    formatting.lists = snapshot.lists;
    formatting.shown = getEditing().getDocument();
    ++listsStamp;
}

void RichTextEditor::command(Context& context, std::string_view name, const core::Json& arguments) {
    const bool bare = arguments.is_null() || (arguments.is_object() && arguments.empty());
    const std::string prefix = "The \"" + std::string(name) + "\" command of a \"" + std::string(getKind()) + "\" ";
    const auto toggle = std::ranges::find(kToggles, name, &Toggle::name);
    if (toggle != kToggles.end() || name == "clearFormat") {
        if (!bare) {
            throw std::invalid_argument(prefix + "takes no arguments.");
        }

        if (toggle == kToggles.end()) {
            format(context, [](std::uint32_t) { return 0U; });
            return;
        }

        bool SpanStyle::* const flag = toggle->flag;
        const bool on = !isSelectionStyled([flag](const SpanStyle& styled) { return styled.*flag; });
        // clang-format off
        format(context, [this, flag, on](std::uint32_t current) {
            SpanStyle next = formatting.table[current];
            next.*flag = on;
            return intern(formatting.table, next);
        });
        // clang-format on
        return;
    }

    if (name == "color" || name == "font" || name == "link") {
        const std::string_view argument = name == "link" ? "url" : name;
        const auto value = arguments.is_object() ? arguments.find(argument) : arguments.end();
        const bool valid = bare || (arguments.size() == 1 && value != arguments.end() && value->is_string());
        std::string chosen = valid && !bare ? value->get<std::string>() : std::string();
        if (name == "color" && !chosen.empty()) {
            const std::optional<math::Color> color = math::Color::parse(chosen);
            chosen = color ? color->toHex() : std::string();
        }

        const bool fits = name == "color" ? bare || !chosen.empty() : bare || (!chosen.empty() && chosen.find_first_of(name == "font" ? "\"]\n" : "]\n") == std::string::npos);
        if (!valid || !fits) {
            throw std::invalid_argument(prefix + std::string(getArgumentHint(name)));
        }

        std::string SpanStyle::* const member = name == "color" ? &SpanStyle::color : name == "font" ? &SpanStyle::font : &SpanStyle::link;
        // clang-format off
        format(context, [this, member, chosen](std::uint32_t current) {
            SpanStyle next = formatting.table[current];
            next.*member = chosen;
            return intern(formatting.table, next);
        });
        // clang-format on
        return;
    }

    if (name == "size") {
        const auto value = arguments.is_object() ? arguments.find("size") : arguments.end();
        const bool valid = bare || (arguments.size() == 1 && value != arguments.end() && value->is_number() && value->get<float>() > 0.0F && value->get<float>() <= kMaxSize);
        if (!valid) {
            throw std::invalid_argument(prefix + std::string(getArgumentHint(name)));
        }

        const std::optional<float> size = bare ? std::nullopt : std::optional<float>(value->get<float>());
        // clang-format off
        format(context, [this, size](std::uint32_t current) {
            SpanStyle next = formatting.table[current];
            next.size = size;
            return intern(formatting.table, next);
        });
        // clang-format on
        return;
    }

    if (name == "list") {
        const auto value = arguments.is_object() ? arguments.find("kind") : arguments.end();
        const std::optional<ListKind> kind = value != arguments.end() && value->is_string() ? core::EnumNames<ListKind>::fromName(value->get<std::string>()) : std::nullopt;
        if (!kind || *kind == ListKind::None || arguments.size() != 1) {
            throw std::invalid_argument(prefix + std::string(getArgumentHint(name)));
        }

        formatLists(context, *kind);
        return;
    }

    TextEditor::command(context, name, arguments);
}

std::string_view RichTextEditor::getArgumentHint(std::string_view name) {
    if (name == "color") {
        return "takes a table with \"color\", a color such as \"#FF3366\", or nothing to take the color away.";
    }

    if (name == "font") {
        return "takes a table with \"font\", the name of a font without quotes or brackets, or nothing to take the font away.";
    }

    if (name == "link") {
        return "takes a table with \"url\", the address of the link without brackets or line feeds, or nothing to take the link away.";
    }

    if (name == "size") {
        return "takes a table with \"size\", a size from above 0 to 1000, or nothing to take the size away.";
    }

    return "takes a table with \"kind\", \"bullet\" or \"numbered\".";
}

// A caret alone tells the style typed there next, and a selection tells whether every character of its ranges has it.
template <typename Test> bool RichTextEditor::isSelectionStyled(Test test) {
    const text::Selection& selection = getEditing().getSelection();
    const text::Selection::Range& main = selection.getMain();
    if (main.empty() && selection.getRanges().size() == 1) {
        return test(formatting.table[findTypingStyle(main.head)]);
    }

    return std::ranges::all_of(selection.getRanges(), [&](const text::Selection::Range& range) { return isEverywhere(range.getFrom(), range.getTo(), test); });
}

} // namespace haylen::ui
