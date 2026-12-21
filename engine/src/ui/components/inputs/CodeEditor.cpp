#include "ui/components/inputs/CodeEditor.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <utility>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void CodeEditor::describe(KindBuilder<CodeEditor>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("CodeEditor").parts({"surface", "text", "gutter", "scrollbar"});
    describeEditor(builder);
    builder.event<GutterPressed>();
    builder.custom<&CodeEditor::readLanguage, &CodeEditor::writeLanguage>("language", {.invalidation = Invalidation::kPaint});
    builder.custom<&CodeEditor::readMarkers, &CodeEditor::writeMarkers>("markers", {.invalidation = Invalidation::kPaint});
    builder.property<&CodeEditor::indent>("indent", {.minimum = 0, .maximum = 16, .flags = inspected});
    builder.property<&CodeEditor::pairs>("pairs", {.flags = inspected});
    builder.property<&CodeEditor::brackets>("brackets", {.invalidation = Invalidation::kPaint, .flags = inspected});
}

CodeEditor::CodeEditor() : TextEditor(Defaults{.wrap = false, .lineNumbers = true, .font = Theme::Font::Monospace}) {}

// A language is the name of built-in rules or a table of rules, and an empty name or `nil` takes the rules that the extension of the document names.
void CodeEditor::readLanguage(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::shared_ptr<const text::HighlightRules> next;
    if (value->is_object()) {
        next = std::make_shared<const text::HighlightRules>(text::HighlightRules::fromJson(*value, "\"" + std::string(getKind()) + ".language\""));
    } else if (value->is_string() && !value->get_ref<const std::string&>().empty()) {
        const std::string& named = value->get_ref<const std::string&>();
        if (!core::EnumNames<text::HighlightRules::BuiltIn>::fromName(named)) {
            reader.fail(name, "names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules");
        }

        next = std::make_shared<const text::HighlightRules>(text::HighlightRules::getBuiltIn(named));
    } else if (!value->is_null() && !value->is_string()) {
        reader.fail(name, "names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules");
    }

    language = value->is_null() || (value->is_string() && value->get_ref<const std::string&>().empty()) ? std::nullopt : std::optional<core::Json>(*value);
    chosenRules = std::move(next);
    startHighlighter();
}

core::Json CodeEditor::writeLanguage(std::string_view) const {
    return language ? *language : core::Json();
}

// The marks are a list of tables with the line of each mark, counted from one, and its kind, a breakpoint by default.
void CodeEditor::readMarkers(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::vector<Mark> next;
    if (!value->is_null() && !value->is_array()) {
        reader.fail(name, "must be a list of tables such as {line = 4, kind = 'breakpoint'}");
    }

    const std::string subject = "\"" + std::string(getKind()) + ".markers\"";
    const core::Json empty = core::Json::array();
    for (const core::Json& item : value->is_array() ? *value : empty) {
        if (!item.is_object()) {
            reader.fail(name, "must be a list of tables such as {line = 4, kind = 'breakpoint'}");
        }

        core::JsonValidator::requireKnownKeys(item, {"line", "kind"}, subject);
        const auto line = item.find("line");
        if (line == item.end() || !line->is_number_integer() || line->get<std::int64_t>() < 1) {
            reader.fail(name, "takes the number of a line from 1 in \"line\" of every mark");
        }

        Mark mark{.line = line->get<std::size_t>()};
        const auto kind = item.find("kind");
        if (kind != item.end()) {
            const std::optional<Marker> marker = kind->is_string() ? core::EnumNames<Marker>::fromName(kind->get_ref<const std::string&>()) : std::nullopt;
            if (!marker) {
                reader.fail(name, "takes \"breakpoint\", \"bookmark\", \"error\", \"warning\" or \"information\" in \"kind\" of every mark");
            }

            mark.kind = *marker;
        }

        next.push_back(mark);
    }

    std::ranges::stable_sort(next, {}, &Mark::line);
    markers = std::move(next);
}

core::Json CodeEditor::writeMarkers(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Mark& mark : markers) {
        list.push_back({{"line", mark.line}, {"kind", core::EnumNames<Marker>::name(mark.kind)}});
    }

    return list;
}

CodeTyping::Options CodeEditor::getTypingOptions() const noexcept {
    return {.indentWidth = static_cast<std::size_t>(indent), .pairs = pairs};
}

