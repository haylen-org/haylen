#include "ui/components/inputs/CodeEditor.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "text/HunkMapper.hpp"
#include "ui/Popup.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void CodeEditor::describe(KindBuilder<CodeEditor>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("CodeEditor").parts({"surface", "text", "gutter", "scrollbar", "popup"});
    describeEditor(builder);
    builder.event<GutterPressed>().event<DiagnosticsChanged>();
    builder.custom<&CodeEditor::readCodeLanguage, &CodeEditor::writeCodeLanguage>("codeLanguage", {.invalidation = Invalidation::kPaint});
    builder.custom<&CodeEditor::readMarkers, &CodeEditor::writeMarkers>("markers", {.invalidation = Invalidation::kPaint});
    builder.property<&CodeEditor::indent>("indent", {.minimum = 0, .maximum = 16, .flags = inspected});
    builder.property<&CodeEditor::pairs>("pairs", {.flags = inspected});
    builder.property<&CodeEditor::brackets>("brackets", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&CodeEditor::folding>("folding", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&CodeEditor::minimap>("minimap", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.custom<&CodeEditor::readDecorations, &CodeEditor::writeDecorations>("decorations", {.invalidation = Invalidation::kPaint});
    builder.custom<&CodeEditor::readDiagnostics, &CodeEditor::writeDiagnostics>("diagnostics", {.readOnly = true});
    builder.custom<&CodeEditor::readCompare, &CodeEditor::writeCompare>("compare", {.invalidation = Invalidation::kLayout});
}

CodeEditor::CodeEditor() : TextEditor(Defaults{.common = makeLeftToRightDefaults(), .wrap = false, .lineNumbers = true, .font = Theme::Font::Monospace}) {}

// A language is the name of built-in rules or a table of rules, and an empty name or `nil` takes the rules that the extension of the document names.
void CodeEditor::readCodeLanguage(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::shared_ptr<const text::HighlightRules> next;
    if (value->is_object()) {
        next = std::make_shared<const text::HighlightRules>(text::HighlightRules::fromJson(*value, "\"" + std::string(getKind()) + ".codeLanguage\""));
    } else if (value->is_string() && !value->get_ref<const std::string&>().empty()) {
        const std::string& named = value->get_ref<const std::string&>();
        if (!core::EnumNames<text::HighlightRules::BuiltIn>::fromName(named)) {
            reader.fail(name, "names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules");
        }

        next = std::make_shared<const text::HighlightRules>(text::HighlightRules::getBuiltIn(named));
    } else if (!value->is_null() && !value->is_string()) {
        reader.fail(name, "names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules");
    }

    codeLanguage = value->is_null() || (value->is_string() && value->get_ref<const std::string&>().empty()) ? std::nullopt : std::optional<core::Json>(*value);
    chosenRules = std::move(next);
    startHighlighter();
}

core::Json CodeEditor::writeCodeLanguage(std::string_view) const {
    return codeLanguage ? *codeLanguage : core::Json();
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
    for (const core::Json& entry : value->is_array() ? *value : empty) {
        if (!entry.is_object()) {
            reader.fail(name, "must be a list of tables such as {line = 4, kind = 'breakpoint'}");
        }

        core::JsonValidator::requireKnownKeys(entry, {"line", "kind"}, subject);
        const auto line = entry.find("line");
        if (line == entry.end() || !line->is_number_integer() || line->get<std::int64_t>() < 1) {
            reader.fail(name, "takes the number of a line from 1 in \"line\" of every mark");
        }

        Mark mark{.line = line->get<std::size_t>()};
        const auto kind = entry.find("kind");
        if (kind != entry.end()) {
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
    joinDiagnostics();
}

core::Json CodeEditor::writeMarkers(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Mark& mark : markers) {
        list.push_back({{"line", mark.line}, {"kind", core::EnumNames<Marker>::name(mark.kind)}});
    }

    return list;
}

// The decorations are a list of tables with the line of each, counted from one, its columns from `from` to `to`, its severity, an error by default, and its message.
void CodeEditor::readDecorations(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    const std::string_view example = "must be a list of tables such as {line = 4, from = 7, to = 12, severity = 'warning', message = 'Unused value.'}";
    if (!value->is_null() && !value->is_array()) {
        reader.fail(name, example);
    }

    std::vector<LanguageProvider::Diagnostic> next;
    const std::string subject = "\"" + std::string(getKind()) + ".decorations\"";
    const core::Json empty = core::Json::array();
    for (const core::Json& entry : value->is_array() ? *value : empty) {
        if (!entry.is_object()) {
            reader.fail(name, example);
        }

        core::JsonValidator::requireKnownKeys(entry, {"line", "from", "to", "severity", "message"}, subject);
        LanguageProvider::Diagnostic decoration;
        for (const auto& [label, field, least] : {std::tuple{"line", &decoration.line, 1}, std::tuple{"from", &decoration.from, 1}, std::tuple{"to", &decoration.to, 1}}) {
            const auto found = entry.find(label);
            const bool missing = found == entry.end();
            if ((missing && *field != 0) || (!missing && (!found->is_number_integer() || found->get<std::int64_t>() < least))) {
                reader.fail(name, std::string("takes a whole number from 1 in \"") + label + "\" of every decoration");
            }

            *field = missing ? *field : found->get<std::size_t>();
        }

        if (decoration.to < decoration.from || (decoration.from == 0) != (decoration.to == 0)) {
            reader.fail(name, "takes both \"from\" and \"to\" of a decoration, with \"to\" from \"from\" on, or neither");
        }

        const auto severity = entry.find("severity");
        if (severity != entry.end()) {
            const std::optional<LanguageProvider::Severity> read = severity->is_string() ? core::EnumNames<LanguageProvider::Severity>::fromName(severity->get_ref<const std::string&>()) : std::nullopt;
            if (!read) {
                reader.fail(name, "takes \"error\", \"warning\", \"information\" or \"hint\" in \"severity\" of every decoration");
            }

            decoration.severity = *read;
        }

        const auto message = entry.find("message");
        if (message != entry.end() && !message->is_string()) {
            reader.fail(name, "takes a string in \"message\" of every decoration");
        }

        decoration.message = message != entry.end() ? message->get<std::string>() : std::string();
        next.push_back(std::move(decoration));
    }

    std::ranges::stable_sort(next, {}, &LanguageProvider::Diagnostic::line);
    decorations = std::move(next);
    joinDiagnostics();
}

core::Json CodeEditor::writeDecorations(std::string_view) const {
    return writeList(decorations);
}

// The diagnostics belong to the provider of the language, which alone sets them.
void CodeEditor::readDiagnostics(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (reader.take(name, what) != nullptr) {
        reader.fail(name, "is read-only, since it holds what the provider of the language answered, so show the diagnostics of the app with \"decorations\"");
    }
}

core::Json CodeEditor::writeDiagnostics(std::string_view) const {
    return writeList(services.getDiagnostics());
}

core::Json CodeEditor::writeList(const std::vector<LanguageProvider::Diagnostic>& list) {
    core::Json written = core::Json::array();
    for (const LanguageProvider::Diagnostic& decoration : list) {
        core::Json item{{"line", decoration.line}, {"severity", core::EnumNames<LanguageProvider::Severity>::name(decoration.severity)}, {"message", decoration.message}};
        if (decoration.from > 0) {
            item["from"] = decoration.from;
            item["to"] = decoration.to;
        }

        written.push_back(std::move(item));
    }

    return written;
}

// A comparison is a table with the text of the other document and how it shows, and `false` ends it.
void CodeEditor::readCompare(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    const std::string_view example = "must be a table such as {text = 'the text before', view = 'sideBySide'}, with the view \"inline\" or \"sideBySide\", or false";
    std::optional<Comparison> next;
    const bool ended = value->is_null() || (value->is_boolean() && !value->get<bool>());
    if (!ended) {
        const auto text = value->is_object() ? value->find("text") : value->end();
        const auto viewEntry = value->is_object() ? value->find("view") : value->end();
        const bool hasView = value->is_object() && viewEntry != value->end();
        const std::optional<CompareView> read = !hasView ? std::optional(CompareView::Inline) : viewEntry->is_string() ? core::EnumNames<CompareView>::fromName(viewEntry->get_ref<const std::string&>()) : std::nullopt;
        if (!value->is_object() || text == value->end() || !text->is_string() || !read) {
            reader.fail(name, example);
        }

        core::JsonValidator::requireKnownKeys(*value, {"text", "view"}, "\"" + std::string(getKind()) + ".compare\"");
        next = Comparison{.text = text->get<std::string>(), .view = *read};
    }

    if (next == comparison) {
        return;
    }

    const bool sameText = next && comparison && next->text == comparison->text;
    comparison = std::move(next);
    if (comparison && !sameText) {
        compared = text::Document(comparison->text);
        differ = std::make_shared<text::LineDiff>();
        differ->setBefore(compared);
        matched.reset();
        hunks.clear();
        startHighlighter();
    }

    compare();
}

core::Json CodeEditor::writeCompare(std::string_view) const {
    if (!comparison) {
        return nullptr;
    }

    return core::Json{{"text", comparison->text}, {"view", core::EnumNames<CompareView>::name(comparison->view)}};
}

CodeTyping::Options CodeEditor::getTypingOptions() const noexcept {
    return {.indentWidth = static_cast<std::size_t>(indent), .pairs = pairs};
}

// The characters that code typing shapes type one at a time on the document as the ones before left it, a closer typed over only moves the carets, and the others type together as plain text. The services of the language hear the last character, which may ask for suggestions or a signature.
text::Editing::Result CodeEditor::type(Context&, std::string_view typed) {
    text::Editing& edits = getEditing();
    const CodeTyping::Options options = getTypingOptions();
    text::Editing::Result result;
    std::size_t plainStart = 0;
    std::size_t at = 0;
    char32_t last = 0;
    bool typedOver = false;
    while (at < typed.size()) {
        const std::size_t start = at;
        const char32_t codePoint = core::Utf8::decode(typed, at);
        last = codePoint;
        typedOver = false;
        const bool ascii = codePoint < 0x80U;
        const bool shaped = codePoint == U'\n' || codePoint == U'\t' || (ascii && (CodeTyping::findCloser(static_cast<char>(codePoint)) || CodeTyping::isCloser(static_cast<char>(codePoint))));
        if (!shaped) {
            continue;
        }

        if (start > plainStart) {
            result.merge(edits.insert(typed.substr(plainStart, start - plainStart), getNow()));
        }

        std::optional<CodeTyping::Edit> edit = CodeTyping::type(edits.getDocument(), edits.getSelection(), codePoint, options);
        if (!edit) {
            plainStart = start;
            continue;
        }

        typedOver = edit->changes.empty();
        result.merge(typedOver ? edits.select(edit->after) : edits.replace(std::move(edit->changes), edit->after, text::Transaction::Kind::Typing, getNow()));
        plainStart = at;
    }

    if (plainStart < typed.size()) {
        result.merge(edits.insert(typed.substr(plainStart), getNow()));
    }

    if (result.textChanged || typedOver) {
        services.noteTyped(last);
    }

    return result;
}

text::Editing::Result CodeEditor::runCommand(text::Editing::Command command, bool extend, const text::Editing::Surroundings& around) {
    text::Editing& edits = getEditing();
    if (command == text::Editing::Command::DeleteBackward) {
        std::optional<CodeTyping::Edit> edit = CodeTyping::erasePair(edits.getDocument(), edits.getSelection(), getTypingOptions());
        if (edit) {
            return edits.replace(std::move(edit->changes), edit->after, text::Transaction::Kind::Backspacing, around.time);
        }
    }

    return TextEditor::runCommand(command, extend, around);
}

// The native field types one character at a time, so a lone character before the caret gets the edit that typing it in the editor would have made.
text::Editing::Result CodeEditor::followNative(Context&, const text::Editing::Result& taken) {
    if (!taken.changes || taken.changes->getChanges().size() != 1) {
        return {};
    }

    const std::string& inserted = taken.changes->getChanges().front().text;
    if (!inserted.empty() && core::Utf8::countCodePoints(inserted) == 1) {
        std::size_t at = 0;
        services.noteTyped(core::Utf8::decode(inserted, at));
    }

    if (inserted.size() != 1) {
        return {};
    }

    text::Editing& edits = getEditing();
    std::optional<CodeTyping::Edit> edit = CodeTyping::follow(edits.getDocument(), edits.getSelection(), static_cast<unsigned char>(inserted.front()), getTypingOptions());
    if (!edit) {
        return {};
    }

    return edits.replace(std::move(edit->changes), edit->after, text::Transaction::Kind::Typing, getNow());
}

// A fold that an edit reaches shows its lines again, and the others follow the edit.
void CodeEditor::noteEdit(const text::ChangeSet& changes) {
    services.noteEdit(getNow());
    if (highlighter) {
        highlighter->edit(changes, getEditing().getDocument());
    }

    matchStale = true;
    miniStale = true;
    if (matched) {
        text::HunkMapper::edit(hunks, changes, *matched);
        matched = getEditing().getDocument();
    }

    compare();
    if (folds.empty()) {
        return;
    }

    std::size_t kept = 0;
    for (const Fold& fold : folds) {
        if (!isReached(fold, changes)) {
            folds[kept++] = {.from = changes.map(fold.from), .to = changes.map(fold.to)};
        }
    }

    folds.resize(kept);
    applyFolds(nullptr);
}

bool CodeEditor::isReached(const Fold& fold, const text::ChangeSet& changes) noexcept {
    for (const text::ChangeSet::Change& change : changes.getChanges()) {
        if (change.from <= fold.to && change.to >= fold.from) {
            return true;
        }
    }

    return false;
}

void CodeEditor::noteReplaced() {
    services.noteReplaced(getNow());
    folds.clear();
    applyFolds(nullptr);
    startHighlighter();
    matched.reset();
    hunks.clear();
    compare();
}

// A caret that lands on a line that a fold hides, as a search or a jump to a line puts it, shows the lines of that fold again.
void CodeEditor::noteSelection() {
    if (hidden.empty()) {
        return;
    }

    const text::Document& document = getEditing().getDocument();
    for (const text::Selection::Range& range : getEditing().getSelection().getRanges()) {
        const std::size_t line = document.getLineOf(range.head);
        const bool inside = std::ranges::any_of(hidden, [&](const TextEditorView::Hidden& lines) { return line >= lines.first && line <= lines.last; });
        if (inside) {
            unfold(line);
        }
    }
}

void CodeEditor::startHighlighter() {
    matchStale = true;
    foldableStale = true;
    miniStale = true;
    const std::shared_ptr<const text::HighlightRules> rules = findRules();
    comparedHighlighter.reset();
    if (!rules) {
        highlighter.reset();
        tokenLooks.clear();
        return;
    }

    if (comparison) {
        comparedHighlighter.emplace(rules, compared);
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
    startComparison(context);
    matchLines();
    if (comparison) {
        beforeStyle = Typography::getStyle(context, getFont());
        beforeStyle.color = context.getColor(Theme::Color::Text);
        beforeStyle.balance = text::Balance::None;
    }

    if (highlighter && !highlighter->isDone()) {
        if (!highlighter->update(kHighlightBudget)) {
            context.requestFrame();
        }

        matchStale = true;
        foldableStale = true;
        miniStale = true;
        return;
    }

    if (comparedHighlighter && !comparedHighlighter->isDone() && !comparedHighlighter->update(kHighlightBudget)) {
        context.requestFrame();
    }
}

void CodeEditor::colorLine(Context& context, const TextEditorView::Line& line, std::vector<text::ColorRun>& colors) {
    if (highlighter) {
        colorTokens(context, *highlighter, line.index, line.begin, line.text, colors);
    }
}

// The tokens of the line count bytes of the document, and the colors count the code points of the line.
void CodeEditor::colorTokens(Context& context, const text::RuleHighlighter& rules, std::size_t line, std::size_t begin, std::string_view text, std::vector<text::ColorRun>& colors) {
    lineTokens.clear();
    rules.findTokens(line, lineTokens);
    const std::size_t end = begin + text.size();
    std::size_t byte = 0;
    std::size_t codePoint = 0;
    for (const text::RangeSet::Range& token : lineTokens) {
        if (token.value >= tokenLooks.size() || !tokenLooks[token.value].color) {
            continue;
        }

        const std::size_t from = std::max(std::clamp(token.from, begin, end) - begin, byte);
        const std::size_t to = std::clamp(token.to, begin, end) - begin;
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

// The lane holds a square for the marks of each line and, while blocks fold, a narrower column of their arrows.
float CodeEditor::getMarkWidth(Context& context) const {
    return Typography::getLineHeight(context, getFont()) + getFoldWidth(context);
}

float CodeEditor::getFoldWidth(Context& context) const {
    return folding ? Typography::getLineHeight(context, getFont()) * 0.8F : 0.0F;
}

// Each mark is a square of the lane beside the first row of its line, which breakpoints fill more of than bookmarks and diagnostics, and each line that starts a block shows its arrow in the column of the folds.
bool CodeEditor::keepMarks(Context& context, const math::Rect2D& lane, math::Vec2 origin) {
    const float row = Typography::getLineHeight(context, getFont());
    const float foldWidth = getFoldWidth(context);
    const math::Rect2D markLane = context.mirror({lane.x, lane.y, lane.width - foldWidth, lane.height}, lane);
    foldLane = context.mirror({lane.getRight() - foldWidth, lane.y, foldWidth, lane.height}, lane);
    std::size_t count = 0;
    std::size_t arrows = 0;
    bool changed = false;
    if (foldWidth > 0.0F) {
        findFoldable();
    }

    const std::span<const TextEditorView::Line> lines = getView().getLines();
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const TextEditorView::Line& line = lines[index];
        const float top = origin.y + static_cast<float>(line.top);
        const auto first = std::ranges::lower_bound(shownMarkers, line.index + 1, {}, &Mark::line);
        for (auto mark = first; mark != shownMarkers.end() && mark->line == line.index + 1; ++mark) {
            const float side = std::min(markLane.width, line.height);
            const float inset = side * (mark->kind == Marker::Breakpoint ? 0.2F : (mark->kind == Marker::Bookmark ? 0.25F : 0.35F));
            const math::Rect2D box{markLane.x + (markLane.width - side) * 0.5F + inset, top + inset, side - inset * 2.0F, side - inset * 2.0F};
            if (count == shownMarks.size()) {
                shownMarks.emplace_back();
            }

            const ShownMark next{.box = box, .kind = mark->kind};
            changed = changed || shownMarks[count] != next;
            shownMarks[count++] = next;
        }

        if (foldWidth == 0.0F || foldable[index] == Foldable::None) {
            continue;
        }

        const bool folded = foldable[index] == Foldable::Folded;

        if (arrows == shownArrows.size()) {
            shownArrows.emplace_back();
        }

        const ShownArrow next{.center = {foldLane.getCenter().x, top + std::min(line.height, row) * 0.5F}, .folded = folded};
        changed = changed || shownArrows[arrows] != next;
        shownArrows[arrows++] = next;
    }

    changed = changed || count != shownMarkCount || arrows != shownArrowCount;
    shownMarkCount = count;
    shownArrowCount = arrows;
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

    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    const float size = foldLane.width * 0.3F;
    for (std::size_t index = 0; index < shownArrowCount; ++index) {
        const ShownArrow& arrow = shownArrows[index];
        Widgets::arrow(painter, context, arrow.center, size, arrow.folded ? Widgets::mirror(context, FocusDirection::Right) : FocusDirection::Down, muted);
    }
}

// A press on the arrow of a block folds it or shows it again, and any other press on the gutter reports its line.
bool CodeEditor::pressGutter(Context& context, std::size_t line, math::Vec2 point) {
    if (folding && foldLane.contains(point)) {
        if (isFolded(line)) {
            unfold(line);
            return true;
        }

        if (findFoldEnd(line, getEditing().getDocument().getLineCount())) {
            fold(context, line);
            return true;
        }
    }

    context.emit(*this, GutterPressed{.line = static_cast<int>(line + 1)});
    return true;
}

void CodeEditor::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name == "fold" || name == "unfold") {
        const auto line = arguments.is_object() ? arguments.find("line") : arguments.end();
        if (line == arguments.end() || !line->is_number_integer() || line->get<std::int64_t>() < 1 || arguments.size() != 1) {
            throw std::invalid_argument("The \"" + std::string(name) + "\" command of a \"" + std::string(getKind()) + "\" takes a table with \"line\", the number of a line from 1.");
        }

        const std::size_t index = std::min(line->get<std::size_t>(), getEditing().getDocument().getLineCount()) - 1;
        if (name == "unfold") {
            unfold(index);
        } else if (!isFolded(index)) {
            fold(context, index);
        }

        return;
    }

    if (name == "foldAll" || name == "unfoldAll") {
        if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
            throw std::invalid_argument("The \"" + std::string(name) + "\" command of a \"" + std::string(getKind()) + "\" takes no arguments.");
        }

        if (name == "foldAll") {
            foldAll(context);
        } else {
            folds.clear();
            applyFolds(nullptr);
        }

        return;
    }

    const std::optional<LanguageProvider::Service> service = ServiceCommands::fromName(name);
    const bool moves = name == "nextDiagnostic" || name == "previousDiagnostic";
    if (!service && !moves) {
        TextEditor::command(context, name, arguments);
        return;
    }

    if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
        throw std::invalid_argument("The \"" + std::string(name) + "\" command of a \"" + std::string(getKind()) + "\" takes no arguments.");
    }

    if (moves) {
        goToDiagnostic(context, name == "previousDiagnostic");
        return;
    }

    if (isReadOnly() && *service == LanguageProvider::Service::Formatting) {
        return;
    }

    services.ask(*service);
    invalidatePaint();
}

// Control and the space bar ask for the suggestions at the caret on every system, as editors of code do.
bool CodeEditor::handleKey(InputContext& input, const KeyEvent& event) {
    const input::KeyModifiers& modifiers = event.modifiers;
    const bool suggests = event.key == input::Key::Space && modifiers.control && !modifiers.shift && !modifiers.alt && !modifiers.super;
    if (!suggests || !isEditingNow() || isReadOnly()) {
        return TextEditor::handleKey(input, event);
    }

    if (event.down) {
        services.ask(LanguageProvider::Service::Suggestions);
        invalidatePaint();
    }

    return true;
}

text::Editing::Result CodeEditor::choose(Context&, Choice choice) {
    switch (choice) {
    case Choice::Previous:
        services.move(-1);
        break;
    case Choice::Next:
        services.move(1);
        break;
    case Choice::Accept:
        return services.accept(getEditing(), getNow());
    case Choice::Close:
        services.close();
        break;
    }

    return {};
}

// The services follow the text as this frame left it and draw over the editor, and what they changed, a formatting or a pick of the list, reaches the editor in the next frame, which lays the text out again.
void CodeEditor::renderPopups(Context& context) {
    const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
    const bool onPopups = pointer && services.contains(*pointer);
    services.notePointer(onPopups ? std::nullopt : findRestingOffset(context), getNow());

    const LanguageServices::Subject subject{.document = getDocumentName(), .language = getLanguageName(), .editing = isEditingNow() && !isReadOnly()};
    text::Editing::Result formatted = services.update(context, getEditing(), subject, getNow());
    if (services.takeDiagnosticsChanged()) {
        joinDiagnostics();
        DiagnosticsChanged counts;
        for (const LanguageProvider::Diagnostic& diagnostic : services.getDiagnostics()) {
            int& count = diagnostic.severity == LanguageProvider::Severity::Error ? counts.errors : diagnostic.severity == LanguageProvider::Severity::Warning ? counts.warnings : diagnostic.severity == LanguageProvider::Severity::Information ? counts.information : counts.hints;
            ++count;
        }

        context.emit(*this, counts);
        invalidatePaint();
    }

    if (formatted.isChanged()) {
        services.close();
        note(context, std::move(formatted));
        context.requestFrame();
        return;
    }

    LanguageServices::Anchors anchors{.caret = getCaretBox({.position = getEditing().getSelection().getMain().head})};
    if (const std::optional<std::pair<std::size_t, std::size_t>> range = services.getHoverRange()) {
        const math::Rect2D from = getCaretBox({.position = range->first});
        const math::Rect2D to = getCaretBox({.position = range->second, .endsRow = true});
        anchors.hovered = {std::min(from.x, to.x), from.y, std::max(std::abs(to.x - from.x), from.width), from.height};
    }

    if (services.draw(context, anchors)) {
        note(context, services.accept(getEditing(), getNow()));
        context.requestFrame();
    }
}

std::string_view CodeEditor::getLanguageName() const {
    if (codeLanguage && codeLanguage->is_string()) {
        return codeLanguage->get_ref<const std::string&>();
    }

    const std::string& document = getDocumentName();
    const std::size_t dot = document.rfind('.');
    return dot == std::string::npos ? std::string_view() : std::string_view(document).substr(dot + 1);
}

// The marks of the app come first on a line, and a diagnostic of an error, a warning or an information marks its line once with the most severe of them where the app marks it with nothing of that kind.
void CodeEditor::joinDiagnostics() {
    const std::vector<LanguageProvider::Diagnostic>& diagnostics = services.getDiagnostics();
    annotations.clear();
    std::ranges::merge(decorations, diagnostics, std::back_inserter(annotations), {}, &LanguageProvider::Diagnostic::line, &LanguageProvider::Diagnostic::line);

    shownMarkers.assign(markers.begin(), markers.end());
    for (std::size_t index = 0; index < diagnostics.size();) {
        const std::size_t line = diagnostics[index].line;
        LanguageProvider::Severity worst = LanguageProvider::Severity::Hint;
        for (; index < diagnostics.size() && diagnostics[index].line == line; ++index) {
            worst = std::min(worst, diagnostics[index].severity);
        }

        if (worst == LanguageProvider::Severity::Hint) {
            continue;
        }

        const Marker kind = worst == LanguageProvider::Severity::Error ? Marker::Error : worst == LanguageProvider::Severity::Warning ? Marker::Warning : Marker::Information;
        const bool marked = std::ranges::any_of(markers, [&](const Mark& mark) { return mark.line == line && mark.kind == kind; });
        if (!marked) {
            shownMarkers.push_back({.line = line, .kind = kind});
        }
    }

    std::ranges::stable_sort(shownMarkers, {}, &Mark::line);
    invalidatePaint();
}

// The decorations and diagnostics that matter, every severity but a hint, are the stops, and the caret goes to the first one past it, or the last one before it, around the ends of the text.
void CodeEditor::goToDiagnostic(Context& context, bool backward) {
    const text::Document& document = getEditing().getDocument();
    const std::size_t caret = getEditing().getSelection().getMain().head;
    std::optional<std::size_t> first;
    std::optional<std::size_t> last;
    std::optional<std::size_t> found;
    for (const LanguageProvider::Diagnostic& annotation : annotations) {
        if (annotation.severity == LanguageProvider::Severity::Hint || annotation.line > document.getLineCount()) {
            continue;
        }

        // A decoration of the app may name a column that an edit since took away, which lands at the end of its line, as its underline does.
        const std::size_t lineEnd = LanguageServices::toPosition(document, document.getLineEnd(annotation.line - 1)).column;
        const std::size_t column = std::min(std::max<std::size_t>(annotation.from, 1), lineEnd);
        const std::size_t offset = LanguageServices::toOffset(document, {.line = annotation.line, .column = column});
        first = first ? std::min(*first, offset) : offset;
        last = last ? std::max(*last, offset) : offset;
        if (!backward && offset > caret && (!found || offset < *found)) {
            found = offset;
        } else if (backward && offset < caret && (!found || offset > *found)) {
            found = offset;
        }
    }

    if (!first) {
        return;
    }

    goTo(context, found ? *found : (backward ? *last : *first));
}

bool CodeEditor::isFolded(std::size_t line) const {
    return std::ranges::binary_search(folds, getEditing().getDocument().getLineEnd(line), {}, &Fold::from);
}

void CodeEditor::findFoldable() {
    const std::uint64_t revision = getView().getRevision();
    if (!foldableStale && foldableRevision == revision && foldableIndent == indent) {
        return;
    }

    foldableStale = false;
    foldableRevision = revision;
    foldableIndent = indent;
    foldable.clear();
    for (const TextEditorView::Line& line : getView().getLines()) {
        if (isFolded(line.index)) {
            foldable.push_back(Foldable::Folded);
        } else {
            foldable.push_back(findFoldEnd(line.index, kFoldLookahead) ? Foldable::Open : Foldable::None);
        }
    }
}

// The indentation of a line in columns, where a tab reaches the next stop, or nothing for a line of spaces alone.
std::optional<std::size_t> CodeEditor::findIndent(std::size_t line) {
    const text::Document& document = getEditing().getDocument();
    lineText.clear();
    document.appendText(document.getLineStart(line), document.getLineEnd(line), lineText);
    const std::size_t stop = indent > 0 ? static_cast<std::size_t>(indent) : 4;
    std::size_t columns = 0;
    for (const char character : lineText) {
        if (character == ' ') {
            ++columns;
        } else if (character == '\t') {
            columns = (columns / stop + 1) * stop;
        } else {
            return columns;
        }
    }

    return std::nullopt;
}

// A region that opens on the line folds through the line that closes it, and otherwise the lines after it that indent deeper fold, up to the last of them that is not blank.
std::optional<std::size_t> CodeEditor::findFoldEnd(std::size_t line, std::size_t limit) {
    const std::size_t lineCount = getEditing().getDocument().getLineCount();
    const std::size_t stop = std::min(lineCount, line + 1 + limit);
    if (highlighter && highlighter->isRegionOpen(line) && (line == 0 || !highlighter->isRegionOpen(line - 1))) {
        std::size_t next = line + 1;
        while (next < stop && highlighter->isRegionOpen(next)) {
            ++next;
        }

        return std::min(next, lineCount - 1) > line ? std::optional<std::size_t>(std::min(next, lineCount - 1)) : std::nullopt;
    }

    const std::optional<std::size_t> base = findIndent(line);
    if (!base) {
        return std::nullopt;
    }

    std::optional<std::size_t> last;
    for (std::size_t next = line + 1; next < stop; ++next) {
        const std::optional<std::size_t> deeper = findIndent(next);
        if (!deeper) {
            continue;
        }

        if (*deeper <= *base) {
            break;
        }

        last = next;
    }

    return last;
}

void CodeEditor::addFold(std::size_t header, std::size_t last) {
    const text::Document& document = getEditing().getDocument();
    const Fold added{.from = document.getLineEnd(header), .to = document.getLineEnd(last)};
    const auto at = std::ranges::lower_bound(folds, added.from, {}, &Fold::from);
    if (at == folds.end() || at->from != added.from) {
        folds.insert(at, added);
    }
}

void CodeEditor::fold(Context& context, std::size_t line) {
    const std::optional<std::size_t> last = findFoldEnd(line, getEditing().getDocument().getLineCount());
    if (!last) {
        return;
    }

    addFold(line, *last);
    applyFolds(&context);
}

// Unfolds the folds that start at the line or hide it.
void CodeEditor::unfold(std::size_t line) {
    const text::Document& document = getEditing().getDocument();
    std::size_t kept = 0;
    for (const Fold& fold : folds) {
        const std::size_t header = document.getLineOf(fold.from);
        const bool over = header == line || (line > header && line <= document.getLineOf(fold.to));
        if (!over) {
            folds[kept++] = fold;
        }
    }

    if (kept != folds.size()) {
        folds.resize(kept);
        applyFolds(nullptr);
    }
}

// One pass keeps a stack of the lines whose blocks are open, which a line that indents no deeper closes, and the regions of the rules fold from the lines that open them.
void CodeEditor::foldAll(Context& context) {
    const std::size_t lineCount = getEditing().getDocument().getLineCount();
    std::vector<std::pair<std::size_t, std::size_t>> open;
    std::size_t lastSolid = 0;
    for (std::size_t line = 0; line < lineCount; ++line) {
        if (highlighter && highlighter->isRegionOpen(line) && (line == 0 || !highlighter->isRegionOpen(line - 1))) {
            if (const std::optional<std::size_t> last = findFoldEnd(line, lineCount)) {
                addFold(line, *last);
            }
        }

        const std::optional<std::size_t> depth = findIndent(line);
        if (!depth) {
            continue;
        }

        while (!open.empty() && open.back().second >= *depth) {
            if (lastSolid > open.back().first) {
                addFold(open.back().first, lastSolid);
            }

            open.pop_back();
        }

        open.emplace_back(line, *depth);
        lastSolid = line;
    }

    for (auto block = open.rbegin(); block != open.rend(); ++block) {
        if (lastSolid > block->first) {
            addFold(block->first, lastSolid);
        }
    }

    applyFolds(&context);
}

// Nested folds hide inside the fold around them, and a caret that a fold hides moves to the end of the line that starts it.
void CodeEditor::applyFolds(Context* context) {
    const text::Document& document = getEditing().getDocument();
    foldableStale = true;
    hidden.clear();
    for (const Fold& fold : folds) {
        const std::size_t first = document.getLineOf(fold.from) + 1;
        const std::size_t last = document.getLineOf(fold.to);
        if (!hidden.empty() && first <= hidden.back().last + 1) {
            hidden.back().last = std::max(hidden.back().last, last);
        } else if (first <= last) {
            hidden.push_back({.first = first, .last = last});
        }
    }

    hideLines(hidden);
    if (context == nullptr || hidden.empty()) {
        return;
    }

    std::vector<text::Selection::Range> ranges = getEditing().getSelection().getRanges();
    bool moved = false;
    for (text::Selection::Range& range : ranges) {
        for (std::size_t* end : {&range.anchor, &range.head}) {
            const std::size_t line = document.getLineOf(*end);
            const auto inside = std::ranges::find_if(hidden, [&](const TextEditorView::Hidden& lines) { return line >= lines.first && line <= lines.last; });
            if (inside != hidden.end()) {
                *end = document.getLineEnd(inside->first - 1);
                moved = true;
            }
        }
    }

    if (moved) {
        note(*context, getEditing().select(text::Selection(std::move(ranges), getEditing().getSelection().getMainIndex())));
    }
}

// The pair is found again only after an edit, a move of the caret, more highlighting or a change of whether the editor looks for it, and its boxes follow the scroll in every frame.
bool CodeEditor::keepUnderlay(Context& context, math::Vec2 offset) {
    const text::Selection::Range& main = getEditing().getSelection().getMain();
    const bool matching = brackets && main.empty();
    if (matchStale || main.head != matchCaret || matching != matchSought) {
        match.reset();
        if (matching) {
            findMatch();
        }

        matchCaret = main.head;
        matchSought = matching;
        matchStale = false;
    }

    matchBoxes.clear();
    if (match) {
        appendBoxes((*match)[0], (*match)[0] + 1, offset, matchBoxes);
        appendBoxes((*match)[1], (*match)[1] + 1, offset, matchBoxes);
    }

    const bool comparedChanged = keepComparedUnder(context, offset);
    return keepBoxes(matchBoxes, shownMatch) || comparedChanged;
}

void CodeEditor::paintUnderlay(Painter& painter, Context& context) const {
    paintComparison(painter, context, comparedUnder);
    const math::Color color = context.getColor(Theme::Color::BorderStrong);
    const float width = std::max(1.0F, context.getMetric(Theme::Metric::BorderWidth));
    for (const math::Rect2D& box : shownMatch) {
        Surfaces::outline(painter, box, color, 0.0F, width);
    }
}

// Each decoration of a line that shows underlines its columns with a wave, and the messages of the line follow its end in the color of its most severe decoration, as the mark of a fold does after the line that starts it.
bool CodeEditor::keepOverlay(Context& context, math::Vec2 offset) {
    const math::Vec2 origin = getOrigin() - offset;
    const float gap = context.getMetric(Theme::Metric::ControlPaddingX);
    const float amplitude = std::max(1.0F, Typography::getLineHeight(context, getFont()) * 0.06F);
    nextPoints.clear();
    nextWaves.clear();
    nextNoteCount = 0;
    for (const TextEditorView::Line& line : getView().getLines()) {
        const auto first = std::ranges::lower_bound(annotations, line.index + 1, {}, &LanguageProvider::Diagnostic::line);
        const bool folded = isFolded(line.index);
        if (!folded && (first == annotations.end() || first->line != line.index + 1)) {
            continue;
        }

        const math::Rect2D end = getView().getCaretBox({.position = toView(line.end)}).translated(origin);
        if (nextNoteCount == nextNotes.size()) {
            nextNotes.emplace_back();
        }

        ShownNote& note = nextNotes[nextNoteCount++];
        note.text.clear();
        note.severity = LanguageProvider::Severity::Hint;
        note.folded = folded;
        if (folded) {
            note.text.assign("\u2026");
        }

        for (auto decoration = first; decoration != annotations.end() && decoration->line == line.index + 1; ++decoration) {
            if (!decoration->message.empty()) {
                note.text.append(note.text.empty() ? "" : "  ").append(decoration->message);
                note.severity = std::min(note.severity, decoration->severity);
            }

            if (decoration->severity == LanguageProvider::Severity::Hint) {
                continue;
            }

            const std::size_t from = decoration->from == 0 ? 0 : core::Utf8::getOffset(line.text, decoration->from - 1);
            const std::size_t to = decoration->to == 0 ? line.text.size() : core::Utf8::getOffset(line.text, decoration->to);
            columnBoxes.clear();
            appendBoxes(line.begin + from, line.begin + to, offset, columnBoxes);
            for (const math::Rect2D& box : columnBoxes) {
                const std::size_t start = nextPoints.size();
                for (float x = box.x; x < box.getRight() + amplitude; x += amplitude * 2.0F) {
                    const bool up = ((nextPoints.size() - start) % 2) == 1;
                    nextPoints.push_back({std::min(x, box.getRight()), box.getBottom() - (up ? amplitude * 2.0F : amplitude)});
                }

                nextWaves.push_back({.first = start, .count = nextPoints.size() - start, .severity = decoration->severity});
            }
        }

        note.box = {end.getRight() + gap, end.y, 100000.0F, end.height};
        if (note.text.empty()) {
            --nextNoteCount;
        }
    }

    const bool notesChanged = nextNoteCount != noteCount || !std::equal(nextNotes.begin(), nextNotes.begin() + static_cast<std::ptrdiff_t>(nextNoteCount), notes.begin());
    const bool changed = notesChanged || nextPoints != wavePoints || nextWaves != waves;
    if (!changed) {
        return false;
    }

    std::swap(nextPoints, wavePoints);
    std::swap(nextWaves, waves);
    if (notes.size() < nextNoteCount) {
        notes.resize(nextNoteCount);
    }

    for (std::size_t index = 0; index < nextNoteCount; ++index) {
        notes[index].text.assign(nextNotes[index].text);
        notes[index].box = nextNotes[index].box;
        notes[index].severity = nextNotes[index].severity;
        notes[index].folded = nextNotes[index].folded;
    }

    noteCount = nextNoteCount;
    return true;
}

void CodeEditor::paintOverlay(Painter& painter, Context& context) const {
    const float width = std::max(1.0F, context.getMetric(Theme::Metric::BorderWidth));
    for (const ShownWave& wave : waves) {
        const std::span<const math::Vec2> points(wavePoints.data() + wave.first, wave.count);
        painter.drawPolyline(points, {.width = width, .color = context.getColor(getSeverityColor(wave.severity, false))});
    }

    for (std::size_t index = 0; index < noteCount; ++index) {
        const ShownNote& note = notes[index];
        if (note.folded) {
            const math::Vec2 size = Typography::measure(context, getFont(), "\u2026");
            Surfaces::fill(painter, {note.box.x, note.box.y, size.x + 4.0F, note.box.height}, context.getColor(Theme::Color::AccentBackground), 3.0F);
        }

        const math::Color color = context.getColor(note.folded ? Theme::Color::TextMuted : getSeverityColor(note.severity, true));
        Typography::drawAligned(painter, context, getFont(), note.box.translated({note.folded ? 2.0F : 0.0F, 0.0F}), color, note.text, Alignment::Start);
    }
}

Theme::Color CodeEditor::getSeverityColor(LanguageProvider::Severity severity, bool text) noexcept {
    switch (severity) {
    case LanguageProvider::Severity::Error:
        return text ? Theme::Color::DangerText : Theme::Color::Danger;
    case LanguageProvider::Severity::Warning:
        return text ? Theme::Color::WarningText : Theme::Color::Warning;
    case LanguageProvider::Severity::Information:
        return text ? Theme::Color::InformationText : Theme::Color::Information;
    case LanguageProvider::Severity::Hint:
        return Theme::Color::TextMuted;
    }

    return Theme::Color::TextMuted;
}

void CodeEditor::compare() {
    const text::Document& document = getEditing().getDocument();
    compareStale = false;
    if (!comparison) {
        matched.reset();
        takeHunks({});
        return;
    }

    // The comparison that runs on the task pool holds the lines, so a text that became short meanwhile waits for it too.
    if (comparing || compared.getLineCount() + document.getLineCount() > kInlineCompare) {
        compareStale = true;
        takeHunks(std::move(hunks));
        return;
    }

    matched = document;
    takeHunks(findHunks(*differ, document));
}

std::vector<text::LineDiff::Hunk> CodeEditor::findHunks(text::LineDiff& differ, const text::Document& document) {
    const std::span<const text::LineDiff::Hunk> found = differ.compare(document);
    return {found.begin(), found.end()};
}

// A comparison of a text that changed while it ran says nothing about the text that shows, whose hunks already follow the edits, so the next one starts in its place.
void CodeEditor::startComparison(Context& context) {
    if (!compareStale || comparing) {
        return;
    }

    compareStale = false;
    comparing = true;
    // clang-format off
    context.getJobs().run([running = differ, document = getEditing().getDocument()] { return findHunks(*running, document); }, [this, running = differ, document = getEditing().getDocument()](core::Result<std::vector<text::LineDiff::Hunk>> result) {
        comparing = false;
        invalidatePaint();
        if (!result.isOk()) {
            throw std::runtime_error(std::move(result).getFailure().message);
        }

        if (comparison && !compareStale && running == differ) {
            matched = document;
            takeHunks(std::move(result).getValue());
        }
    }, {.owner = getLifetime()});
    // clang-format on
}

// Inline, the lines that a hunk removes show in a gap above the lines it adds, and side by side the lines of a hunk face each other and the side with fewer lines leaves a gap below them. The shift of a hunk is how many lines the document compared holds more than the text before the hunk.
void CodeEditor::takeHunks(std::vector<text::LineDiff::Hunk> found) {
    hunks = std::move(found);
    gaps.clear();
    shifts.clear();
    const bool beside = comparison && comparison->view == CompareView::SideBySide;
    std::ptrdiff_t shift = 0;
    for (const text::LineDiff::Hunk& hunk : hunks) {
        shifts.push_back(shift);
        shift += static_cast<std::ptrdiff_t>(hunk.beforeCount) - static_cast<std::ptrdiff_t>(hunk.afterCount);
        if (beside && hunk.beforeCount > hunk.afterCount) {
            gaps.push_back({.line = hunk.afterFirst + hunk.afterCount, .rows = hunk.beforeCount - hunk.afterCount});
        } else if (!beside && hunk.beforeCount > 0) {
            gaps.push_back({.line = hunk.afterFirst, .rows = hunk.beforeCount});
        }
    }

    shifts.push_back(shift);
    leaveGaps(gaps);
}

void CodeEditor::matchLines() {
    lineMatches.clear();
    if (!comparison || !matched) {
        return;
    }

    const std::size_t lineCount = getEditing().getDocument().getLineCount();
    for (const TextEditorView::Line& line : getView().getLines()) {
        LineMatch& place = lineMatches.emplace_back();
        const auto next = std::ranges::partition_point(hunks, [&](const text::LineDiff::Hunk& hunk) { return hunk.afterFirst + hunk.afterCount <= line.index; });
        const auto index = static_cast<std::size_t>(next - hunks.begin());
        if (next != hunks.end() && next->afterFirst <= line.index) {
            const std::size_t row = line.index - next->afterFirst;
            place.changed = true;
            place.before = row < next->beforeCount ? std::optional(next->beforeFirst + row) : std::nullopt;
        } else {
            place.before = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(line.index) + shifts[index]);
        }

        std::tie(place.aboveFirst, place.aboveCount) = findGapLines(line.index);
        if (line.index + 1 == lineCount) {
            std::tie(place.belowFirst, place.belowCount) = findGapLines(lineCount);
        }
    }
}

