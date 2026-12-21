#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/Theme.hpp"
#include "ui/ClampedScroll.hpp"
#include "ui/editing/TextFieldLayout.hpp"
#include "ui/editing/TextHandles.hpp"

struct ImGuiInputTextState;

namespace haylen::ui {

class Context;
class Painter;
class TextSession;

// Runs a themed text editor of one line, or of many lines that wrap at its width, over Dear ImGui text input, and paints it with its own surface. ImGui keeps the text, the undo history and the keys that edit it, while the editor works out the text shaped and ordered for display, its selection and its caret, and places the caret by the shaped text when the pointer or the arrow keys move it. What the editor shows lands in a look that its node keeps and paints: the field and its text into the paint of the node, the selection and the caret into their layers and the scroll bar into its highlight, so a caret that blinks records only its layer. The focused editor edits through the text session of the backend, so the native field of the platform types into it.
class TextEditor final {
  public:
    // The scroll of the lines of an editor of many lines, and its scroll bar, which shows while its text is taller than its area when the app asks for it.
    struct Scrolling {
        ClampedScroll lines;
        Scrollbar bar;
        bool barWanted = false;
        std::optional<ScrollPhysics> physics;
    };

    struct Options {
        std::string_view placeholder{};
        platform::TextInput::Options input;
        bool focus = false;
        float reserveStart = 0.0F;
        float reserveEnd = 0.0F;

        // The padding of the style of the node, which keeps the text inside the field while the surface, the presses and the focus ring take its whole box.
        math::Insets padding{};

        // Centers the text of an editor of one line while it fits the area, such as the value of a number field between its buttons.
        bool centered = false;

        // Shows the text as one that the field does not take, such as a color that does not parse, with the border and the text in the colors of danger.
        bool invalid = false;

        // The scroll of an editor of many lines, which every editor of many lines has.
        Scrolling* scrolling = nullptr;
    };

    // What an editor shows, in the coordinates its node paints in: the surface, the area that clips the text and fades it while lines continue past it, the text or the placeholder at its origin, the underlines of the text that an input method composes, the boxes of the selection and the caret while it shows. The offset moves those coordinates to the UI coordinates the editor ran in, where its scroll bar lies.
    struct Look {
        Theme::Surface surface = Theme::Surface::Field;
        bool focused = false;
        bool invalid = false;
        math::Rect bounds;
        math::Rect inner;
        std::optional<graphics2d::Renderer2D::Fade> fade;
        text::Style style;
        std::string text;
        bool placeholder = false;
        math::Vec2 origin;
        std::vector<math::Rect> composition;
        float compositionWidth = 0.0F;
        bool barShown = false;
        Scrollbar::Look bar;
        std::vector<math::Rect> selection;
        std::optional<math::Rect> caret;
        math::Vec2 offset;
    };

    // What the person did to the editor in a frame, and which parts of its look changed: the field, which its node paints again, the scroll bar, which its highlight paints, and the selection and the caret, whose layers it records again. A cancel is the escape key, the cancel of a gamepad or the cancel of the native field of the platform, which ends the editing.
    struct Result {
        bool changed = false;
        bool submitted = false;
        bool cancelled = false;
        bool fieldChanged = false;
        bool barChanged = false;
        bool selectionChanged = false;
        bool caretChanged = false;
        // The item of the field, which its focus target and the element of a screen reader take.
        ImGuiID item = 0;
    };

    // Runs the editor in bounds in UI coordinates and keeps what it shows in the look, moved by the offset from the coordinates the node paints in to UI coordinates.
    static Result update(Context& context, const math::Rect& bounds, math::Vec2 offset, std::string& value, const Options& options, Look& look);

    // Paints the field of an editor with its text inside the clip and the fade of its area, with the selection layer of its node under the text and the caret layer over it.
    static void paint(Painter& painter, Context& context, const Look& look);

    // Paints the field of an editor that no node keeps, such as one inside a popup, with its selection and its caret in the same list.
    static void paintAlone(Painter& painter, Context& context, const Look& look);
    static void paintSelection(Painter& painter, Context& context, const Look& look);
    static void paintCaret(Painter& painter, Context& context, const Look& look);

    // Paints the scroll bar of an editor of many lines while it shows.
    static void paintBar(Painter& painter, Context& context, const Look& look);

    // Returns the distance from the top of an editor of the size to the baseline of its first line, which follows the font and not the text, so the baseline stays while the person types.
    [[nodiscard]] static float getBaseline(Context& context, math::Vec2 size, const Options& options);

    // Writes the text a password shows, one bullet per character, into `bullets` and returns it.
    [[nodiscard]] static std::string_view writeBullets(std::string_view value, std::string& bullets);
    [[nodiscard]] static TextFieldLayout layOut(Context& context, std::string_view shown, const text::Style& style);

  private:
    // The caret and the anchor of the selection are where they stood before this frame, in bytes, or -1 when the field was not focused.
    struct Editing {
        TextSession* session = nullptr;
        Context* context = nullptr;
        text::Style style;
        math::Rect bounds;
        math::Rect area;
        math::Vec2 scroll{};
        bool rightToLeft = false;
        bool password = false;
        bool multiline = false;
        bool centered = false;
        int cursor = -1;
        int anchor = -1;

        // Where a finger tapped the field that the tap began to edit, which places the caret once the field edits, or held it long, which selects the word there and opens the edit menu.
        std::optional<math::Vec2> tap{};
        bool tapWord = false;