// The characters that code typing shapes type one at a time on the document as the ones before left it, a closer typed over only moves the carets, and the others type together as plain text.
TextEditing::Result CodeEditor::type(Context&, std::string_view typed) {
    TextEditing& editing = getEditing();
    const CodeTyping::Options options = getTypingOptions();
    TextEditing::Result result;
    std::size_t plainStart = 0;
    std::size_t at = 0;
    while (at < typed.size()) {
        const std::size_t start = at;
        const char32_t codePoint = core::Utf8::decode(typed, at);
        const bool ascii = codePoint < 0x80U;
        const bool shaped = codePoint == U'\n' || codePoint == U'\t' || (ascii && (CodeTyping::findCloser(static_cast<char>(codePoint)) || CodeTyping::isCloser(static_cast<char>(codePoint))));
        if (!shaped) {
            continue;
        }

        if (start > plainStart) {
            result.merge(editing.insert(typed.substr(plainStart, start - plainStart), getNow()));
        }

        std::optional<CodeTyping::Edit> edit = CodeTyping::type(editing.getDocument(), editing.getSelection(), codePoint, options);
        if (!edit) {
            plainStart = start;
            continue;
        }

        const bool typedOver = edit->changes.empty();
        result.merge(typedOver ? editing.select(edit->after) : editing.replace(std::move(edit->changes), edit->after, text::Transaction::Kind::Typing, getNow()));
        plainStart = at;
    }

    if (plainStart < typed.size()) {
        result.merge(editing.insert(typed.substr(plainStart), getNow()));
    }

    return result;
}

TextEditing::Result CodeEditor::runCommand(TextEditing::Command command, bool extend, const TextEditing::Surroundings& around) {
    TextEditing& editing = getEditing();
    if (command == TextEditing::Command::DeleteBackward) {
        std::optional<CodeTyping::Edit> edit = CodeTyping::erasePair(editing.getDocument(), editing.getSelection(), getTypingOptions());
        if (edit) {
            return editing.replace(std::move(edit->changes), edit->after, text::Transaction::Kind::Backspacing, around.time);
        }
    }

    return TextEditor::runCommand(command, extend, around);
}

// The native field types one character at a time, so a lone character before the caret gets the edit that typing it in the editor would have made.
TextEditing::Result CodeEditor::followNative(Context&, const TextEditing::Result& taken) {
    if (!taken.changes || taken.changes->getChanges().size() != 1) {
        return {};
    }

    const std::string& inserted = taken.changes->getChanges().front().text;
    if (inserted.size() != 1) {
        return {};
    }

    TextEditing& editing = getEditing();
    std::optional<CodeTyping::Edit> edit = CodeTyping::follow(editing.getDocument(), editing.getSelection(), static_cast<unsigned char>(inserted.front()), getTypingOptions());
    if (!edit) {
        return {};
    }

    return editing.replace(std::move(edit->changes), edit->after, text::Transaction::Kind::Typing, getNow());
}

void CodeEditor::noteEdit(const text::ChangeSet& changes) {
    if (highlighter) {
        highlighter->edit(changes, getEditing().getDocument());
    }

    matchStale = true;
}

void CodeEditor::noteReplaced() {
    startHighlighter();
}

void CodeEditor::startHighlighter() {
    matchStale = true;
    const std::shared_ptr<const text::HighlightRules> rules = findRules();
    if (!rules) {
        highlighter.reset();
        tokenLooks.clear();
        return;
    }

    const text::Document& document = getEditing().getDocument();
    if (highlighter && &highlighter->getRules() == rules.get()) {
        highlighter->reset(document);
        return;
    }

    highlighter.reset();
    highlighter.emplace(rules, document);

    // Each token takes the color role of the theme named after it, such as `codeKeyword` for `keyword`.
    tokenLooks.clear();
    std::string role;
    for (const std::string& token : rules->getTokens()) {
        role.assign("code");
        role.append(token);
        role[4] = static_cast<char>(std::toupper(static_cast<unsigned char>(token.front())));
        const bool quiet = token == "string" || token == "comment" || token == "escape";
        tokenLooks.push_back({.color = Theme::colorFromName(role), .quiet = quiet});
    }
}

// The extension of the document names its built-in rules, such as `main.lua`, and the rules of the last one stay for the next document of the same language.
std::shared_ptr<const text::HighlightRules> CodeEditor::findRules() {
    if (chosenRules) {
        return chosenRules;
    }

    const std::string& document = getDocumentName();
    const std::size_t dot = document.rfind('.');
    const std::string_view extension = dot == std::string::npos ? std::string_view() : std::string_view(document).substr(dot + 1);
    if (!core::EnumNames<text::HighlightRules::BuiltIn>::fromName(extension)) {
        return nullptr;
    }

    if (namedRules == nullptr || namedLanguage != extension) {
        namedRules = std::make_shared<const text::HighlightRules>(text::HighlightRules::getBuiltIn(extension));
        namedLanguage.assign(extension);
    }

    return namedRules;
}