// The lines of the document compared that show in the gap above a line, as the first one and their count.
std::pair<std::size_t, std::size_t> CodeEditor::findGapLines(std::size_t line) const {
    if (comparison->view == CompareView::SideBySide) {
        const auto found = std::ranges::partition_point(hunks, [&](const text::LineDiff::Hunk& hunk) { return hunk.afterFirst + hunk.afterCount < line; });
        const bool gap = found != hunks.end() && found->afterFirst + found->afterCount == line && found->beforeCount > found->afterCount;
        return gap ? std::pair(found->beforeFirst + found->afterCount, found->beforeCount - found->afterCount) : std::pair<std::size_t, std::size_t>(0, 0);
    }

    const auto found = std::ranges::partition_point(hunks, [&](const text::LineDiff::Hunk& hunk) { return hunk.afterFirst < line; });
    const bool gap = found != hunks.end() && found->afterFirst == line && found->beforeCount > 0;
    return gap ? std::pair(found->beforeFirst, found->beforeCount) : std::pair<std::size_t, std::size_t>(0, 0);
}

// Side by side, the lane shows the line of the document compared that matches each line that shows and the lines of its gaps, at the height of the lines and across as far as the lines scroll, on a band where they changed.
bool CodeEditor::keepCompared(Context& context, const math::Rect2D& lane, math::Vec2 origin) {
    std::size_t used = 0;
    nextBands.clear();
    comparedLane.clip = lane;
    if (lane.width <= 0.0F || lineMatches.empty()) {
        return finishShown(comparedLane, used);
    }

    const float row = getView().getRowHeight();
    const float x = lane.x + origin.x - getTextBox().x;
    bool changed = false;
    const std::span<const TextEditorView::Line> lines = getView().getLines();
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const TextEditorView::Line& line = lines[index];
        const LineMatch& place = lineMatches[index];
        const float top = origin.y + static_cast<float>(line.top);
        if (place.before) {
            changed = putBefore(context, comparedLane, used, *place.before, {x, top}) || changed;
        }

        if (place.before && place.changed) {
            nextBands.push_back({.box = {lane.x, top, lane.width, row}, .removed = true});
        }

        for (std::size_t gapRow = 0; gapRow < place.aboveCount; ++gapRow) {
            const float y = top - static_cast<float>(place.aboveCount - gapRow) * row;
            changed = putBefore(context, comparedLane, used, place.aboveFirst + gapRow, {x, y}) || changed;
            nextBands.push_back({.box = {lane.x, y, lane.width, row}, .removed = true});
        }

        for (std::size_t gapRow = 0; gapRow < place.belowCount; ++gapRow) {
            const float y = top + line.height + static_cast<float>(gapRow) * row;
            changed = putBefore(context, comparedLane, used, place.belowFirst + gapRow, {x, y}) || changed;
            nextBands.push_back({.box = {lane.x, y, lane.width, row}, .removed = true});
        }
    }

    return finishShown(comparedLane, used) || changed;
}