        // Where a right click opens the edit menu of the field, which keeps a selection it lands inside and places the caret elsewhere, or places the caret where the click starts the editing.
        std::optional<math::Vec2> menuPoint{};
        bool menuStartsEditing = false;

        // Where a finger drags a handle of the field, which moves the end of the selection or the caret that the handle holds.
        std::optional<TextHandles::Target> handle{};
    };

    // A press that asks the field to edit: where a mouse went down, a finger tapped or a finger held still long enough to select the word there.
    struct EditingPress {
        math::Vec2 position;
        bool word = false;
        double startTime = 0.0;
    };

    // Where the text of a frame lies and how it reads, in UI coordinates: its origin, and the edge where the placeholder of an empty field starts reading.
    struct Placed {
        math::Vec2 origin;
        std::optional<float> placeholderEdge{};
    };

    // Where the parts of a field lie inside its bounds: the frame of its surface and the area of its scroll bar inside it, the box of the ImGui field, which leaves the lane of the bar, the area its text lays out in, and the padding and the font size of the ImGui field.
    struct Geometry {
        math::Insets frame;
        math::Rect barArea;
        math::Rect inner;
        math::Rect area;
        float paddingX = 0.0F;
        float paddingY = 0.0F;
        float fontSize = 0.0F;
    };

    // What the ImGui field did in the frame.
    struct Input {
        bool edited = false;
        bool submitted = false;
        bool cancelled = false;
    };

    // The caret keeps this far from the edges of the field while the text scrolls under it.
    static constexpr float kCaretMargin = 2.0F;
    static constexpr std::string_view kBullet = "\xE2\x80\xA2";

    [[nodiscard]] static Geometry place(Context& context, const math::Rect& bounds, Theme::Surface surface, const Options& options, bool multiline, bool barShown);
    static void paintField(Painter& painter, Context& context, const Look& look, bool alone);
    [[nodiscard]] static text::Style getTextStyle(Context& context, const Geometry& geometry, bool multiline);
    [[nodiscard]] static Input edit(Context& context, std::string& value, const Options& options, const Geometry& geometry, Editing& editing, ImGuiID id, bool focused);

    // Where the press of the field asks it to edit: a mouse where it went down, a finger where it tapped or where it held still long enough, or nothing.
    [[nodiscard]] static std::optional<EditingPress> findEditingPress(const Context& context, ImGuiID id);

    // Returns the scroll of the text in this frame, from the wheel, a finger, the caret of a focused field and the scroll bar.
    [[nodiscard]] static math::Vec2 scrollText(const Editing& editing, const Options& options, const Geometry& geometry, const TextFieldLayout* field, std::optional<std::size_t> caret, ImGuiID id, float overflow, bool barShown);

    // Keeps the text or the placeholder that the field shows in the look and returns where it lies, and whether the look changed.
    [[nodiscard]] static Placed placeValue(const Editing& editing, std::string_view shown, std::string_view placeholder, math::Vec2 origin, math::Vec2 offset, Look& look, bool& changed);
    [[nodiscard]] static bool keepSelection(Context& context, std::string_view value, const ImGuiInputTextState* state, const TextFieldLayout* field, math::Vec2 origin, Look& look);
    [[nodiscard]] static bool keepCaret(const Editing& editing, const ImGuiInputTextState* state, const TextFieldLayout* field, std::optional<std::size_t> position, const Placed& placed, math::Vec2 offset, Look& look);
    static void placeHandles(const Editing& editing, const ImGuiInputTextState* state, std::string_view value, const TextFieldLayout* field, const Placed& placed, const Geometry& geometry, ImGuiID id, const Look& look);
    [[nodiscard]] static bool isSameFade(const std::optional<graphics2d::Renderer2D::Fade>& first, const std::optional<graphics2d::Renderer2D::Fade>& second) noexcept;

    static int callback(ImGuiInputTextCallbackData* data);
    static void placeCaret(ImGuiInputTextCallbackData& data, const Editing& editing);

    // Returns the top-left of the text block in the area, in its middle while a centered line fits it and otherwise aligned where its direction starts, and moved by the scroll.
    [[nodiscard]] static math::Vec2 getOrigin(const text::Layout& laid, const math::Rect& area, math::Vec2 scroll, bool rightToLeft, bool multiline, bool centered);

    // Returns the top of a text block of the height in the area before it scrolls: the top of the area for many lines, and the middle of it for one line.
    [[nodiscard]] static float getTop(float height, const math::Rect& area, bool multiline) noexcept;
    [[nodiscard]] static bool isCentered(math::Vec2 size, const math::Rect& area, bool multiline, bool centered) noexcept;

    // Returns the code point that a byte offset of the text stands at.
    [[nodiscard]] static std::size_t toPosition(std::string_view text, int bytes);

    // Moves the scroll so the caret stays inside the area, without leaving room at an end the text does not fill.
    static void follow(math::Vec2& scroll, const TextFieldLayout& field, const math::Rect& caret, const math::Rect& area, float cover, bool rightToLeft, bool multiline);

    // Keeps the underlines of the text the input method composes in the focused field, in the coordinates of the look, and returns whether they changed.
    [[nodiscard]] static bool keepComposition(Context& context, const TextSession& session, ImGuiID id, const TextFieldLayout* field, math::Vec2 origin, Look& look);

    // Returns what the edit menu of a field points at in UI coordinates: the boxes of its selection together, or its caret without a selection.
    [[nodiscard]] static math::Rect getMenuTarget(const Look& look, const math::Rect& caret);

    // Shortens a value to its most characters and tells whether it was longer.
    static bool limit(std::string& value, int maxLength);
};

} // namespace haylen::ui
