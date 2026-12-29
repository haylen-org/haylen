#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/HighlightRules.hpp"
#include "haylen/text/LineDiff.hpp"
#include "haylen/text/RangeSet.hpp"
#include "haylen/text/RuleHighlighter.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/LanguageProvider.hpp"
#include "ui/components/inputs/LanguageServices.hpp"
#include "ui/components/inputs/TextEditor.hpp"
#include "ui/editing/CodeTyping.hpp"

namespace haylen::ui {

// An editor of code over the text editor: it colors the tokens of a language in the colors of the theme, keeps the indentation as the person types, closes brackets and quotes, marks the bracket that matches the one at the caret, folds blocks by their indentation and the regions of the rules, shows the marks of the lines, such as breakpoints, in a lane of its gutter, underlines diagnostics with their messages after their lines, shows a minimap, compares its text with another document, inline or side by side, and shows the services that the provider of its language answers: suggestions, hints, signatures, code actions, formatting and diagnostics.
class CodeEditor final : public TextEditor {
  public:
    // What a mark of a line stands for, which sets how the gutter draws it.
    enum class Marker : std::uint8_t {
        Breakpoint,
        Bookmark,
        Error,
        Warning,
        Information,
    };

    // A mark on a line, counted from one.
    struct Mark {
        std::size_t line = 1;
        Marker kind = Marker::Breakpoint;

        friend bool operator==(const Mark&, const Mark&) = default;
    };

    // How a comparison shows the document that the editor compares its text with: the lines that only that document holds between the lines of the editor, or the whole document in a lane before the gutter, each line beside the line it matches.
    enum class CompareView : std::uint8_t {
        Inline,
        SideBySide,
    };

    // The document that the editor compares its text with, such as the text that a file had before the person changed it.
    struct Comparison {
        std::string text;
        CompareView view = CompareView::Inline;

        friend bool operator==(const Comparison&, const Comparison&) = default;
    };

    // The diagnostics that the provider of the language answered changed, with how many of each severity they hold.
    struct DiagnosticsChanged {
        static constexpr std::string_view kName = "diagnostics";

        int errors = 0;
        int warnings = 0;
        int information = 0;
        int hints = 0;

        static void describe(core::TypeBuilder<DiagnosticsChanged>& type) {
            type.name("CodeEditorDiagnosticsChanged").category(core::TypeDescriptor::Category::Event).field<&DiagnosticsChanged::errors>("errors").field<&DiagnosticsChanged::warnings>("warnings").field<&DiagnosticsChanged::information>("information").field<&DiagnosticsChanged::hints>("hints");
        }
    };

    // The person pressed the gutter beside a line, counted from one, as a press that sets a breakpoint does.
    struct GutterPressed {
        static constexpr std::string_view kName = "gutter";

        int line = 1;

        static void describe(core::TypeBuilder<GutterPressed>& type) {
            type.name("CodeEditorGutterPressed").category(core::TypeDescriptor::Category::Event).field<&GutterPressed::line>("line");
        }
    };

    // The most lines that the search for the bracket that matches the one at the caret goes through, either way.
    static constexpr std::size_t kMatchLines = 2000;

    // The time that highlighting takes from each frame, which a long document spreads over several frames.
    static constexpr std::chrono::microseconds kHighlightBudget{1500};

    // The commands that ask the provider of the language for a service.
    class ServiceCommands final : public core::EnumTable<LanguageProvider::Service, ServiceCommands> {
      public:
        static constexpr std::array<Entry, 6> kNames{{
            {"suggest", Value::Suggestions},
            {"hover", Value::Hover},
            {"signature", Value::Signature},
            {"codeActions", Value::Actions},
            {"format", Value::Formatting},
            {"diagnose", Value::Diagnostics},
        }};
    };

    // The most lines of the two documents together that compare as the person types, which more lines do on the task pool.
    static constexpr std::size_t kInlineCompare = 400;

    // The lines after a line that shows that the gutter reads to tell whether it starts a block that folds.
    static constexpr std::size_t kFoldLookahead = 64;

    static void describe(KindBuilder<CodeEditor>& builder);

    CodeEditor();

    // The commands `fold` and `unfold`, which take the number of a line from one, `foldAll` and `unfoldAll`, the commands of the services of the language, `suggest`, `hover`, `signature`, `codeActions`, `format` and `diagnose`, and `nextDiagnostic` and `previousDiagnostic`, which move the caret to the next decoration or diagnostic after it or before it, besides those of the text editor.
    void command(Context& context, std::string_view name, const core::Json& arguments) override;