// Under the lines, a line that the comparison added or changed shows on a band, and inline the lines that it removed show in the gaps above the lines, on bands of their own.
bool CodeEditor::keepComparedUnder(Context& context, math::Vec2 offset) {
    std::size_t used = 0;
    nextBands.clear();
    if (lineMatches.empty()) {
        return finishShown(comparedUnder, used);
    }

    const math::Vec2 origin = getOrigin() - offset;
    const math::Rect2D& box = getTextBox();
    const float row = getView().getRowHeight();
    const bool beside = comparison->view == CompareView::SideBySide;
    bool changed = false;
    const std::span<const TextEditorView::Line> lines = getView().getLines();
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const TextEditorView::Line& line = lines[index];
        const LineMatch& place = lineMatches[index];
        const float top = origin.y + static_cast<float>(line.top);
        if (place.changed) {
            nextBands.push_back({.box = {box.x, top, box.width, line.height}, .removed = false});
        }

        if (beside) {
            continue;
        }

        for (std::size_t gapRow = 0; gapRow < place.aboveCount; ++gapRow) {
            const float y = top - static_cast<float>(place.aboveCount - gapRow) * row;
            changed = putBefore(context, comparedUnder, used, place.aboveFirst + gapRow, {origin.x, y}) || changed;
            nextBands.push_back({.box = {box.x, y, box.width, row}, .removed = true});
        }

        for (std::size_t gapRow = 0; gapRow < place.belowCount; ++gapRow) {
            const float y = top + line.height + static_cast<float>(gapRow) * row;
            changed = putBefore(context, comparedUnder, used, place.belowFirst + gapRow, {origin.x, y}) || changed;
            nextBands.push_back({.box = {box.x, y, box.width, row}, .removed = true});
        }
    }

    return finishShown(comparedUnder, used) || changed;
}

