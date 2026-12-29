#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "ui/IconColor.hpp"

namespace haylen::ui {

class Context;
class GuiLayer;
class PointerRegion;

class Painter;

// The one implementation of every control the components draw, so each kind looks the same wherever it appears. The items of a control take the pointer, the keyboard and the focus in UI coordinates while the kind draws, and its paint records into the draw list of a painter in the coordinates its node paints in. A part whose look follows the pointer and the presses, such as the fill of a button, paints in the highlight of the node, so a hover records no text.
class Widgets final {
  public:
    enum class ButtonVariant : std::uint8_t {
        Default,
        Primary,
        Destructive,
        Toolbar,
        Icon,
        Link,
    };

    enum class IconPlacement : std::uint8_t {
        Start,
        Top,
    };

    enum class Tone : std::uint8_t {
        Neutral,
        Accent,
        Success,
        Warning,
        Danger,
        Information,
    };

    // What the person does to a part of a node this frame: the pointer over it and a press that holds it, whether the press clicked it and how many quick clicks in one place that click ends, which is 0 without a click, with the id and the bounds of the part.
    struct Interaction {
        InteractionState state{};
        bool clicked = false;
        int clicks = 0;
        ItemStack::Id id = 0;
        math::Rect2D bounds{};

        [[nodiscard]] bool isHovered() const noexcept {
            return state.has(InteractionState::State::Hovered);
        }
        [[nodiscard]] bool isPressed() const noexcept {
            return state.has(InteractionState::State::Pressed);
        }
    };

    // How a button arranges its icon and label: the icon before the label or above it, and the content together at the start, the middle or the end of the button.
    struct ButtonContent {
        IconPlacement iconPlacement = IconPlacement::Start;
        Alignment justify = Alignment::Center;
    };

    struct ToneColors {
        Theme::Color fill;
        Theme::Color ink;
        Theme::Color background;
        Theme::Color text;
    };

    // The largest magnitude of the ends of a slider, which keeps its span a finite number.
    static constexpr double kSliderLimit = 1e15;

    [[nodiscard]] static ToneColors getToneColors(Tone tone) noexcept;

    // Adds a part of the node being drawn that the pointer presses, and registers it as a focus target unless `navigable` keeps it out of navigation. The part reads the pointer from the state of its node, where the GUI layer hands the node the pointer that hovers it and the press that goes down on it: the pointer hovers the part while it lies over it, a press holds it while it is down, and a press that ends over the part as a tap clicks it, while accept presses and holds it through the focus. A press gives the part the focus when it takes the focus. Its state folds into the highlight of the node, which gets the focus ring around the part while it has the visible focus. The radius is the corner radius of the control. Parts outside the visible clip report nothing.
    [[nodiscard]] static Interaction interact(Context& context, const math::Rect2D& bounds, float radius, std::string_view label = "##item", bool navigable = true);

    // Shows a region that is no node to the GUI layer for the frame, in the pane being drawn, such as a button of a message, and reads what the pointer did to it the way `interact` reads a part, which settles the state of the region for the next frame. The region keeps the gestures its owner gave it.
    [[nodiscard]] static Interaction interactRegion(Context& context, GuiLayer& layer, const std::shared_ptr<PointerRegion>& region, const math::Rect2D& area, ItemStack::Id id);

    // Adds a part that the pointer drags, such as the handle of a splitter or the title bar of a window, which claims the pointer of a press at once, so the press holds it wherever the pointer moves and nothing around it scrolls, and otherwise works as `interact`.
    [[nodiscard]] static Interaction drag(Context& context, const math::Rect2D& bounds, float radius, std::string_view label, bool navigable = true);

    // Whether any part of the bounds shows inside the clip of the pane being drawn, where the transforms of the nodes around them move and scale them, so long collections skip drawing what is scrolled out of view.
    [[nodiscard]] static bool isVisible(const Context& context, const math::Rect2D& bounds);

    // Hands the node being drawn the focus ring of its `focusRing` part, the offset of its outline outside the bounds, while the item has the visible focus, with corners concentric to the corners of the control.
    static void showFocusRing(Context& context, const math::Rect2D& bounds, ItemStack::Id id, float radius);