    // Reads the language and the marks that a GUI gives the editor, and reads them back.
    void readCodeLanguage(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeCodeLanguage(std::string_view name) const;
    void readMarkers(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeMarkers(std::string_view name) const;
    void readDecorations(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeDecorations(std::string_view name) const;
    void readDiagnostics(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeDiagnostics(std::string_view name) const;

    // Asks for the suggestions at the caret with Control and the space bar, besides the keys of the text editor.
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    void readCompare(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeCompare(std::string_view name) const;

  protected:
    [[nodiscard]] text::Editing::Result type(Context& context, std::string_view typed) override;
    [[nodiscard]] text::Editing::Result runCommand(text::Editing::Command command, bool extend, const text::Editing::Surroundings& around) override;
    [[nodiscard]] text::Editing::Result followNative(Context& context, const text::Editing::Result& taken) override;
    void noteEdit(const text::ChangeSet& changes) override;
    void noteReplaced() override;
    void noteSelection() override;
    void prepareLines(Context& context) override;
    void colorLine(Context& context, const TextEditorView::Line& line, std::vector<text::ColorRun>& colors) override;
    [[nodiscard]] float getMarkWidth(Context& context) const override;
    [[nodiscard]] bool keepMarks(Context& context, const math::Rect2D& lane, math::Vec2 origin) override;
    void paintMarks(Painter& painter, Context& context) const override;
    [[nodiscard]] bool pressGutter(Context& context, std::size_t line, math::Vec2 point) override;
    [[nodiscard]] bool keepUnderlay(Context& context, math::Vec2 offset) override;
    void paintUnderlay(Painter& painter, Context& context) const override;
    [[nodiscard]] bool keepOverlay(Context& context, math::Vec2 offset) override;
    void paintOverlay(Painter& painter, Context& context) const override;
    [[nodiscard]] float getLaneWidth(Context& context, Lane lane, float room) const override;
    [[nodiscard]] bool keepLane(Context& context, Lane lane, const math::Rect2D& box, math::Vec2 origin, double scroll, float height) override;
    void paintLanes(Painter& painter, Context& context) const override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    [[nodiscard]] std::optional<std::size_t> findLaneLine(math::Vec2 point) const override;
    [[nodiscard]] bool isChoosing() const override {
        return services.isChoosing();
    }
    [[nodiscard]] text::Editing::Result choose(Context& context, Choice choice) override;
    void renderPopups(Context& context) override;
    [[nodiscard]] bool holdsPoint(math::Vec2 point) const override {
        return services.contains(point);
    }

  private:
    // How the rules of a token show: the color of the theme that paints it, or the color of the text, and whether it is quiet, a string, an escape or a comment, whose brackets match nothing.
    struct TokenLook {
        std::optional<Theme::Color> color;
        bool quiet = false;
    };

    // A mark as the gutter paints it, in the coordinates the node paints in.
    struct ShownMark {
        math::Rect2D box;
        Marker kind = Marker::Breakpoint;

        friend bool operator==(const ShownMark&, const ShownMark&) = default;
    };

    // The arrow of a line that folds, pointing down while its block shows and toward the line while it is folded.
    struct ShownArrow {
        math::Vec2 center;
        bool folded = false;

        friend bool operator==(const ShownArrow&, const ShownArrow&) = default;
    };

    // A block that hides its lines after the line that starts it, kept as the offsets of the end of that line and of the end of its last line, so it follows the edits around it.
    struct Fold {
        std::size_t from = 0;
        std::size_t to = 0;
    };

    // The underline of the columns of a diagnostic, as a run of points of a wave in the points that the overlay keeps.
    struct ShownWave {
        std::size_t first = 0;
        std::size_t count = 0;
        LanguageProvider::Severity severity = LanguageProvider::Severity::Error;

        friend bool operator==(const ShownWave&, const ShownWave&) = default;
    };

    // A run of characters of a line of the minimap, in the color of its token or of the text.
    struct MiniBlock {
        math::Rect2D box;
        std::optional<Theme::Color> color;

        friend bool operator==(const MiniBlock&, const MiniBlock&) = default;
    };

    // Where a line of the editor stands in the comparison: the line of the document compared that matches it, whether the comparison changed it, and the lines of the document compared that show in the gap above it and, after the last line, in the gap below it.
    struct LineMatch {
        std::optional<std::size_t> before;
        bool changed = false;
        std::size_t aboveFirst = 0;
        std::size_t aboveCount = 0;
        std::size_t belowFirst = 0;
        std::size_t belowCount = 0;
    };

    // A band behind a line that the comparison marks as added or as removed.
    struct ShownBand {
        math::Rect2D box;
        bool removed = false;

        friend bool operator==(const ShownBand&, const ShownBand&) = default;
    };

    // A line of the document compared as it shows, with the colors of its tokens.
    struct ShownBefore {
        std::string text;
        math::Vec2 at;
        std::vector<text::ColorRun> colors;
    };

    // What the comparison shows in one place, under the lines or in the lane before the gutter, in the coordinates the node paints in.
    struct ShownComparison {
        std::vector<ShownBand> bands;
        std::vector<ShownBefore> lines;
        std::size_t lineCount = 0;
        math::Rect2D clip;
    };

    // A message after a line, or the mark of the lines that a fold hides after its first line.
    struct ShownNote {
        std::string text;
        math::Rect2D box;
        LanguageProvider::Severity severity = LanguageProvider::Severity::Error;
        bool folded = false;

        friend bool operator==(const ShownNote&, const ShownNote&) = default;
    };

    [[nodiscard]] CodeTyping::Options getTypingOptions() const noexcept;

    // Highlights the document by the rules that the property `codeLanguage` names, or by the extension of the name of the document, and starts again from its first line.
    void startHighlighter();
    [[nodiscard]] std::shared_ptr<const text::HighlightRules> findRules();

    // Finds the bracket that matches the one after the caret, or before it, outside strings and comments.
    void findMatch();
    [[nodiscard]] std::optional<std::size_t> scanFor(std::size_t from, char bracket, char partner, bool forward);
    void loadLine(std::size_t line);
    [[nodiscard]] bool isQuiet(std::size_t offset) const noexcept;
    [[nodiscard]] std::optional<Theme::Color> findTokenColor(std::size_t offset) const noexcept;
    void colorTokens(Context& context, const text::RuleHighlighter& rules, std::size_t line, std::size_t begin, std::string_view lineText, std::vector<text::ColorRun>& colors);

    // Compares the text with the document compared, at once for a few lines and otherwise on the task pool, where one comparison runs at a time and the next one starts once it ended, so typing never waits for it. Until it answers, the hunks before it follow the edits.
    void compare();
    void startComparison(Context& context);
    [[nodiscard]] static std::vector<text::LineDiff::Hunk> findHunks(text::LineDiff& differ, const text::Document& document);

    // Leaves the gaps where the lines that only the document compared holds show, matches the lines that show with its lines, and keeps and paints what the comparison shows under the lines and in its lane.
    void takeHunks(std::vector<text::LineDiff::Hunk> found);
    void matchLines();
    [[nodiscard]] std::pair<std::size_t, std::size_t> findGapLines(std::size_t line) const;
    [[nodiscard]] bool keepCompared(Context& context, const math::Rect2D& lane, math::Vec2 origin);
    [[nodiscard]] bool keepComparedUnder(Context& context, math::Vec2 offset);
    [[nodiscard]] bool putBefore(Context& context, ShownComparison& shown, std::size_t& used, std::size_t line, math::Vec2 at);
    [[nodiscard]] bool finishShown(ShownComparison& shown, std::size_t used);
    void paintComparison(Painter& painter, Context& context, const ShownComparison& shown) const;
    void paintCompared(Painter& painter, Context& context) const;

    // Keeps and paints the minimap.
    [[nodiscard]] bool keepMinimap(Context& context, const math::Rect2D& side, double scroll, float height);
    void paintMinimap(Painter& painter, Context& context) const;

    // Folds the block that starts at a line, counted from zero, shows the lines that the folds over a line hide, and folds every block.
    void fold(Context& context, std::size_t line);
    void unfold(std::size_t line);
    void foldAll(Context& context);
    void addFold(std::size_t header, std::size_t last);

    // The line where the block that a line starts ends, reading at most `limit` lines past it, or nothing when it starts none: a region of the rules that opens on the line, or the lines after it that indent deeper.
    [[nodiscard]] std::optional<std::size_t> findFoldEnd(std::size_t line, std::size_t limit);
    [[nodiscard]] bool isFolded(std::size_t line) const;
    void findFoldable();
    [[nodiscard]] std::optional<std::size_t> findIndent(std::size_t line);

    // Hides the lines of the folds, and moves the carets that they hide to the end of the line that folds them.
    void applyFolds(Context* context);
    [[nodiscard]] float getFoldWidth(Context& context) const;
    [[nodiscard]] static bool isReached(const Fold& fold, const text::ChangeSet& changes) noexcept;

    // The color of a severity, for its underline or for its message.
    [[nodiscard]] static Theme::Color getSeverityColor(LanguageProvider::Severity severity, bool text) noexcept;

    // The name of the language that its provider answers: the name of the built-in rules that the property `codeLanguage` names, or the extension of the document.
    [[nodiscard]] std::string_view getLanguageName() const;

    [[nodiscard]] static core::Json writeList(const std::vector<LanguageProvider::Diagnostic>& list);

    // Joins the decorations of the app with the diagnostics of the provider, and the marks of the app with the marks of the lines that the diagnostics reach.
    void joinDiagnostics();

    // Moves the caret to the start of the next decoration or diagnostic after it, or before it, around the ends of the text.
    void goToDiagnostic(Context& context, bool backward);

    std::optional<core::Json> codeLanguage;
    std::shared_ptr<const text::HighlightRules> chosenRules;
    std::shared_ptr<const text::HighlightRules> namedRules;
    std::string namedLanguage;
    std::optional<text::RuleHighlighter> highlighter;
    std::vector<TokenLook> tokenLooks;
    std::vector<text::RangeSet::Range> lineTokens;
    std::vector<Mark> markers;
    std::vector<LanguageProvider::Diagnostic> decorations;

    // The services of the language, and the decorations and the marks that show, which join those of the app with the diagnostics.
    LanguageServices services;
    std::vector<LanguageProvider::Diagnostic> annotations;
    std::vector<Mark> shownMarkers;
    int indent = 4;
    bool pairs = true;
    bool brackets = true;
    bool folding = true;
    bool minimap = false;

    // Whether each laid out line folds or could, which the gutter finds again only once the lines, the folds, the highlighting or the indentation changed.
    enum class Foldable : std::uint8_t {
        None,
        Open,
        Folded,
    };
    std::vector<Foldable> foldable;
    std::uint64_t foldableRevision = 0;
    int foldableIndent = 0;
    bool foldableStale = true;

    // The folds, sorted by their first line, and the ranges of lines they hide.
    std::vector<Fold> folds;
    std::vector<TextEditorView::Hidden> hidden;
    std::string lineText;

    // The pair of brackets that match around the main caret, whether it must be found again, and the boxes that show it.
    std::optional<std::array<std::size_t, 2>> match;
    bool matchStale = true;
    std::size_t matchCaret = 0;
    bool matchSought = false;
    std::vector<math::Rect2D> matchBoxes;
    std::vector<math::Rect2D> shownMatch;

    // The line that the search for a bracket reads, with its tokens.
    std::size_t scanLine = 0;
    std::size_t scanStart = 0;
    std::string scanText;
    std::vector<text::RangeSet::Range> scanTokens;

    std::vector<ShownMark> shownMarks;
    std::size_t shownMarkCount = 0;
    std::vector<ShownArrow> shownArrows;
    std::size_t shownArrowCount = 0;
    math::Rect2D foldLane;

    // What the overlay shows, and what it shows in this frame, which replaces it only when it changed.
    std::vector<math::Vec2> wavePoints;
    std::vector<ShownWave> waves;
    std::vector<ShownNote> notes;
    std::vector<math::Vec2> nextPoints;
    std::vector<ShownWave> nextWaves;
    std::vector<ShownNote> nextNotes;
    std::size_t noteCount = 0;
    std::size_t nextNoteCount = 0;
    std::vector<math::Rect2D> columnBoxes;

    // The comparison: the document compared and its highlighting, the hunks that turn it into the text with the shift of the lines after each hunk, the gaps of the lines it holds alone, the matches of the lines that show, and what it shows under the lines and in its lane.
    std::optional<Comparison> comparison;
    text::Document compared;
    std::optional<text::RuleHighlighter> comparedHighlighter;
    std::shared_ptr<text::LineDiff> differ;
    std::vector<text::LineDiff::Hunk> hunks;

    // The document that the hunks lead to, nothing until the first comparison answered, whether the text changed since the comparison that runs or ran last started, and whether one runs.
    std::optional<text::Document> matched;
    bool compareStale = false;
    bool comparing = false;
    std::vector<std::ptrdiff_t> shifts;
    std::vector<TextEditorView::Gap> gaps;
    std::vector<LineMatch> lineMatches;
    ShownComparison comparedUnder;
    ShownComparison comparedLane;
    std::vector<ShownBand> nextBands;
    std::string beforeText;
    std::vector<text::ColorRun> beforeColors;
    text::Style beforeStyle;

    // The minimap: its blocks, the box of the lines that show, where it lies in the coordinates the node paints in, its first line and the height of each of its rows, and whether its blocks must be found again.
    std::vector<MiniBlock> miniBlocks;
    std::vector<MiniBlock> nextBlocks;
    math::Rect2D miniShown;
    math::Rect2D miniArea;
    std::size_t miniFirst = 0;
    float miniRow = 0.0F;
    bool miniStale = true;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::CodeEditor::Marker> : EnumTable<haylen::ui::CodeEditor::Marker> {
    static constexpr std::array<Entry, 5> kNames{{
        {"breakpoint", Value::Breakpoint},
        {"bookmark", Value::Bookmark},
        {"error", Value::Error},
        {"warning", Value::Warning},
        {"information", Value::Information},
    }};
};

template <> struct EnumNames<haylen::ui::CodeEditor::CompareView> : EnumTable<haylen::ui::CodeEditor::CompareView> {
    static constexpr std::array<Entry, 2> kNames{{
        {"inline", Value::Inline},
        {"sideBySide", Value::SideBySide},
    }};
};

} // namespace haylen::core