// A line of the document compared takes the place of the next shown line, which keeps its storage and changes only when its text, its place or its colors do.
bool CodeEditor::putBefore(Context& context, ShownComparison& shown, std::size_t& used, std::size_t line, math::Vec2 at) {
    const std::size_t begin = compared.getLineStart(line);
    beforeText.clear();
    compared.appendText(begin, compared.getLineEnd(line), beforeText);
    beforeColors.clear();
    if (comparedHighlighter) {
        colorTokens(context, *comparedHighlighter, line, begin, beforeText, beforeColors);
    }

    if (used == shown.lines.size()) {
        shown.lines.emplace_back();
    }

    ShownBefore& kept = shown.lines[used++];
    if (kept.text == beforeText && kept.at == at && kept.colors == beforeColors) {
        return false;
    }

    kept.text.assign(beforeText);
    kept.at = at;
    kept.colors.assign(beforeColors.begin(), beforeColors.end());
    return true;
}

// The bands of this frame replace the ones shown only when they changed, and the lines past the ones that this frame used stop showing.
bool CodeEditor::finishShown(ShownComparison& shown, std::size_t used) {
    bool changed = used != shown.lineCount;
    shown.lineCount = used;
    if (nextBands != shown.bands) {
        std::swap(nextBands, shown.bands);
        changed = true;
    }

    return changed;
}