    // Paints a focus ring of the outline of the `focusRing` part of the node around the ring rectangle, with corners that round by the radius of its control, the offset and the width of the outline, and a ring that the clip of its window cuts in the clip of its own, so an item at the edge of a scrolled area still shows it whole.
    static void paintFocusRing(Painter& painter, Context& context, const math::Rect2D& ring, float radius, bool clipped, const graphics2d::Box2D::Outline& outline, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon = nullptr);

    // Gives the focus to a part, which lets a menu start with its first button selected. The ring keeps its visibility, and shows at once when the player last used a gamepad or has no pointer device.
    static void focusItem(Context& context, ItemStack::Id part, const math::Rect2D& bounds);

    // A label wider than the room the width leaves wraps onto more lines, and the button grows taller to hold them.
    [[nodiscard]] static math::Vec2 measureButton(Context& context, std::string_view label, bool hasIcon, ButtonVariant variant, const ButtonContent& content, float availableWidth = Constraints::kUnbounded);

    // Returns the distance from the top of a button of the size to the baseline of the first line of its label where `button` draws it, or nothing for a button without a label.
    [[nodiscard]] static std::optional<float> getButtonBaseline(Context& context, math::Vec2 size, std::string_view label, bool hasIcon, ButtonVariant variant, const ButtonContent& content);

    // Paints the surface of a button in the state of the pointer and the press, which a button paints in its highlight. A link has no surface.
    static void paintButtonSurface(Painter& painter, Context& context, const math::Rect2D& bounds, ButtonVariant variant, bool checked, const InteractionState& state);

    // Paints the label and the icon of a button, which takes the icon color when it sets one and otherwise the color of the label in toolbar and icon buttons and its own colors in the others. Only a link paints them in the state of the pointer, with its underline while hovered.
    static void paintButtonLabel(Painter& painter, Context& context, const math::Rect2D& bounds, std::string_view label, const graphics::Texture* icon, ButtonVariant variant, const IconColor& iconColor, const ButtonContent& content, const InteractionState& state, math::Color textColor);

    // The color of the label of a button of the variant that is not a node, such as a button of a dialog, where a node takes the text color of its style.
    [[nodiscard]] static math::Color getButtonTextColor(Context& context, ButtonVariant variant, const InteractionState& state);

    // Check boxes, radio buttons and toggles take at least the height of a control, so their rows are touch targets as large as buttons, and a label wider than the room the width leaves wraps onto more lines, like a label.
    [[nodiscard]] static math::Vec2 measureChoice(Context& context, std::string_view label, float availableWidth = Constraints::kUnbounded);

    // Returns the distance from the top of a check box, a radio button or a toggle of the size to the baseline of the first line of its label, or nothing for one without a label.
    [[nodiscard]] static std::optional<float> getChoiceBaseline(Context& context, math::Vec2 size, std::string_view label);
    [[nodiscard]] static std::optional<float> getToggleBaseline(Context& context, math::Vec2 size, std::string_view label);

    // Paints the box of a check box, the circle of a radio button or the switch of a toggle in the state of the pointer and the press, which a choice paints in its highlight, beside its label.
    static void paintCheckMark(Painter& painter, Context& context, const math::Rect2D& bounds, bool value, const ResolvedStyle::Part& box, const ResolvedStyle::Part& mark);
    static void paintRadioMark(Painter& painter, Context& context, const math::Rect2D& bounds, bool selected, const InteractionState& state);
    static void paintToggleMark(Painter& painter, Context& context, const math::Rect2D& bounds, float eased, const InteractionState& state, const ResolvedStyle::Part& track, const ResolvedStyle::Part& knob);

    // Paints the label of a check box or a radio button, beside a mark of the width, which wraps like a label.
    static void paintChoiceLabel(Painter& painter, Context& context, const math::Rect2D& bounds, float mark, std::string_view label);

    [[nodiscard]] static math::Vec2 measureToggle(Context& context, std::string_view label, float availableWidth = Constraints::kUnbounded);

    // Moves the knob of a toggle toward the side of its value over the transition duration of the theme, kept in the item stack, and returns where it stands eased from 0 off to 1 on, asking for frames while it moves.
    [[nodiscard]] static float slideToggle(Context& context, ItemStack::Id item, bool value);

