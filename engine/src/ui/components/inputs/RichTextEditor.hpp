#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RangeSet.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/Style.hpp"
#include "ui/components/inputs/TextEditor.hpp"

namespace haylen::ui {

// An editor of rich text over the text editor: the text of its document stays plain, the styles of its spans, bold, italic, underlined, struck, a color, a font, a size and a link, live beside the text in a range set that follows every edit, and each line may be an item of a bulleted or a numbered list. Commands of a toolbar style the selection, or the text typed next at a caret, every change of format takes a step of undo, and the property `markup` reads and writes the text with its styles as rich text markup.
class RichTextEditor final : public TextEditor {
  public:
    // How a line shows as an item of a list: no list, a bullet, or a number that counts the items of its run of numbered lines from one.
    enum class ListKind : std::uint8_t {
        None,
        Bullet,
        Numbered,
    };

    // How a span of text looks, where the color is written as `#AARRGGBB`, an empty font is the font of the editor, no size is the size of its font and an empty link links nothing.
    struct SpanStyle {
        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strike = false;
        std::string color;
        std::string font;
        std::optional<float> size;
        std::string link;

        friend bool operator==(const SpanStyle&, const SpanStyle&) = default;
    };

    // The format at the caret, or at the start of the main range, changed, which a toolbar shows: the styles that typed text takes there and the list of its line.
    struct Formatted {
        static constexpr std::string_view kName = "format";

        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strike = false;
        std::string color;
        std::string font;
        float size = 0.0F;
        std::string link;
        std::string list;

        static void describe(core::TypeBuilder<Formatted>& type) {
            type.name("RichTextEditorFormatted").category(core::TypeDescriptor::Category::Event).field<&Formatted::bold>("bold").field<&Formatted::italic>("italic").field<&Formatted::underline>("underline").field<&Formatted::strike>("strike").field<&Formatted::color>("color").field<&Formatted::font>("font").field<&Formatted::size>("size").field<&Formatted::link>("link").field<&Formatted::list>("list");
        }
    };

    static void describe(KindBuilder<RichTextEditor>& builder);

    RichTextEditor();

    // The commands `bold`, `italic`, `underline` and `strike`, which turn a style on over the selection, or off where all of it has the style, `color`, `font`, `size` and `link`, which take a table with the value or nothing to take the style away, `list`, which takes a table with `kind`, `bullet` or `numbered`, and turns the lines of the selection into items of that list, or back into plain lines where all of them are, and `clearFormat`, which takes every style of the spans of the selection away, besides those of the text editor. A style that a command sets on a caret styles the text typed there next.
    void command(Context& context, std::string_view name, const core::Json& arguments) override;