void CodeEditor::paintComparison(Painter& painter, Context& context, const ShownComparison& shown) const {
    for (const ShownBand& band : shown.bands) {
        Surfaces::fill(painter, band.box, context.getColor(band.removed ? Theme::Color::DangerBackground : Theme::Color::SuccessBackground), 0.0F);
    }

    for (std::size_t index = 0; index < shown.lineCount; ++index) {
        const ShownBefore& line = shown.lines[index];
        Typography::drawLayout(painter, context, getFont(), line.text, beforeStyle, line.at, line.colors);
    }
}

void CodeEditor::paintCompared(Painter& painter, Context& context) const {
    if (comparedLane.bands.empty() && comparedLane.lineCount == 0) {
        return;
    }

    painter.pushClip(comparedLane.clip);
    paintComparison(painter, context, comparedLane);
    painter.popClip();
}

// The minimap is a lane at the end as wide as five lines of text are high, and the document compared side by side takes half of the room before the gutter.
float CodeEditor::getLaneWidth(Context& context, Lane lane, float room) const {
    if (lane == Lane::Start) {
        return comparison && comparison->view == CompareView::SideBySide ? room * 0.5F : 0.0F;
    }

    return minimap ? Typography::getLineHeight(context, getFont()) * 5.0F : 0.0F;
}

