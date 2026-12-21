#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/editing/EditableText.hpp"
#include "ui/editing/TextEditing.hpp"
#include "ui/editing/TextEditorView.hpp"

namespace haylen::ui {

class TextSession;

// An editor of long documents: only the lines that show are laid out, the person edits with several carets at once, the lines wrap at the width of the editor or run past it, an optional gutter numbers them, and the editor keeps the text, the carets, the history and the scroll of every document it showed, so a document that shows again comes back as it was. The document is the source of its text, which the `change` event reports without the text, and the property `value` reads it whole.
class TextEditor final : public Component {
  public:
    // The person changed the text, and whether the text is the one that the command `markSaved` last marked.
    struct Changed {
        static constexpr std::string_view kName = "change";

        bool saved = false;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("TextEditorChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::saved>("saved");
        }
    };

    static void describe(KindBuilder<TextEditor>& builder);

    // Reads the document and the text that a GUI gives the editor, and reads the text back whole.
    void readDocument(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeDocument(std::string_view name) const;
    void readValue(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeValue(std::string_view name) const;

    // The commands `undo`, `redo`, `selectAll`, `markSaved`, `addCaretAbove`, `addCaretBelow` and `goToLine`, which takes the number of a line from one.
    void command(Context& context, std::string_view name, const core::Json& arguments) override;

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // An input that the editor heard since it last drew, which it applies in order as it draws: a command of the keys, a character that a key typed, a caret that a key adds above or below the carets, and the escape key, which leaves one caret or ends the editing.
    struct Step {
        enum class Kind : std::uint8_t {
            Command,
            Character,
            AddCaret,
            Collapse,
        };

        Kind kind = Kind::Command;
        TextEditing::Command command = TextEditing::Command::MoveLeft;
        bool extend = false;
        bool down = false;
        char32_t character = 0;
    };

    // The state of a document that the editor stopped showing, with the scroll it showed from.
    struct Kept {
        TextEditing::State state;
        double scroll = 0.0;
    };

    // A line of text or a number of the gutter as the editor paints it, in the coordinates its node paints in.
    struct ShownLine {
        std::string text;
        math::Vec2 at;
    };

    struct ShownNumber {
        std::string text;
        math::Rect2D box;
    };

    // What the editor shows: its surface, the area that fades its lines while they continue past it, the gutter with the numbers of the lines, the box that clips the lines beside it, the lines, the boxes of the selections, the carets that show and the underlines of what an input method composes.
    struct Look {
        Theme::Surface surface = Theme::Surface::Field;
        bool focused = false;
        math::Rect2D bounds;
        math::Rect2D inner;
        math::Rect2D gutter;
        math::Rect2D text;
        std::optional<graphics2d::Renderer2D::Fade> fade;
        Theme::Font font = Theme::Font::Body;
        text::Style style;
        std::vector<ShownLine> lines;
        std::size_t lineCount = 0;
        std::vector<ShownNumber> numbers;
        std::size_t numberCount = 0;
        std::vector<math::Rect2D> selection;
        std::vector<math::Rect2D> carets;
        std::vector<math::Rect2D> composition;
        float compositionWidth = 0.0F;
        bool barShown = false;
        Scrollbar::Look bar;
    };

    // Where the parts of the editor lie inside its bounds: the frame of its surface and the area of its scroll bar, the inner box that leaves the lane of the bar, the gutter, the box of the lines beside it and the area its lines lay out in.
    struct Geometry {
        math::Insets frame;
        math::Rect2D barArea;
        math::Rect2D inner;
        math::Rect2D gutter;
        math::Rect2D text;
        math::Rect2D area;
    };

    [[nodiscard]] Geometry place(Context& context, const math::Rect2D& bounds, Theme::Surface surface, bool barShown) const;
    [[nodiscard]] float getGutterWidth(Context& context) const;

    void begin(Context& context, ItemStack::Id id, const math::Rect2D& bounds, bool pressed);
    void end(Context& context);
    void note(Context& context, TextEditing::Result result);

    // Brings the view up to the document after the edits that it did not see, at the scroll of the editor.
    void refresh(Context& context);

    void press(Context& context, const math::Rect2D& bounds, const std::optional<EditableText::EditingPress>& pressed, std::optional<math::Vec2> menuPoint);
    void applySteps(Context& context);

    // Adds a caret on the line above the first caret or below the last one.
    [[nodiscard]] TextEditing::Result addCaret(bool down);

    // Moves the scroll so the main caret shows inside the area, across and along.
    void followCaret(Context& context);

    // Keeps what the editor shows in the look, and returns which of its parts changed.
    [[nodiscard]] bool keepLines(Context& context, const Geometry& geometry, math::Vec2 offset);
    [[nodiscard]] bool keepSelection(Context& context, math::Vec2 offset);
    [[nodiscard]] bool keepCarets(Context& context, math::Vec2 offset);
    [[nodiscard]] bool keepComposition(Context& context, const TextSession& session, math::Vec2 offset);

    // The positions of the document as the view counts them, in code points, and back, and the position under a point in UI coordinates.
    [[nodiscard]] std::size_t toView(std::size_t offset) const;
    [[nodiscard]] std::size_t toDocument(std::size_t position) const;
    [[nodiscard]] std::size_t hitTest(math::Vec2 point) const;
    [[nodiscard]] math::Vec2 getOrigin() const noexcept;

    void recordSelection(Context& context);
    void recordCaret(Context& context);

    [[nodiscard]] static bool isEditingCommand(TextEditing::Command command) noexcept;

    std::string documentName;
    std::map<std::string, Kept, std::less<>> documents;
    bool wrap = true;
    bool lineNumbers = false;
    bool readOnly = false;
    Theme::Font font = Theme::Font::Body;
    int rows = 10;
    bool penScrolls = true;
    EditableText::Scrolling scrolling;

    TextEditing editing{TextEditing::Options{.multiline = true}};
    TextEditorView view;
    std::optional<text::ChangeSet> unseen;
    bool viewStale = false;
    Look look;
    std::vector<Step> steps;

    // What the editor ran with in the frame it last drew, which the keys it hears before the next frame read.
    ItemStack::Id item = 0;
    TextEditing::Keys keys = TextEditing::Keys::Standard;
    bool editingNow = false;
    bool nativeInput = false;
    double now = 0.0;
    double blinkStart = 0.0;
    double wordPress = -1.0;
    bool changedThisFrame = false;
    bool textChanged = false;
    bool following = false;
    bool overflowed = false;

    // Where the lines lie in this frame in UI coordinates, and how far they scroll across and along.
    math::Rect2D area;
    text::Style style;
    double scrollX = 0.0;
    double scrollY = 0.0;
};

} // namespace haylen::ui