    // What a slider did in a frame: whether the value changed, and the state of its knob, which the pointer is over or drags, with the id and the bounds of its part.
    struct SliderInteraction {
        bool changed = false;
        InteractionState state{};
        ItemStack::Id id = 0;
        math::Rect2D bounds;
    };

    // Runs the part of a slider, which a press drags from where it goes down, keeping the knob under the pointer when the press goes down on it, and which the focus moves through the component, and folds the state of its knob into the highlight of the node being drawn. The node claims the pointer of the press, so the slider follows it wherever it moves.
    static SliderInteraction slider(Context& context, const math::Rect2D& bounds, double& value, double minimum, double maximum, double step);

    // Paints the track, the fill and the knob of a slider at the value, with the knob in the state of the pointer, which a slider paints in its highlight.
    static void paintSlider(Painter& painter, Context& context, const math::Rect2D& bounds, double value, double minimum, double maximum, const ResolvedStyle::Part& track, const ResolvedStyle::Part& fill, const ResolvedStyle::Part& knob);

    // Returns the value inside the range, on the nearest multiple of the step from the minimum when the step is above zero.
    [[nodiscard]] static double snap(double value, double minimum, double maximum, double step) noexcept;

    // Paints a bar filled up to the value and returns the part of the bounds the fill covers, empty while the value is 0.
    static math::Rect2D paintProgress(Painter& painter, Context& context, const math::Rect2D& bounds, float value, const ResolvedStyle::Part& track, const ResolvedStyle::Part& fill);

    // Paints a spinner turned to the angle that the time gives, which a kind paints in its highlight again every frame it shows, asking for the frames with `Context::requestFrame`.
    static void paintSpinner(Painter& painter, Context& context, math::Vec2 center, float radius, math::Color color);

    // Paints a share of the ring of a spinner from its top, such as the part of a pull that is done.
    static void paintRing(Painter& painter, math::Vec2 center, float radius, float share, math::Color color);

    // Paints the check mark of a check box inside a box of the size, with square ends and a sharp corner.
    static void checkMark(Painter& painter, math::Vec2 origin, float size, math::Color color);

    // Paints a straight stroke with square ends, such as the handle of a magnifying glass, which covers its width to the right of and below its points.
    static void line(Painter& painter, math::Vec2 from, math::Vec2 to, float width, math::Color color);

    // Paints a cross of two strokes through a point, each reaching the arm away from it along both axes, such as the close button of a chip or a window.
    static void cross(Painter& painter, math::Vec2 center, float arm, float width, math::Color color);

    // Draws a picture that fills an area in its own proportions, cropped evenly past the edges. Returns whether the picture is there, since one that loads has nothing to draw.
    static bool paintCover(Painter& painter, Context& context, std::string_view image, const math::Rect2D& bounds, math::Color tint, float radius);

    // Paints the close button of the theme over the area in the state of the press and returns whether the theme has one, so a theme without it gets the cross of the caller.
    static bool closeImage(Painter& painter, Context& context, const math::Rect2D& area, const InteractionState& state);

    // Paints a chevron of two strokes with round ends pointing in a direction, as long across as the size in design units and centered on a point.
    static void arrow(Painter& painter, Context& context, math::Vec2 center, float size, FocusDirection direction, math::Color color);

    // Returns the direction an arrow points in the direction of the UI, which swaps left and right in a right-to-left UI, so an arrow that means forward points the way the UI reads.
    [[nodiscard]] static FocusDirection mirror(const Context& context, FocusDirection direction) noexcept;

    // Returns the step a horizontal direction the player pressed takes along a control that grows toward the end of the UI: one forward when it points toward the end and one back otherwise.
    [[nodiscard]] static int getStep(const Context& context, FocusDirection direction) noexcept;

    // Returns the ascent of the face of a font role, the distance from the top of a line of the role to its baseline.
    [[nodiscard]] static float getAscent(Context& context, Theme::Font font);

    // Returns the distance from the top of a laid out text to the baseline of its first line, which is the ascent of the font of the role for a text without lines.
    [[nodiscard]] static float getFirstBaseline(Context& context, Theme::Font font, const text::Layout& laid);

    // Returns the distance from the top of a paragraph that `Typography::drawParagraph` draws at the wrap width to the baseline of its first line.
    [[nodiscard]] static float getParagraphBaseline(Context& context, Theme::Font font, std::string_view label, float wrapWidth = -1.0F);