bool CodeEditor::keepLane(Context& context, Lane lane, const math::Rect2D& box, math::Vec2 origin, double scroll, float height) {
    return lane == Lane::Start ? keepCompared(context, box, origin) : keepMinimap(context, box, scroll, height);
}

void CodeEditor::paintLanes(Painter& painter, Context& context) const {
    paintCompared(painter, context);
    paintMinimap(painter, context);
}

// Each line of the document is a row of a few points, whose runs of characters take the colors of their tokens, and a document taller than the lane shows the rows around the scroll in proportion, with a box over the lines that show.
bool CodeEditor::keepMinimap(Context& context, const math::Rect2D& side, double scroll, float height) {
    if (!minimap || side.width <= 0.0F) {
        const bool had = !miniBlocks.empty() || miniShown.height > 0.0F;
        miniBlocks.clear();
        miniShown = {};
        miniStale = true;
        return had;
    }

    const text::Document& document = getEditing().getDocument();
    const std::size_t lineCount = document.getLineCount();
    const float row = std::max(1.5F, Typography::getLineHeight(context, getFont()) * 0.12F);
    const auto visibleRows = static_cast<std::size_t>(side.height / row);
    const double reach = std::max(1.0, getView().getHeight() - static_cast<double>(height));
    const double share = std::clamp(scroll / reach, 0.0, 1.0);
    const std::size_t first = lineCount > visibleRows ? static_cast<std::size_t>(share * static_cast<double>(lineCount - visibleRows)) : 0;
    const std::size_t last = std::min(lineCount, first + visibleRows);
    const std::size_t top = std::clamp(getView().findLine(scroll), first, last);
    const std::size_t bottom = std::clamp(getView().findLine(scroll + static_cast<double>(height)) + 1, top, last);
    const math::Rect2D shown{side.x, side.y + static_cast<float>(top - first) * row, side.width, static_cast<float>(bottom - top) * row};
    bool changed = shown != miniShown;
    miniShown = shown;
    if (!miniStale && first == miniFirst && side == miniArea && row == miniRow) {
        return changed;
    }

    miniStale = false;
    miniFirst = first;
    miniArea = side;
    miniRow = row;
    nextBlocks.clear();
    const float column = row * 0.6F;
    const auto columns = static_cast<std::size_t>(side.width / column);

    // The lines load again, since an edit may have changed the line that the last scan kept.
    scanLine = std::numeric_limits<std::size_t>::max();
    for (std::size_t line = first; line < last; ++line) {
        loadLine(line);
        const float y = side.y + static_cast<float>(line - first) * row;

        // The characters past the lane never show, so a line of any length costs only what fits in it.
        const std::size_t shownEnd = std::min(scanText.size(), columns);
        std::size_t start = 0;
        while (start < shownEnd) {
            if (scanText[start] == ' ' || scanText[start] == '\t') {
                ++start;
                continue;
            }

            const std::optional<Theme::Color> color = findTokenColor(scanStart + start);
            std::size_t end = start + 1;
            while (end < shownEnd && scanText[end] != ' ' && scanText[end] != '\t' && findTokenColor(scanStart + end) == color) {
                ++end;
            }

            const float x = side.x + static_cast<float>(start) * column;
            nextBlocks.push_back({.box = {x, y, std::min(static_cast<float>(end - start) * column, side.getRight() - x), row * 0.8F}, .color = color});
            start = end;
        }
    }

    if (nextBlocks != miniBlocks) {
        std::swap(nextBlocks, miniBlocks);
        changed = true;
    }

    return changed;
}

