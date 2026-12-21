#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/text/HighlightRules.hpp"
#include "haylen/text/RangeSet.hpp"
#include "haylen/text/RuleHighlighter.hpp"
#include "ui/components/inputs/TextEditor.hpp"
#include "ui/editing/CodeTyping.hpp"

namespace haylen::ui {

// An editor of code over the text editor: it colors the tokens of a language in the colors of the theme, keeps the indentation as the person types, closes brackets and quotes, marks the bracket that matches the one at the caret and shows the marks of the lines, such as breakpoints and diagnostics, in a lane of its gutter.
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

    static void describe(KindBuilder<CodeEditor>& builder);

    CodeEditor();

    // Reads the language and the marks that a GUI gives the editor, and reads them back.
    void readLanguage(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeLanguage(std::string_view name) const;
    void readMarkers(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeMarkers(std::string_view name) const;

  protected:
    [[nodiscard]] TextEditing::Result type(Context& context, std::string_view typed) override;
    [[nodiscard]] TextEditing::Result runCommand(TextEditing::Command command, bool extend, const TextEditing::Surroundings& around) override;
    [[nodiscard]] TextEditing::Result followNative(Context& context, const TextEditing::Result& taken) override;
    void noteEdit(const text::ChangeSet& changes) override;
    void noteReplaced() override;
    void prepareLines(Context& context) override;
    void colorLine(Context& context, const TextEditorView::Line& line, std::vector<text::ColorRun>& colors) override;
    [[nodiscard]] float getMarkWidth(Context& context) const override;
    [[nodiscard]] bool keepMarks(Context& context, const math::Rect2D& lane, math::Vec2 origin) override;
    void paintMarks(Painter& painter, Context& context) const override;
    [[nodiscard]] bool pressGutter(Context& context, std::size_t line) override;
    [[nodiscard]] bool keepUnderlay(Context& context, math::Vec2 offset) override;
    void paintUnderlay(Painter& painter, Context& context) const override;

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
    };

    [[nodiscard]] CodeTyping::Options getTypingOptions() const noexcept;

    // Highlights the document by the rules that the property `language` names, or by the extension of the name of the document, and starts again from its first line.
    void startHighlighter();
    [[nodiscard]] std::shared_ptr<const text::HighlightRules> findRules();

    // Finds the bracket that matches the one after the caret, or before it, outside strings and comments.
    void findMatch();
    [[nodiscard]] std::optional<std::size_t> scanFor(std::size_t from, char bracket, char partner, bool forward);
    void loadLine(std::size_t line);
    [[nodiscard]] bool isQuiet(std::size_t offset) const noexcept;

    std::optional<core::Json> language;
    std::shared_ptr<const text::HighlightRules> chosenRules;
    std::shared_ptr<const text::HighlightRules> namedRules;
    std::string namedLanguage;
    std::optional<text::RuleHighlighter> highlighter;
    std::vector<TokenLook> tokenLooks;
    std::vector<text::RangeSet::Range> lineTokens;
    std::vector<Mark> markers;
    int indent = 4;
    bool pairs = true;
    bool brackets = true;

    // The pair of brackets that match around the main caret, whether it must be found again, and the boxes that show it.
    std::optional<std::array<std::size_t, 2>> match;
    bool matchStale = true;
    std::size_t matchCaret = 0;
    std::vector<math::Rect2D> matchBoxes;
    std::vector<math::Rect2D> shownMatch;

    // The line that the search for a bracket reads, with its tokens.
    std::size_t scanLine = 0;
    std::size_t scanStart = 0;
    std::string scanText;
    std::vector<text::RangeSet::Range> scanTokens;

    std::vector<ShownMark> shownMarks;
    std::size_t shownMarkCount = 0;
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

} // namespace haylen::core