    // Returns the distance from the top of a box of the height to the baseline of a line of the font role that `Typography::drawAligned` centers in it, which follows the font and not the text, so a text that changes keeps its baseline.
    [[nodiscard]] static float getAlignedBaseline(Context& context, Theme::Font font, float height);

    // Returns the top of what is drawn in the middle of the height of the bounds, on the pixel of the screen nearest to it.
    [[nodiscard]] static float centerAcross(Context& context, const math::Rect2D& bounds, float height);

    // Paints overlay on top of base the way a translucent layer would, such as the hover color of the theme over the fill of a control.
    [[nodiscard]] static math::Color mix(math::Color base, math::Color overlay) noexcept;

    // The surfaces of the theme that frame a button of a variant at rest, under the pointer and pressed.
    struct SurfaceSet {
        Theme::Surface normal;
        Theme::Surface hover;
        Theme::Surface pressed;
    };

    [[nodiscard]] static SurfaceSet getSurfaces(ButtonVariant variant) noexcept;

  private:
    static void paintArc(Painter& painter, math::Vec2 center, float radius, float start, float share, math::Color color);

    [[nodiscard]] static Interaction interactPart(Context& context, const math::Rect2D& bounds, float radius, std::string_view label, bool navigable, bool claims);

    // Where the icon and the label of a button lie before the direction of the UI mirrors them, whether the label wraps and whether it shows.
    struct ButtonParts {
        math::Rect2D icon;
        math::Rect2D label;
        bool wrapped = false;
        bool labelShown = false;
    };

    // A theme may leave out the hover or pressed image of a surface, and then the normal image stands in for it.
    [[nodiscard]] static const Theme::Image* getStateImage(Context& context, const SurfaceSet& set, const InteractionState& state);

    // Measures the label of a choice beside a mark of the width, wrapped in the room the available width leaves, and the height of the row that holds them.
    [[nodiscard]] static math::Vec2 measureChoiceRow(Context& context, std::string_view label, float mark, float markHeight, float availableWidth);

    // Returns where the label of a choice lies in the bounds of its row beside a mark of the width, wrapped and centered across the height of the row, before the direction of the UI mirrors it.
    [[nodiscard]] static math::Rect2D placeChoiceLabel(Context& context, const math::Rect2D& bounds, float mark, std::string_view label);
    [[nodiscard]] static std::optional<float> getChoiceRowBaseline(Context& context, math::Vec2 size, float mark, std::string_view label);

    // Returns the room content keeps from each edge of a button whose surface leaves the inner width free.
    [[nodiscard]] static float getContentEdge(Context& context, float innerWidth, float contentWidth);

    // Returns where the icon of the size and the label of a button lie inside the space its surface leaves free.
    [[nodiscard]] static ButtonParts placeButtonContent(Context& context, const math::Rect2D& inner, std::string_view label, float iconSize, const ButtonContent& content);

    // Paints the icon and the label of a button inside the space its surface leaves free.
    static void paintButtonContent(Painter& painter, Context& context, const math::Rect2D& inner, std::string_view label, const graphics::Texture* icon, math::Color textColor, math::Color iconColor, const ButtonContent& content);
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Widgets::ButtonVariant> : EnumTable<haylen::ui::Widgets::ButtonVariant> {
    static constexpr std::array<Entry, 6> kNames{{
        {"default", Value::Default},
        {"primary", Value::Primary},
        {"destructive", Value::Destructive},
        {"toolbar", Value::Toolbar},
        {"icon", Value::Icon},
        {"link", Value::Link},
    }};
};

template <> struct EnumNames<haylen::ui::Widgets::IconPlacement> : EnumTable<haylen::ui::Widgets::IconPlacement> {
    static constexpr std::array<Entry, 2> kNames{{
        {"start", Value::Start},
        {"top", Value::Top},
    }};
};

template <> struct EnumNames<haylen::ui::Widgets::Tone> : EnumTable<haylen::ui::Widgets::Tone> {
    static constexpr std::array<Entry, 6> kNames{{
        {"neutral", Value::Neutral},
        {"accent", Value::Accent},
        {"success", Value::Success},
        {"warning", Value::Warning},
        {"danger", Value::Danger},
        {"information", Value::Information},
    }};
};

} // namespace haylen::core