    // Reads the markup that a GUI gives the editor, which replaces its text and styles with a new history, and writes its text and styles as markup.
    void readMarkup(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeMarkup(std::string_view name) const;

  protected:
    [[nodiscard]] bool keepsLines() const noexcept override {
        return false;
    }
    [[nodiscard]] std::shared_ptr<const text::Layout> shapeLine(Context& context, std::size_t line, std::string_view text, const text::Style& lineStyle) override;
    void noteEdit(const text::ChangeSet& changes) override;
    void noteReplaced() override;
    void noteSelection() override;
    void prepareLines(Context& context) override;
    [[nodiscard]] bool keepLineLooks(Context& context) override;
    [[nodiscard]] bool paintLine(Painter& painter, Context& context, std::size_t shown, math::Vec2 at) const override;

  private:
    // The styles of the spans and the lists of the lines at a revision of the history.
    // The bytes that the map of the snapshots takes for one besides its spans and its lists.
    static constexpr std::size_t kSnapshotRoom = 128;

    struct Snapshot {
        std::vector<text::RangeSet::Range> spans;
        std::vector<ListKind> lists;
    };

    // The formatting of one document: the styles that the spans use, where the first one is plain text, the spans of styled text over the bytes of the document, which never overlap or touch a span of the same style, the list of each line, the document they fit, the formatting of every revision that undo and redo reach and the revision the formatting shows.
    struct Formatting {
        std::vector<SpanStyle> table{SpanStyle{}};
        text::RangeSet spans;
        std::vector<ListKind> lists{ListKind::None};
        text::Document shown;
        std::map<std::uint64_t, Snapshot> snapshots;
        std::uint64_t revision = 0;
    };

    // The text and the formatting that markup holds.
    struct Imported {
        std::string text;
        std::vector<SpanStyle> table{SpanStyle{}};
        std::vector<text::RangeSet::Range> spans;
        std::vector<ListKind> lists;
    };

    // The rich text of a line, which lines of the same markup share, its layout at the width it was laid out at, and the frame that last shaped it.
    struct ShapedLine {
        std::shared_ptr<text::RichText> text;
        std::shared_ptr<const text::Layout> layout{};
        float width = 0.0F;
        std::uint64_t frame = 0;
    };

    // The number of the last numbered line that the markup of the lines counted, while the lists stay as they were.
    struct Numbering {
        std::size_t line = 0;
        std::size_t number = 0;
        std::uint64_t stamp = 0;
        bool counted = false;
    };

    // A command that turns a style of the spans on or off.
    struct Toggle {
        std::string_view name;
        bool SpanStyle::* flag = nullptr;
    };

    static constexpr std::array<Toggle, 4> kToggles{{{"bold", &SpanStyle::bold}, {"italic", &SpanStyle::italic}, {"underline", &SpanStyle::underline}, {"strike", &SpanStyle::strike}}};

    // The largest size that a span takes.
    static constexpr float kMaxSize = 1000.0F;

    static constexpr std::string_view kBulletOpen = "[ul]";
    static constexpr std::string_view kBulletClose = "[/ul]";
    static constexpr std::string_view kNumberedOpen = "[ol]";
    static constexpr std::string_view kNumberedClose = "[/ol]";

    [[nodiscard]] static Imported importMarkup(const PropertyReader& reader, std::string_view name, std::string_view markup);
    [[nodiscard]] static SpanStyle importStyle(const PropertyReader& reader, std::string_view name, const text::RichTextDocument& document, const text::RichTextDocument::Style& importedStyle);
    [[nodiscard]] static std::uint32_t intern(std::vector<SpanStyle>& table, const SpanStyle& spanStyle);

    // Writes a line as markup, its text with the tags of its spans from the byte it starts at inside the tags of its list, with the number of a numbered line, and the text with its brackets escaped.
    void writeLine(std::size_t line, std::string_view text, std::string& out);
    static void writeListOpen(ListKind kind, std::size_t number, std::string& out);
    void writeSpans(std::size_t begin, std::string_view text, std::vector<text::RangeSet::Range>& ranges, std::string& out) const;
    static void writeOpen(const SpanStyle& spanStyle, std::string& out);
    static void writeClose(const SpanStyle& spanStyle, std::string& out);
    static void writeEscaped(std::string_view text, std::string& out);
    [[nodiscard]] std::size_t findNumber(std::size_t line);
    [[nodiscard]] static std::string_view getArgumentHint(std::string_view name);

    // Keeps the options that the lines lay out with, and forgets the shaped lines when the options changed.
    void prepareOptions(Context& context, const text::Style& lineStyle);

    // The style of the span over a byte, plain where no span holds it, and the style that text typed at a position takes: the one that a command set at the caret, or the one of the character before it, or after it at the start of a line, without the link that ends there.
    [[nodiscard]] std::uint32_t findStyle(std::size_t byte);
    [[nodiscard]] std::uint32_t findTypingStyle(std::size_t position);

    // Gives every byte from `from` to `to` the style that the change makes of its own, and keeps the spans apart.
    template <typename Change> void restyle(std::size_t from, std::size_t to, Change change);

    // Tells whether every character of the range has a style that the test accepts, and whether the selection has it, or the text typed next at a caret.
    template <typename Test> [[nodiscard]] bool isEverywhere(std::size_t from, std::size_t to, Test test);
    template <typename Test> [[nodiscard]] bool isSelectionStyled(Test test);

    // Styles the selection, or the text typed next at the caret, through a change of its style, and turns the lines of the selection into items of a list or back.
    template <typename Change> void format(Context& context, Change change);
    void formatLists(Context& context, ListKind kind);

    // Records a change of format as a step of undo and takes it as an edit of the editor.
    void commitFormat(Context& context);

    // Keeps the formatting of the revision that the history is at, takes back the formatting of a revision that undo or redo reached, and forgets the formatting of revisions that neither reaches.
    void record();
    void dropSnapshots();
    void restore(const Snapshot& snapshot);

    [[nodiscard]] const text::History& getHistory() const noexcept;

    Formatting formatting;
    std::string formattingName;
    std::map<std::string, Formatting, std::less<>> keptFormatting;

    // The style that a command set at the caret for the text typed there next, and the caret it waits at.
    std::optional<std::uint32_t> typingStyle;
    std::size_t typingAt = 0;

    // The options that the lines lay out with and the context they resolve fonts through, the shaped lines by their markup, the rich text of each line that shows as the editor keeps it, the markup of a line being written and the ranges found, in storage that every frame reuses.
    text::RichTextOptions shapedOptions;
    const Context* shapedContext = nullptr;
    std::map<std::string, ShapedLine, std::less<>> shapedLines;
    std::vector<std::shared_ptr<text::RichText>> shownTexts;
    std::size_t shownCount = 0;
    std::string lineMarkup;
    std::vector<text::RangeSet::Range> found;
    std::vector<text::RangeSet::Range> pieces;
    std::vector<std::uint32_t> typedStyles;
    Numbering numbering;

    // A count that grows with every change of the lists, which the numbers of the lines follow, and the format at the caret that the app last heard.
    std::uint64_t listsStamp = 0;
    SpanStyle reportedStyle;
    ListKind reportedList = ListKind::None;
    bool reported = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::RichTextEditor::ListKind> : EnumTable<haylen::ui::RichTextEditor::ListKind> {
    static constexpr std::array<Entry, 3> kNames{{
        {"none", Value::None},
        {"bullet", Value::Bullet},
        {"numbered", Value::Numbered},
    }};
};

} // namespace haylen::core