void CodeEditor::paintMinimap(Painter& painter, Context& context) const {
    if (miniBlocks.empty() && miniShown.height <= 0.0F) {
        return;
    }

    for (const MiniBlock& block : miniBlocks) {
        const math::Color color = context.getColor(block.color.value_or(Theme::Color::TextMuted));
        Surfaces::fill(painter, block.box, color.withAlpha(color.a * 0.7F), 0.0F);
    }

    const math::Color shade = context.getColor(Theme::Color::TextMuted);
    Surfaces::fill(painter, miniShown, shade.withAlpha(shade.a * 0.18F), 0.0F);
}

std::optional<std::size_t> CodeEditor::findLaneLine(math::Vec2 point) const {
    if (!minimap || miniRow <= 0.0F) {
        return std::nullopt;
    }

    const auto row = static_cast<std::size_t>(std::max(0.0F, point.y - miniArea.y) / miniRow);
    return std::min(miniFirst + row, getEditing().getDocument().getLineCount() - 1);
}

std::optional<Theme::Color> CodeEditor::findTokenColor(std::size_t offset) const noexcept {
    for (const text::RangeSet::Range& token : scanTokens) {
        if (offset >= token.from && offset < token.to) {
            return token.value < tokenLooks.size() ? tokenLooks[token.value].color : std::nullopt;
        }
    }

    return std::nullopt;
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

void CodeEditor::writeDefaultStyle(Context& context, ComponentStyle& written) const {
    TextEditor::writeDefaultStyle(context, written);
    Popup::writeDefaultSurface(context, written);
}

} // namespace haylen::ui