// A long document highlights over several frames, from the lines that an edit touched, and asks for the frames it needs.
void CodeEditor::prepareLines(Context& context) {
    if (!highlighter || highlighter->isDone()) {
        return;
    }

    if (!highlighter->update(kHighlightBudget)) {
        context.requestFrame();
    }

    matchStale = true;
}

// The tokens of the line count bytes of the document, and the colors count the code points of the line.
void CodeEditor::colorLine(Context& context, const TextEditorView::Line& line, std::vector<text::ColorRun>& colors) {
    if (!highlighter) {
        return;
    }

    lineTokens.clear();
    highlighter->findTokens(line.index, lineTokens);
    const std::string_view text = line.text;
    std::size_t byte = 0;
    std::size_t codePoint = 0;
    for (const text::RangeSet::Range& token : lineTokens) {
        if (token.value >= tokenLooks.size() || !tokenLooks[token.value].color) {
            continue;
        }

        const std::size_t from = std::max(std::clamp(token.from, line.begin, line.end) - line.begin, byte);
        const std::size_t to = std::clamp(token.to, line.begin, line.end) - line.begin;
        if (to <= from) {
            continue;
        }

        codePoint += core::Utf8::countCodePoints(text.substr(byte, from - byte));
        const std::size_t first = codePoint;
        codePoint += core::Utf8::countCodePoints(text.substr(from, to - from));
        byte = to;
        colors.push_back({.begin = first, .end = codePoint, .color = context.getColor(*tokenLooks[token.value].color)});
    }
}

float CodeEditor::getMarkWidth(Context& context) const {
    return Typography::getLineHeight(context, getFont());
}

// Each mark is a square of the lane beside the first row of its line, which breakpoints fill more of than bookmarks and diagnostics.
bool CodeEditor::keepMarks(Context&, const math::Rect2D& lane, math::Vec2 origin) {
    std::size_t count = 0;
    bool changed = false;
    for (const TextEditorView::Line& line : getView().getLines()) {
        const auto first = std::ranges::lower_bound(markers, line.index + 1, {}, &Mark::line);
        for (auto mark = first; mark != markers.end() && mark->line == line.index + 1; ++mark) {
            const float side = std::min(lane.width, line.height);
            const float inset = side * (mark->kind == Marker::Breakpoint ? 0.2F : (mark->kind == Marker::Bookmark ? 0.25F : 0.35F));
            const math::Rect2D square{lane.x + (lane.width - side) * 0.5F, origin.y + static_cast<float>(line.top), side, side};
            const math::Rect2D box{square.x + inset, square.y + inset, side - inset * 2.0F, side - inset * 2.0F};
            if (count == shownMarks.size()) {
                shownMarks.emplace_back();
            }

            ShownMark& shown = shownMarks[count];
            if (shown.box != box || shown.kind != mark->kind) {
                shown = {.box = box, .kind = mark->kind};
                changed = true;
            }

            ++count;
        }
    }

    changed = changed || count != shownMarkCount;
    shownMarkCount = count;
    return changed;
}

void CodeEditor::paintMarks(Painter& painter, Context& context) const {
    for (std::size_t index = 0; index < shownMarkCount; ++index) {
        const ShownMark& mark = shownMarks[index];
        switch (mark.kind) {
        case Marker::Breakpoint:
            Surfaces::fill(painter, mark.box, context.getColor(Theme::Color::Danger), mark.box.width * 0.5F);
            break;
        case Marker::Bookmark:
            Surfaces::fill(painter, mark.box, context.getColor(Theme::Color::Accent), mark.box.width * 0.2F);
            break;
        case Marker::Error:
            Surfaces::fill(painter, mark.box, context.getColor(Theme::Color::Danger), mark.box.width * 0.5F);
            break;
        case Marker::Warning:
            Surfaces::fill(painter, mark.box, context.getColor(Theme::Color::Warning), mark.box.width * 0.5F);
            break;
        case Marker::Information:
            Surfaces::fill(painter, mark.box, context.getColor(Theme::Color::Information), mark.box.width * 0.5F);
            break;
        }
    }
}

bool CodeEditor::pressGutter(Context& context, std::size_t line) {
    context.emit(*this, GutterPressed{.line = static_cast<int>(line + 1)});
    return true;
}

// The pair is found again only after an edit, a move of the caret or more highlighting, and its boxes follow the scroll in every frame.
bool CodeEditor::keepUnderlay(Context&, math::Vec2 offset) {
    const text::Selection::Range& main = getEditing().getSelection().getMain();
    if (matchStale || main.head != matchCaret) {
        match.reset();
        if (brackets && main.empty()) {
            findMatch();
        }

        matchCaret = main.head;
        matchStale = false;
    }

    matchBoxes.clear();
    if (match) {
        appendBoxes((*match)[0], (*match)[0] + 1, offset, matchBoxes);
        appendBoxes((*match)[1], (*match)[1] + 1, offset, matchBoxes);
    }

    return keepBoxes(matchBoxes, shownMatch);
}

void CodeEditor::paintUnderlay(Painter& painter, Context& context) const {
    const math::Color color = context.getColor(Theme::Color::BorderStrong);
    const float width = std::max(1.0F, context.getMetric(Theme::Metric::BorderWidth));
    for (const math::Rect2D& box : shownMatch) {
        Surfaces::outline(painter, box, color, 0.0F, width);
    }
}

// The bracket after the caret goes first, then the one before it, as the caret stands between them.
void CodeEditor::findMatch() {
    const text::Document& document = getEditing().getDocument();
    const std::size_t head = getEditing().getSelection().getMain().head;
    scanLine = std::numeric_limits<std::size_t>::max();
    for (const std::size_t at : {head, head - 1}) {
        if (at >= document.size()) {
            continue;
        }

        loadLine(document.getLineOf(at));
        if (at >= scanStart + scanText.size() || isQuiet(at)) {
            continue;
        }

        const char bracket = scanText[at - scanStart];
        const bool opener = bracket == '(' || bracket == '[' || bracket == '{';
        const bool closer = bracket == ')' || bracket == ']' || bracket == '}';
        if (!opener && !closer) {
            continue;
        }

        const char partner = opener ? *CodeTyping::findCloser(bracket) : (bracket == ')' ? '(' : (bracket == ']' ? '[' : '{'));
        const std::optional<std::size_t> found = scanFor(at, bracket, partner, opener);
        if (found) {
            match = std::array<std::size_t, 2>{std::min(at, *found), std::max(at, *found)};
        }

        return;
    }
}

// Counts the brackets of the same kind that open and close between, outside strings and comments, within `kMatchLines` lines either way.
std::optional<std::size_t> CodeEditor::scanFor(std::size_t from, char bracket, char partner, bool forward) {
    const text::Document& document = getEditing().getDocument();
    const std::size_t firstLine = document.getLineOf(from);
    const std::size_t lastLine = forward ? std::min(document.getLineCount() - 1, firstLine + kMatchLines) : (firstLine > kMatchLines ? firstLine - kMatchLines : 0);
    std::size_t depth = 0;
    for (std::size_t line = firstLine;; line = forward ? line + 1 : line - 1) {
        loadLine(line);
        const std::size_t end = scanStart + scanText.size();
        std::size_t at = line == firstLine ? (forward ? from + 1 : from) : (forward ? scanStart : end);
        while (forward ? at < end : at > scanStart) {
            const std::size_t offset = forward ? at++ : --at;
            const char character = scanText[offset - scanStart];
            if ((character != bracket && character != partner) || isQuiet(offset)) {
                continue;
            }

            if (character == bracket) {
                ++depth;
            } else if (depth == 0) {
                return offset;
            } else {
                --depth;
            }
        }

        if (line == lastLine) {
            return std::nullopt;
        }
    }
}

void CodeEditor::loadLine(std::size_t line) {
    if (line == scanLine) {
        return;
    }

    const text::Document& document = getEditing().getDocument();
    scanLine = line;
    scanStart = document.getLineStart(line);
    scanText.clear();
    document.appendText(scanStart, document.getLineEnd(line), scanText);
    scanTokens.clear();
    if (highlighter) {
        highlighter->findTokens(line, scanTokens);
    }
}

bool CodeEditor::isQuiet(std::size_t offset) const noexcept {
    for (const text::RangeSet::Range& token : scanTokens) {
        if (offset >= token.from && offset < token.to) {
            return token.value < tokenLooks.size() && tokenLooks[token.value].quiet;
        }
    }

    return false;
}

} // namespace haylen::ui
