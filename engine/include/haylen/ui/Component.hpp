#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/PinchMotion.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Anchor.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/FocusMode.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/FocusWrap.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/NodeKey.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/DrawnElements.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerCoverage.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/DirectionalInsets.hpp"
#include "haylen/ui/layout/LayoutCache.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/NodeEffect.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleCache.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::platform {
class System;
}

namespace haylen::ui {

class ComponentRegistry;
template <typename Kind> class KindBuilder;
class Context;
class DragSession;
class EventQueue;
class GuiInspector;
class InputContext;
class LayoutContext;
class Model;
class MotionSet;
class NodeTable;
class PaintContext;
class Painter;
class PointerFrame;

// A node of a retained tree. Its kind describes its properties, which arrive as JSON or Lua tables and which the inspector and tweens reach by name. The layout measures the node under the constraints its parent gives it and arranges it in a rectangle, both answered from a cache the node keeps until something in it changes, and the node then draws in that rectangle and reports its events on its own. Sizes are in design units.
class Component {
  public:
    // Whether a node takes its place in the flow of its container, or lies over the container where its inset puts it, out of the flow.
    enum class Position : std::uint8_t {
        Relative,
        Absolute,
    };

    // What a node does with what it and its children draw past its bounds: draws it, or cuts it at its bounds.
    enum class Overflow : std::uint8_t {
        Visible,
        Clip,
    };

    // The direction a node lays out itself and the nodes inside it in, or the direction of the node around it.
    enum class Direction : std::uint8_t {
        Inherit,
        LeftToRight,
        RightToLeft,
    };

    // Whether a node takes the pointer as its kind does, or lets it through, with every node inside it, to what lies under it.
    enum class Pointer : std::uint8_t {
        Auto,
        None,
    };

    struct CommonProperties {
        bool visible = true;
        bool enabled = true;
        TextValue tooltip;
        float grow = 0.0F;
        std::optional<float> width;
        std::optional<float> height;

        // The width divided by the height, which the node keeps whatever room its parent gives it.
        std::optional<float> aspectRatio;
        float minWidth = 0.0F;
        float maxWidth = Constraints::kUnbounded;
        float minHeight = 0.0F;
        float maxHeight = Constraints::kUnbounded;
        std::optional<Alignment> align;
        std::optional<Anchor> anchor;
        Anchor::Area anchorArea = Anchor::Area::Safe;
        DirectionalInsets margin;

        // An absolute node lies over the padding box of its container at the distances its inset gives from each side, and the z-index orders the node among its siblings for drawing and for the pointer without moving it.
        Position position = Position::Relative;
        DirectionalInsets inset;
        int zIndex = 0;
        Overflow overflow = Overflow::Visible;
        Pointer pointer = Pointer::Auto;
        bool focusable = true;
        FocusMode focusMode = FocusMode::Navigation;
        bool autofocus = false;
        bool focusScope = false;
        FocusWrap focusWrap = FocusWrap::None;

        // Whether the focus ring shows around the node and its children, so an app can draw the focus itself.
        bool focusRing = true;

        // The node ids the focus moves to from this node, in the order of `FocusDirection`, where an empty id leaves the choice to the search.
        std::array<std::string, 4> focusNeighbors;

        // The keys and the navigation actions that the node takes while the focus is on it or on a node inside it, before the focus moves, presses or goes back with them and before the game hears them.
        std::vector<input::Key> keys;
        std::vector<NavigationInput::Action> actions;

        // Whether the pointer drags the node and the focus carries it, the type of the payload it gives, and the types of the payloads that drop on it, for a node with an id. A kind that moves entries of its own, such as a list or a slot grid, drags and takes its entries instead of the node.
        bool draggable = false;
        std::string dragType = "item";
        std::vector<std::string> accepts;

        // The direction and language of the node and its children, which inherit those of the node around them when unset.
        Direction direction = Direction::Inherit;
        std::string language;

        // The largest share that the text scale of the system grows the text of the node and of the nodes inside it by, such as a label in a bar of fixed height.
        std::optional<float> maxTextScale;

        // The least side of the area where a finger presses the node, in UI units, instead of the one of the theme or the system, where 0 keeps the finger to what the node draws.
        std::optional<float> touchTarget;

        // The registered theme the node and its children read from, the variant of the kind and the classes of the theme that style the node, and its own style, whose theme roles the node and its children read on top of the theme around them.
        std::string theme;
        std::string variant;
        std::vector<std::string> classes;
        std::shared_ptr<const ComponentStyle> style;

        // The shape of the mouse cursor while it is over the node.
        std::optional<platform::Window::Cursor> cursor;

        // What screen readers say of the node instead of what its kind describes, the name of its role that they say in place of the name of the role, and whether they leave the node and its children out.
        TextValue accessibilityLabel;
        TextValue accessibilityHint;
        TextValue accessibilityRoleDescription;
        std::optional<platform::AccessibilityElement::Role> accessibilityRole;
        std::optional<platform::AccessibilityElement::Live> accessibilityLive;
        bool accessibilityHidden = false;

        // The motion that the children of the node slide with from where they drew to where a new layout puts them, such as items that a list reorders, or none.
        std::optional<Transition> animateLayout;

        // The name that pairs the node with the node of the same name in the screen that comes, which flies from the place of this one to its own while the screens change.
        std::string transitionId;

        // The fields of the model of the GUI that properties of the node show, each a property name with a field name.
        std::vector<std::pair<std::string, std::string>> bindings;
    };

    // The events every kind reports, each only for the nodes that listen to it, since telling them apart costs a check every frame.
    enum class Notice : std::uint8_t {
        Mount,
        Unmount,
        Show,
        Hide,
        Hover,
        Move,
        Press,
        Release,
        LongPress,
        Drag,
        Scroll,
        Key,
        Action,
        DragStart,
        DragEnter,
        DragOver,
        DragLeave,
        Drop,
        DragEnd,
        ScrollStart,
        OffsetChange,
        ScrollEnd,
        PinchStart,
        Pinch,
        PinchEnd,
        Swipe,
        Open,
        Close,
        EnterView,
        LeaveView,
        Layout,
        TransitionEnd,
        SelectionChange,
        Copy,
        Cut,
        Paste,
        FilesEnter,
        FilesOver,
        FilesLeave,
        FilesDrop,
        Load,
        Fail,
    };

    // The events every kind reports while its node listens to them, which Lua hears by the names of their notices.
    struct Mounted {
        static constexpr std::string_view kName = "mount";

        static void describe(core::TypeBuilder<Mounted>& type) {
            type.name("ComponentMounted").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Unmounted {
        static constexpr std::string_view kName = "unmount";

        static void describe(core::TypeBuilder<Unmounted>& type) {
            type.name("ComponentUnmounted").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Shown {
        static constexpr std::string_view kName = "show";

        static void describe(core::TypeBuilder<Shown>& type) {
            type.name("ComponentShown").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Hidden {
        static constexpr std::string_view kName = "hide";

        static void describe(core::TypeBuilder<Hidden>& type) {
            type.name("ComponentHidden").category(core::TypeDescriptor::Category::Event);
        }
    };
    // The pointer that comes over the node or leaves it, with its device, such as a pen that hovers above the screen.
    struct Hovered {
        static constexpr std::string_view kName = "hover";

        bool hovered = false;
        PointerEvent::Device device = PointerEvent::Device::Mouse;

        static void describe(core::TypeBuilder<Hovered>& type) {
            type.name("ComponentHovered").category(core::TypeDescriptor::Category::Event).field<&Hovered::hovered>("hovered").field<&Hovered::device>("device");
        }
    };

    // What the pointer of an event over a node reports besides its place: its device and, for a pen, how hard it presses from 0 to 1, how far it leans from upright toward the right and toward the bottom of the screen and how far its barrel turns, in radians, which stay at 0 for the mouse and a finger.
    struct PointerReading {
        PointerEvent::Device device = PointerEvent::Device::Mouse;
        float pressure = 0.0F;
        float tiltX = 0.0F;
        float tiltY = 0.0F;
        float rotation = 0.0F;

        template <typename Event> static void describe(core::TypeBuilder<Event>& type) {
            type.template nested<&Event::pointer, &PointerReading::device>("device").template nested<&Event::pointer, &PointerReading::pressure>("pressure");
            type.template nested<&Event::pointer, &PointerReading::tiltX>("tiltX").template nested<&Event::pointer, &PointerReading::tiltY>("tiltY").template nested<&Event::pointer, &PointerReading::rotation>("rotation");
        }
    };

    // The pointer that moves over the node while it presses no button of the node, such as the mouse or a pen that hovers above the screen, where the point is in design units.
    struct Moved {
        static constexpr std::string_view kName = "move";

        float x = 0.0F;
        float y = 0.0F;
        bool hovering = false;
        PointerReading pointer;

        static void describe(core::TypeBuilder<Moved>& type) {
            type.name("ComponentMoved").category(core::TypeDescriptor::Category::Event).field<&Moved::x>("x").field<&Moved::y>("y").field<&Moved::hovering>("hovering");
            PointerReading::describe(type);
        }
    };

    // The press of a mouse button, a finger or a pen over the node, where the point is in design units, the button is a name such as `left`, `clicks` counts the quick presses in one place that this one ends, 2 for the second press of a double click, and `item` names the entry of the node under the point, such as the row of a list, or is empty.
    struct Pressed {
        static constexpr std::string_view kName = "press";

        float x = 0.0F;
        float y = 0.0F;
        std::string button;
        int clicks = 1;
        std::string item;
        PointerReading pointer;

        static void describe(core::TypeBuilder<Pressed>& type) {
            type.name("ComponentPressed").category(core::TypeDescriptor::Category::Event).field<&Pressed::x>("x").field<&Pressed::y>("y").field<&Pressed::button>("button").field<&Pressed::clicks>("clicks").field<&Pressed::item>("item");
            PointerReading::describe(type);
        }
    };

    // The release of the button that pressed the node, wherever the pointer is, whether it was over the node, and whether it is no release of the person: a gesture around the node took the press, such as an area that scrolls, the system took the pointer away, or the node stopped drawing.
    struct Released {
        static constexpr std::string_view kName = "release";

        float x = 0.0F;
        float y = 0.0F;
        std::string button;
        bool inside = false;
        bool cancelled = false;
        PointerReading pointer;

        static void describe(core::TypeBuilder<Released>& type) {
            type.name("ComponentReleased").category(core::TypeDescriptor::Category::Event).field<&Released::x>("x").field<&Released::y>("y").field<&Released::button>("button").field<&Released::inside>("inside").field<&Released::cancelled>("cancelled");
            PointerReading::describe(type);
        }
    };

    // A press that rested on the node for the `longPressDuration` of the theme, which then is no click, where the point is in design units and `item` names the entry of the node under it, such as the row of a list, or is empty. A long press of the keyboard, a gamepad, a remote or a screen reader has no device and no button, and its point is the middle of the control.
    struct LongPressed {
        static constexpr std::string_view kName = "longPress";

        float x = 0.0F;
        float y = 0.0F;
        std::optional<std::string> button;
        std::string item;
        std::optional<PointerEvent::Device> device;
        float pressure = 0.0F;
        float tiltX = 0.0F;
        float tiltY = 0.0F;
        float rotation = 0.0F;

        static void describe(core::TypeBuilder<LongPressed>& type) {
            type.name("ComponentLongPressed").category(core::TypeDescriptor::Category::Event).field<&LongPressed::x>("x").field<&LongPressed::y>("y").field<&LongPressed::button>("button").field<&LongPressed::item>("item").field<&LongPressed::device>("device");
            type.field<&LongPressed::pressure>("pressure").field<&LongPressed::tiltX>("tiltX").field<&LongPressed::tiltY>("tiltY").field<&LongPressed::rotation>("rotation");
        }
    };
    struct Dragged {
        static constexpr std::string_view kName = "drag";

        float x = 0.0F;
        float y = 0.0F;
        float deltaX = 0.0F;
        float deltaY = 0.0F;
        std::string button;
        PointerReading pointer;

        static void describe(core::TypeBuilder<Dragged>& type) {
            type.name("ComponentDragged").category(core::TypeDescriptor::Category::Event).field<&Dragged::x>("x").field<&Dragged::y>("y").field<&Dragged::deltaX>("deltaX").field<&Dragged::deltaY>("deltaY").field<&Dragged::button>("button");
            PointerReading::describe(type);
        }
    };
    struct Scrolled {
        static constexpr std::string_view kName = "scroll";

        float deltaX = 0.0F;
        float deltaY = 0.0F;

        static void describe(core::TypeBuilder<Scrolled>& type) {
            type.name("ComponentScrolled").category(core::TypeDescriptor::Category::Event).field<&Scrolled::deltaX>("deltaX").field<&Scrolled::deltaY>("deltaY");
        }
    };

    // A quick flick over the node that no area around it scrolled with: where the pointer let go in design units, the direction that it went along the most, how far it went, how fast in units per second and its device.
    struct Swiped {
        static constexpr std::string_view kName = "swipe";

        enum class Direction : std::uint8_t {
            Left,
            Right,
            Up,
            Down,
        };

        float x = 0.0F;
        float y = 0.0F;
        Direction direction = Direction::Left;
        float deltaX = 0.0F;
        float deltaY = 0.0F;
        float speed = 0.0F;
        PointerEvent::Device device = PointerEvent::Device::Touch;

        static void describe(core::TypeBuilder<Swiped>& type) {
            type.name("ComponentSwiped").category(core::TypeDescriptor::Category::Event).field<&Swiped::x>("x").field<&Swiped::y>("y").field<&Swiped::direction>("direction").field<&Swiped::deltaX>("deltaX").field<&Swiped::deltaY>("deltaY").field<&Swiped::speed>("speed").field<&Swiped::device>("device");
        }
    };

    // Two fingers that pinch the node: the middle between them in design units, how far it moved since the last event of the pinch, how far the fingers are apart as a share of where they started and how far they turned since then, in radians from -π to π and positive clockwise on the screen. The end tells whether the system or a node that went away took the fingers instead of the person lifting one.
    struct PinchStarted {
        static constexpr std::string_view kName = "pinchStart";

        float x = 0.0F;
        float y = 0.0F;

        static void describe(core::TypeBuilder<PinchStarted>& type) {
            type.name("ComponentPinchStarted").category(core::TypeDescriptor::Category::Event).field<&PinchStarted::x>("x").field<&PinchStarted::y>("y");
        }
    };
    struct Pinched {
        static constexpr std::string_view kName = "pinch";

        float x = 0.0F;
        float y = 0.0F;
        float deltaX = 0.0F;
        float deltaY = 0.0F;
        float scale = 1.0F;
        float rotation = 0.0F;

        static void describe(core::TypeBuilder<Pinched>& type) {
            type.name("ComponentPinched").category(core::TypeDescriptor::Category::Event).field<&Pinched::x>("x").field<&Pinched::y>("y").field<&Pinched::deltaX>("deltaX").field<&Pinched::deltaY>("deltaY").field<&Pinched::scale>("scale").field<&Pinched::rotation>("rotation");
        }
    };
    struct PinchEnded {
        static constexpr std::string_view kName = "pinchEnd";

        float x = 0.0F;
        float y = 0.0F;
        float scale = 1.0F;
        float rotation = 0.0F;
        bool cancelled = false;

        static void describe(core::TypeBuilder<PinchEnded>& type) {
            type.name("ComponentPinchEnded").category(core::TypeDescriptor::Category::Event).field<&PinchEnded::x>("x").field<&PinchEnded::y>("y").field<&PinchEnded::scale>("scale").field<&PinchEnded::rotation>("rotation").field<&PinchEnded::cancelled>("cancelled");
        }
    };

    // A part of the node came into the view of the areas around it, such as a picture that a scroll brings up, or the last part of it left that view.
    struct ViewEntered {
        static constexpr std::string_view kName = "enterView";

        static void describe(core::TypeBuilder<ViewEntered>& type) {
            type.name("ComponentViewEntered").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct ViewLeft {
        static constexpr std::string_view kName = "leaveView";

        static void describe(core::TypeBuilder<ViewLeft>& type) {
            type.name("ComponentViewLeft").category(core::TypeDescriptor::Category::Event);
        }
    };

    // The popup of the node opened or closed, such as the list of a combo box, a menu, a calendar or a color picker, by the person, by a choice in it or by the app.
    struct Opened {
        static constexpr std::string_view kName = "open";

        static void describe(core::TypeBuilder<Opened>& type) {
            type.name("ComponentOpened").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Closed {
        static constexpr std::string_view kName = "close";

        static void describe(core::TypeBuilder<Closed>& type) {
            type.name("ComponentClosed").category(core::TypeDescriptor::Category::Event);
        }
    };

    // The content of an area that scrolls starts to move, under a finger, the wheel or by itself, from an offset in UI units, and its offset changes, which lies between 0 at the start and `maximum` at the end and past them while the content stretches.
    struct ScrollStarted {
        static constexpr std::string_view kName = "scrollStart";

        float offset = 0.0F;

        static void describe(core::TypeBuilder<ScrollStarted>& type) {
            type.name("ComponentScrollStarted").category(core::TypeDescriptor::Category::Event).field<&ScrollStarted::offset>("offset");
        }
    };
    struct OffsetChanged {
        static constexpr std::string_view kName = "offsetChange";

        float offset = 0.0F;
        float maxOffset = 0.0F;

        static void describe(core::TypeBuilder<OffsetChanged>& type) {
            type.name("ComponentOffsetChanged").category(core::TypeDescriptor::Category::Event).field<&OffsetChanged::offset>("offset").field<&OffsetChanged::maxOffset>("maxOffset");
        }
    };

    // A key that the node takes through `keys` goes down, repeats or goes up, with the modifiers held, where the key is a name such as `enter`.
    struct KeyPressed {
        static constexpr std::string_view kName = "key";

        std::string key;
        bool down = true;
        bool repeat = false;
        bool shift = false;
        bool control = false;
        bool alt = false;
        bool super = false;

        static void describe(core::TypeBuilder<KeyPressed>& type) {
            type.name("ComponentKeyPressed").category(core::TypeDescriptor::Category::Event).field<&KeyPressed::key>("key").field<&KeyPressed::down>("down").field<&KeyPressed::repeat>("repeat").field<&KeyPressed::shift>("shift").field<&KeyPressed::control>("control").field<&KeyPressed::alt>("alt").field<&KeyPressed::super>("super");
        }
    };

    // A navigation action that the node takes through `actions` goes down or up, where the action is a name such as `uiAccept`.
    struct ActionPressed {
        static constexpr std::string_view kName = "action";

        std::string action;
        bool down = true;

        static void describe(core::TypeBuilder<ActionPressed>& type) {
            type.name("ComponentActionPressed").category(core::TypeDescriptor::Category::Event).field<&ActionPressed::action>("action").field<&ActionPressed::down>("down");
        }
    };

    // The focus that comes to the node or leaves it.
    struct Focused {
        static constexpr std::string_view kName = "focus";

        static void describe(core::TypeBuilder<Focused>& type) {
            type.name("ComponentFocused").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Blurred {
        static constexpr std::string_view kName = "blur";

        static void describe(core::TypeBuilder<Blurred>& type) {
            type.name("ComponentBlurred").category(core::TypeDescriptor::Category::Event);
        }
    };

    // A payload of drag and drop whose type the node accepts comes over it, moves over it, leaves it or drops on it: its type, the node it left and the entry of that node, and where the pointer holds it in design units, which a payload that the focus carries leaves at 0.
    struct DragEntered {
        static constexpr std::string_view kName = "dragEnter";

        std::string type;
        std::string source;
        std::string sourceItem;

        static void describe(core::TypeBuilder<DragEntered>& builder) {
            builder.name("ComponentDragEntered").category(core::TypeDescriptor::Category::Event).field<&DragEntered::type>("type").field<&DragEntered::source>("source").field<&DragEntered::sourceItem>("sourceItem");
        }
    };
    struct DraggedOver {
        static constexpr std::string_view kName = "dragOver";

        float x = 0.0F;
        float y = 0.0F;

        static void describe(core::TypeBuilder<DraggedOver>& type) {
            type.name("ComponentDraggedOver").category(core::TypeDescriptor::Category::Event).field<&DraggedOver::x>("x").field<&DraggedOver::y>("y");
        }
    };
    struct DragLeft {
        static constexpr std::string_view kName = "dragLeave";

        static void describe(core::TypeBuilder<DragLeft>& type) {
            type.name("ComponentDragLeft").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Dropped {
        static constexpr std::string_view kName = "drop";

        std::string type;
        std::string source;
        std::string sourceItem;
        float x = 0.0F;
        float y = 0.0F;

        static void describe(core::TypeBuilder<Dropped>& builder) {
            builder.name("ComponentDropped").category(core::TypeDescriptor::Category::Event).field<&Dropped::type>("type").field<&Dropped::source>("source").field<&Dropped::sourceItem>("sourceItem").field<&Dropped::x>("x").field<&Dropped::y>("y");
        }
    };

    // The person started to drag a node that drags itself, or picked it up to carry it with the focus: its type and its id, as its `DragEnded` tells them. A kind whose entries leave it tells of the entry with an event of its own under the same name.
    struct DragStarted {
        static constexpr std::string_view kName = "dragStart";

        std::string type;
        std::string item;

        static void describe(core::TypeBuilder<DragStarted>& builder) {
            builder.name("ComponentDragStarted").category(core::TypeDescriptor::Category::Event).field<&DragStarted::type>("type").field<&DragStarted::item>("item");
        }
    };

    // What left the node by drag and drop, or an item that a collection reorders, ended its way: its type, the entry that left, which is the id of a node that drags itself, and whether a target took it. The pointer that lets go over nothing, a cancel and a source that leaves end it without a target.
    struct DragEnded {
        static constexpr std::string_view kName = "dragEnd";

        std::string type;
        std::string item;
        bool dropped = false;

        static void describe(core::TypeBuilder<DragEnded>& builder) {
            builder.name("ComponentDragEnded").category(core::TypeDescriptor::Category::Event).field<&DragEnded::type>("type").field<&DragEnded::item>("item").field<&DragEnded::dropped>("dropped");
        }
    };

    // The layout gave the node its first place, or another place or size: the rectangle that the node draws in, in design units. Scrolling, the offset of a transform and a motion move only how the node draws, and a change of screens tells the place once the screen rests.
    struct LaidOut {
        static constexpr std::string_view kName = "layout";

        float x = 0.0F;
        float y = 0.0F;
        float width = 0.0F;
        float height = 0.0F;

        static void describe(core::TypeBuilder<LaidOut>& type) {
            type.name("ComponentLaidOut").category(core::TypeDescriptor::Category::Event).field<&LaidOut::x>("x").field<&LaidOut::y>("y").field<&LaidOut::width>("width").field<&LaidOut::height>("height");
        }
    };

    // A transition of the node ended: the property that moved, as `transition` of its style names it, or `layout` for the slide to a new place under `animateLayout`, with the part of the node that it belongs to, which is empty for the node itself. A transition that another one, a change of the theme or a style without it broke off before its end is cancelled.
    struct TransitionEnded {
        static constexpr std::string_view kName = "transitionEnd";

        std::string property;
        std::string part;
        bool cancelled = false;

        static void describe(core::TypeBuilder<TransitionEnded>& type) {
            type.name("ComponentTransitionEnded").category(core::TypeDescriptor::Category::Event).field<&TransitionEnded::property>("property").field<&TransitionEnded::part>("part").field<&TransitionEnded::cancelled>("cancelled");
        }
    };

    // The caret or the selection of a text that the node edits moved, by the person, the text input of the platform, a screen reader or the app. The offsets count the bytes of the text as `text::Selection` does: the selection runs from `from` up to `to`, the person started it at `anchor`, and the caret stands at `head`, so a caret alone holds four equal offsets and a selection toward the start of the text has its head before its anchor. An editor with several carets tells its main range, with how many carets it holds.
    struct SelectionChanged {
        static constexpr std::string_view kName = "selectionChange";

        std::size_t from = 0;
        std::size_t to = 0;
        std::size_t anchor = 0;
        std::size_t head = 0;
        std::size_t carets = 1;

        static void describe(core::TypeBuilder<SelectionChanged>& type) {
            type.name("ComponentSelectionChanged").category(core::TypeDescriptor::Category::Event).field<&SelectionChanged::from>("from").field<&SelectionChanged::to>("to").field<&SelectionChanged::anchor>("anchor").field<&SelectionChanged::head>("head").field<&SelectionChanged::carets>("carets");
        }

        friend bool operator==(const SelectionChanged&, const SelectionChanged&) = default;
    };

    // The person copies, cuts or pastes with the keys of the system while the node or a node inside it has the focus and no text edits, where a paste carries the text on the clipboard. The node puts what it copies on the clipboard itself, through `platform::System::writeClipboard`.
    struct Copied {
        static constexpr std::string_view kName = "copy";

        static void describe(core::TypeBuilder<Copied>& type) {
            type.name("ComponentCopied").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Cut {
        static constexpr std::string_view kName = "cut";

        static void describe(core::TypeBuilder<Cut>& type) {
            type.name("ComponentCut").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Pasted {
        static constexpr std::string_view kName = "paste";

        std::string text;

        static void describe(core::TypeBuilder<Pasted>& type) {
            type.name("ComponentPasted").category(core::TypeDescriptor::Category::Event).field<&Pasted::text>("text");
        }
    };

    // The files that the person drags from the system come over the node, move over it, leave it or drop on it, for a node that listens to `filesDrop`, where the point is in design units. The innermost such node takes the files, which then reach no listener of `core::Engine::FilesDropped`.
    struct FilesEntered {
        static constexpr std::string_view kName = "filesEnter";

        float x = 0.0F;
        float y = 0.0F;

        static void describe(core::TypeBuilder<FilesEntered>& type) {
            type.name("ComponentFilesEntered").category(core::TypeDescriptor::Category::Event).field<&FilesEntered::x>("x").field<&FilesEntered::y>("y");
        }
    };
    struct FilesOver {
        static constexpr std::string_view kName = "filesOver";

        float x = 0.0F;
        float y = 0.0F;

        static void describe(core::TypeBuilder<FilesOver>& type) {
            type.name("ComponentFilesOver").category(core::TypeDescriptor::Category::Event).field<&FilesOver::x>("x").field<&FilesOver::y>("y");
        }
    };
    struct FilesLeft {
        static constexpr std::string_view kName = "filesLeave";

        static void describe(core::TypeBuilder<FilesLeft>& type) {
            type.name("ComponentFilesLeft").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct FilesDropped {
        static constexpr std::string_view kName = "filesDrop";

        // A file or a folder of the drop, with the path that the app reads and the name that the person knows.
        struct File {
            std::string path;
            std::string name;
        };

        std::vector<File> files;
        float x = 0.0F;
        float y = 0.0F;

        // The files as the scripts and the plugins read them, each with its `path` and its `name`.
        [[nodiscard]] std::vector<std::map<std::string, std::string>> describeFiles() const;

        static void describe(core::TypeBuilder<FilesDropped>& type) {
            type.name("ComponentFilesDropped").category(core::TypeDescriptor::Category::Event).property<&FilesDropped::describeFiles>("files").field<&FilesDropped::x>("x").field<&FilesDropped::y>("y");
        }
    };

    // A picture or the video that the node shows arrived or could not load: the path or the name that the node gives it, with its natural size in units, or with the code and the sentence of the reason. A node tells each one once for as long as it shows it, and a picture that failed and arrives later tells both.
    struct Loaded {
        static constexpr std::string_view kName = "load";

        std::string path;
        float width = 0.0F;
        float height = 0.0F;

        static void describe(core::TypeBuilder<Loaded>& type) {
            type.name("ComponentLoaded").category(core::TypeDescriptor::Category::Event).field<&Loaded::path>("path").field<&Loaded::width>("width").field<&Loaded::height>("height");
        }
    };
    struct LoadFailed {
        static constexpr std::string_view kName = "fail";

        std::string path;
        std::string code;
        std::string message;

        static void describe(core::TypeBuilder<LoadFailed>& type) {
            type.name("ComponentLoadFailed").category(core::TypeDescriptor::Category::Event).field<&LoadFailed::path>("path").field<&LoadFailed::code>("code").field<&LoadFailed::message>("message");
        }
    };

    // The cancel of the player, such as Escape or the east button of a gamepad, inside the focus scope or the GUI whose root the node is.
    struct Cancelled {
        static constexpr std::string_view kName = "cancel";

        static void describe(core::TypeBuilder<Cancelled>& type) {
            type.name("ComponentCancelled").category(core::TypeDescriptor::Category::Event);
        }
    };

    // An action that a screen reader asked of an element that the app described for what the node draws itself, by the id the app gave the element.
    struct AccessibilityActed {
        static constexpr std::string_view kName = "accessibilityAction";

        std::string element;
        platform::AccessibilityElement::Action action = platform::AccessibilityElement::Activate;

        static void describe(core::TypeBuilder<AccessibilityActed>& type) {
            type.name("ComponentAccessibilityActed").category(core::TypeDescriptor::Category::Event).field<&AccessibilityActed::element>("element").field<&AccessibilityActed::action>("action");
        }
    };

    // The child limit of kinds that take any number of children.
    static constexpr std::size_t kUnlimitedChildren = std::numeric_limits<std::size_t>::max();

    virtual ~Component();

    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;

    // Returns where an extent of the given size starts when an alignment places it in the available span.
    [[nodiscard]] static float align(Alignment alignment, float start, float available, float size) noexcept;

    // Describes the properties that every kind shares, such as `visible` and `margin`.
    static void describe(KindBuilder<Component>& builder);

    // The name that trees write for the kind of the node, such as `slider`, as `KindDescriptor::getKey` gives it.
    [[nodiscard]] std::string_view getKind() const noexcept {
        return kindDescriptor->getKey();
    }

    // The description of the kind of the node, which the registry that made the node holds.
    [[nodiscard]] const KindDescriptor& getKindDescriptor() const noexcept {
        return *kindDescriptor;
    }

    // The object that the accessors of the registered type of the kind read and write, which is the node itself for a kind of C++ and the object of a plugin or a script for a kind that one adds while the app runs.
    [[nodiscard]] virtual void* getTarget() noexcept {
        return this;
    }
    [[nodiscard]] virtual const void* getTarget() const noexcept {
        return this;
    }

    // Writes a property of the registered type of the kind on the target of the node, as the Lua handles of nodes do, and lets the node take the change as a change of its GUI does.
    void writeProperty(const core::TypeDescriptor::Property& property, const core::Variant& value);

    // Ends with the node, so a tween of one of its properties stops when the node goes away.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // Writes the current value of every property of the node, which reads back into the same node.
    [[nodiscard]] core::Json getProperties() const;
    [[nodiscard]] const std::string& getId() const noexcept {
        return id;
    }
    [[nodiscard]] const CommonProperties& getCommon() const noexcept {
        return common;
    }

    // Writes the values that the person changes in the node into the fields of the model of its GUI that its `bind` names, which the node does as it reports an event, before the handlers of the event run.
    void writeBound() const;

    // Reports an event that the kind of the node names in its description, with a map of its fields or nothing, at any time between two frames as well as while the node hears an input. The node writes what the person changed into the fields that it binds, lays out and paints again, since its kind changed it, and the event waits with those that the nodes of its GUI report. A node inside a collection cell reports it as an event of the collection. Throws `std::invalid_argument` for an event that the kind does not name, for fields that no event holds and for a node that belongs to no GUI or whose cell shows no item now.
    void emit(std::string_view event, core::Variant fields = {});

    // How the node takes a pointer that lands on it, which the hit tests of its GUI read: a control takes it by default, and so does a node that answers a pointer over it with a tooltip, a cursor, a handler of pointer events or drag and drop, while every other node lets it through.
    [[nodiscard]] virtual PointerCoverage getPointerCoverage() const noexcept {
        const bool answers = !common.tooltip.isEmpty() || common.cursor.has_value() || isListeningToPointer() || isListeningToClipboard() || isDragNode();
        return isFocusable() || answers ? PointerCoverage::Take : PointerCoverage::Pass;
    }

    // What the node wants from a pointer that goes down on it or on a node inside it, which the gesture arena of the pointer weighs against the nodes around it. A control wants its tap by default.
    [[nodiscard]] virtual GestureInterest getGestureInterest(const PointerEvent& down) const;

    // Hears a pointer that the GUI layer hands the node: the press of a gesture the node won, its moves and its end, a pointer that slides onto a node that takes sliding pointers, and the mouse or a pen entering and leaving it.
    virtual void handlePointer(InputContext&, const PointerEvent&) {}

    // Whether the node also hears every move of the mouse or a pen that hovers it and the wheel over it, which then scrolls no area around it, as a view that hands the pointer to an app or a plugin does.
    [[nodiscard]] virtual bool takesHoverAndWheel() const noexcept {
        return false;
    }

    // Hear a key, text or a navigation action while the focus is on the node or on a node inside it, from the focused node out to the root of its GUI, and return whether the node takes it, which ends its way out. A node that takes a key or an action that goes down hears its repeats and its release, or its cancel, wherever the focus goes meanwhile. What no node takes goes on to the focus, which moves, presses or goes back with it, and then to the game. While a control edits, such as a text field, only the node with the focus hears a new key, text or action. Kinds answer by their own rules, and every node takes the keys and actions that its `keys` and `actions` name.
    virtual bool handleKey(InputContext&, const KeyEvent&) {
        return false;
    }
    virtual bool handleText(InputContext&, const TextEvent&) {
        return false;
    }
    virtual bool handleAction(InputContext&, const ActionEvent&) {
        return false;
    }

    // Whether the node holds the input while it has the focus, such as a field that listens for a binding: it takes every pointer that goes down, wherever it lands, and the game hears no key and no button of any gamepad meanwhile.
    [[nodiscard]] virtual bool holdsInput() const noexcept {
        return false;
    }

    // Whether the node takes every key and gamepad while it has the focus, so the game hears no key, button or stick meanwhile, such as the view of an embedded app, which hands them to that app. A node that holds the input holds them too.
    [[nodiscard]] virtual bool holdsKeysAndGamepads() const noexcept {
        return holdsInput();
    }

    // Whether the node takes a key or an action through its `keys` or `actions`, and hands it to the listeners of its `key` or `action` events when it does.
    bool takeNamedKey(InputContext& input, const KeyEvent& event);
    bool takeNamedAction(InputContext& input, const ActionEvent& event);

    // Whether the node listens to the command of the clipboard that a key asks for by the conventions of the system, such as Control and V, and tells it as the key goes down, once for a key that is held.
    bool takeClipboardKey(InputContext& input, const KeyEvent& event, const platform::System& system);

    // The pointers that the GUI layer handed the node since it last drew, which its kind reads while it draws, such as the press of a button or the hover of a link.
    [[nodiscard]] PointerState& getPointerState() noexcept {
        return pointerState;
    }
    [[nodiscard]] const PointerState& getPointerState() const noexcept {
        return pointerState;
    }

    // The node that holds this one, or null for the root of a GUI and a node that belongs to no GUI.
    [[nodiscard]] Component* getParent() const noexcept {
        return parent;
    }

    // The node that takes the keys and the drags that this one leaves: the node that holds it, or the collection that draws the cell whose root it is.
    [[nodiscard]] Component* getAround() const noexcept {
        return parent != nullptr ? parent : cellHolder;
    }

    // The handle of the node in the table of its GUI, null while the node belongs to no GUI, such as a node of a collection cell that never drew.
    [[nodiscard]] NodeHandle getHandle() const noexcept {
        return handle;
    }

    // The key that names the node and its items, which a node that its GUI builds again in the same place takes too.
    [[nodiscard]] NodeKey getKey() const noexcept {
        return key;
    }

    // The states of the node as it last drew, which its kind and the parts it draws set.
    [[nodiscard]] const InteractionState& getInteraction() const noexcept {
        return interaction;
    }

    // The look of the node and of its parts for the states and conditions it last drew or measured in, resolved from the defaults of its kind, its theme, its variant, its classes and its own style.
    // While a transition moves the style, the look on the screen.
    [[nodiscard]] const ResolvedStyle& getStyle() const noexcept {
        if (shownStyle != nullptr) {
            return *shownStyle;
        }

        return resolvedStyle != nullptr ? *resolvedStyle : getEmptyStyle();
    }

    // Whether a transition moves the style of the node, so the look on the screen differs from its resolved style.
    [[nodiscard]] bool isStyleMoving() const noexcept {
        return shownStyle != nullptr;
    }

    // The resolved look of a part that the kind names, such as the `knob` of a slider, or of the node for a name the kind does not have.
    [[nodiscard]] const ResolvedStyle::Part& getPartStyle(std::string_view part) const noexcept;

    // The margin and the sizes of the node, which its style sets over the properties of the node, and the padding of its style, which keeps what the kind lays out and draws inside the box of the node.
    [[nodiscard]] math::Insets getMargin(bool rightToLeft) const noexcept;
    [[nodiscard]] math::Insets getStylePadding() const noexcept;

    // The room between the box of the node and its content that the development tools show: the padding of its style with the padding that a container keeps around its children, in the direction and the theme of the context.
    [[nodiscard]] virtual math::Insets getContentPadding(Context& context) const;

    // The polygon that the box of the node takes as its form, the one of its transform before the one of its style, or null for a box with corners.
    [[nodiscard]] std::shared_ptr<const graphics2d::PolygonShape2D> getPolygon() const noexcept;
    [[nodiscard]] float getMarginWidth() const noexcept;
    [[nodiscard]] float getMarginHeight() const noexcept;
    [[nodiscard]] float getMarginTop() const noexcept;
    [[nodiscard]] std::optional<float> getFixedWidth() const noexcept;

    // The width in units that the node keeps in a room, which the longest value of a control whose text grew widens as far as the room goes.
    [[nodiscard]] std::optional<float> getFixedWidth(float room) const noexcept;
    [[nodiscard]] std::optional<float> getFixedHeight() const noexcept;

    // The variant of the kind that the node draws, such as `primary`, which the theme styles, empty for the default look.
    [[nodiscard]] const std::string& getVariant() const noexcept {
        return common.variant;
    }

    // Sets a state of the node for the frame it draws, such as a part that the pointer is over, which marks its paint once the state differs from the last frame.
    void addInteraction(InteractionState::State state) noexcept {
        pendingInteraction.set(state, true);
    }

    // Folds the state of a part of the node into what decides its highlight, such as the hovered arrow of a stepper, so a change of the state of any part records the highlight again.
    void addPartState(ItemStack::Id item, const InteractionState& state) noexcept;

    // Keeps the focus ring the node shows this frame around an item, in UI coordinates, with the corner radius of the item and whether the clip of its window cuts it, which the node paints into its focus layer once it moves or changes.
    void setFocusRing(const math::Rect2D& ring, float radius, bool clipped, std::shared_ptr<const graphics2d::PolygonShape2D> polygon) noexcept;

    // A kind whose paint follows the pointer and the presses, such as a link whose label changes color under the pointer, records its whole paint again when they change.
    [[nodiscard]] virtual bool isPaintInteractive() const noexcept {
        return false;
    }

    // A kind that knows when it has nothing to offer, such as a button for a capability that the device lacks, turns its nodes off by itself, as their `enabled` does.
    [[nodiscard]] virtual bool isAvailable() const noexcept {
        return true;
    }

    // Whether the node itself takes the input of the person, by its `enabled` and its kind.
    [[nodiscard]] bool isEnabled() const noexcept {
        return common.enabled && isAvailable();
    }

    // What changed in the node since its GUI last drew it.
    [[nodiscard]] Invalidation getInvalidation() const noexcept {
        return invalidation;
    }

    // The number of children a kind accepts, where zero marks a leaf.
    [[nodiscard]] virtual std::size_t getChildLimit() const noexcept {
        return 0;
    }
    [[nodiscard]] std::vector<std::unique_ptr<Component>>& getChildren() noexcept {
        return children;
    }
    [[nodiscard]] const std::vector<std::unique_ptr<Component>>& getChildren() const noexcept {
        return children;
    }

    // Applies the given properties, leaves the others as they are and returns what the properties that it found invalidate.
    Invalidation apply(const core::Json& properties);

    // Measures the node with its margin under the constraints of its parent, which places the margin around it, so the size includes the margin. A node measured again under constraints it already answered returns the size it kept.
    [[nodiscard]] math::Vec2 measure(LayoutContext& layout, const Constraints& constraints);

    // The size the node takes in a room of a width. A node reports the width that its widest word needs, and still takes no more than the room unless its own width asks for it, so the word breaks there.
    [[nodiscard]] math::Vec2 measureWithin(LayoutContext& layout, float width);

    // The width that the longest value of the node needs to show whole, margin included, such as the longest option of a stepper, from its last measure, or zero for a node whose text wraps or that shows no value.
    [[nodiscard]] float getLeastWidth() const noexcept {
        return leastWidth > 0.0F ? leastWidth + getMarginWidth() : 0.0F;
    }

    // The first baseline of the text of the node in its last measure, from the top of its margin, or nothing for a node without text.
    [[nodiscard]] const std::optional<float>& getBaseline() const noexcept {
        return baseline;
    }

    // Places the node in the rectangle its parent gives it, whose margin it leaves out, and its children inside it. A node that keeps its rectangle and holds nothing that changed keeps the place of every node inside it.
    void arrange(LayoutContext& layout, const math::Rect2D& rect);

    // Draws the node in the rectangle it was arranged in, moved by the translation of the context, such as the offset of a scroll around it.
    void draw(Context& context);

    // Keeps a length its parent offers along one axis, margin included, within the fixed size or the minimum and maximum sizes of the node.
    [[nodiscard]] float clampWidth(float outer) const noexcept;
    [[nodiscard]] float clampHeight(float outer) const noexcept;

    // Keeps the length a growing node reaches within its minimum and maximum sizes, margin included, while its fixed size does not hold it back, so a node with `grow` and a height of 0 takes the room the others leave.
    [[nodiscard]] float boundWidth(float outer) const noexcept;
    [[nodiscard]] float boundHeight(float outer) const noexcept;

    // The rectangle the component was last drawn in, in UI coordinates, or the one it draws in next once its GUI laid out ahead of the frame.
    [[nodiscard]] const math::Rect2D& getBounds() const noexcept {
        return drawnBounds;
    }

    // The rectangle the component was last drawn in without the keyboard lift of its GUI, in UI coordinates, where the GUIs of its region lay out.
    [[nodiscard]] const math::Rect2D& getUnliftedBounds() const noexcept {
        return unliftedBounds;
    }

    // Describes to screen readers the elements of what the node draws itself, such as the pieces of a game in a play area, under the element of the node in reading order, with bounds from the top-left corner of its content. An app may describe them every frame, since the same elements change nothing, and an empty list removes them. Throws `std::invalid_argument` for elements that `DrawnElements::set` refuses.
    void describeElements(std::vector<DrawnElements::Element> value);
    [[nodiscard]] const std::shared_ptr<DrawnElements>& getDrawnElements() const noexcept {
        return drawnElements;
    }

    // What the node paints, in the coordinates of its layout, and how many times it recorded it, which a frame that paints what the frame before painted leaves as it is.
    [[nodiscard]] const DrawList& getPaint() const noexcept {
        return paintStore->content;
    }
    [[nodiscard]] std::uint64_t getPaintRecords() const noexcept {
        return paintRecords;
    }

    // What a layer of the node paints, such as the caret of a field, which is empty for a node that never painted the layer.
    [[nodiscard]] const DrawList& getLayer(PaintLayer layer) const noexcept {
        return paintStore->layers[static_cast<std::size_t>(layer)];
    }

    // The rectangle the layout last arranged the node in without its margin, and the one its parent gave it with the margin, in the coordinates of the layout, which scrolls move away from when they draw.
    [[nodiscard]] const math::Rect2D& getLayoutBounds() const noexcept {
        return layoutBounds;
    }
    [[nodiscard]] math::Rect2D getArrangedRect() const noexcept {
        return layoutCache.getArranged().value_or(math::Rect2D{});
    }

    // Whether the node takes no part in the flow of its container: anchored, floating or absolute.
    [[nodiscard]] bool isDetached() const noexcept {
        return common.anchor.has_value() || isFloating() || common.position == Position::Absolute;
    }

    // The frame of the UI the component last drew in, zero before it drew.
    [[nodiscard]] std::uint64_t getDrawnFrame() const noexcept {
        return drawnFrame;
    }

    // The transform the node draws with, which the transform handles of Lua share so tweens animate it natively.
    [[nodiscard]] const std::shared_ptr<Transform>& getTransform() const noexcept {
        return transform;
    }

    // Returns where an anchored component goes, measured for the area its anchor names, where the parent area is the bounds of its parent, or the area of the GUI for the root.
    [[nodiscard]] math::Rect2D getAnchoredBounds(LayoutContext& layout, const math::Rect2D& container);

    // A column places a child across its width with the alignment, and a row places it across its height with the row alignment.
    [[nodiscard]] Alignment getAlignment() const noexcept {
        return common.align.value_or(getDefaultAlignment());
    }
    [[nodiscard]] Alignment getRowAlignment() const noexcept {
        return common.align.value_or(getDefaultRowAlignment());
    }

    // Answers a request that is not a property, such as taking the keyboard focus.
    virtual void command(Context& context, std::string_view name, const core::Json& arguments);

    // Whether the control uses a direction itself while it has the focus, such as a slider that changes its value with left and right, so the direction does not move the focus.
    [[nodiscard]] virtual bool usesFocusDirection(FocusDirection) const noexcept {
        return false;
    }

    // Adds what the inspector shows of the node beyond what every node has, such as the view that a native view shows, as keys of the object.
    virtual void describeInspection(core::Json&) const {}

    // Describes the node to screen readers with its role, label, value, states and actions, and returns whether its kind is an element of its own. Containers leave it alone, so their children join the element around them.
    [[nodiscard]] virtual bool describeAccessibility(Context&, platform::AccessibilityElement&) const {
        return false;
    }

    [[nodiscard]] bool isListening(Notice notice) const noexcept {
        return (listening & toBit(notice)) != 0U;
    }
    void setListening(Notice notice, bool value) noexcept;

    // Hears of a picture that the node asked for while it recorded its paint, with its natural size, which is zero until it arrived, and why it failed, or null.
    void notePicture(std::string_view path, math::Vec2 size, const core::Failure* failure);

    // Tells the node whether its popup is open in this frame, which it reports once that changed. A node that stops drawing closed its popup.
    void followPopup(Context& context, bool open);

    // Whether something listens to any event of a pinch, so the node wants the two fingers of one.
    [[nodiscard]] bool isListeningToPinch() const noexcept {
        return isListening(Notice::PinchStart) || isListening(Notice::Pinch) || isListening(Notice::PinchEnd);
    }

    // Whether something listens to the keys of the clipboard, which reach the node only while the focus is on it or inside it, so a press gives it the focus.
    [[nodiscard]] bool isListeningToClipboard() const noexcept {
        return isListening(Notice::Copy) || isListening(Notice::Cut) || isListening(Notice::Paste);
    }

    // Whether drag and drop moves the node itself, which the pointer drags or on which payloads drop, unlike a kind that moves entries of its own.
    [[nodiscard]] bool isDragNode() const noexcept {
        return !hasDragEntries() && (common.draggable || !common.accepts.empty());
    }

    // Whether accept does something of its own in the node besides the press of a click, such as starting to edit a text or holding a part of a slider, so a node around it that listens to long presses leaves accept as it is there.
    [[nodiscard]] virtual bool answersAccept() const noexcept {
        return false;
    }

    // Whether a long press on what the node holds opens a menu, which then takes it before the nodes around it.
    [[nodiscard]] virtual bool opensMenu() const noexcept {
        return false;
    }

  protected:
    // The label of the item of a node that is one item itself, whose id the focus names the node by.
    static constexpr std::string_view kNodeItem = "##node";

    Component() = default;

    // A kind whose common properties start from other values, such as a slot grid that drags its entries unless the app says otherwise.
    explicit Component(CommonProperties defaults) : common(std::move(defaults)) {}

    // The common properties of a kind that moves entries of its own, which take the entries of the default type, so entries move between every such kind unless the app names other types.
    [[nodiscard]] static CommonProperties makeEntryDefaults(bool draggable);

    // The common properties of a kind whose content reads from left to right in every interface unless the app gives it another direction, such as code, the track of a sound and the time of a timeline.
    [[nodiscard]] static CommonProperties makeLeftToRightDefaults();

    // Shows a tooltip of a text by the pointer for this frame, with the surface of the theme, such as the hint of a part of rich text.
    static void showTooltip(Context& context, std::string_view text);

    // Whether the kind drags and takes entries of its own through `draggable` and `accepts`, such as the rows of a list, instead of the node.
    [[nodiscard]] virtual bool hasDragEntries() const noexcept {
        return false;
    }

    [[nodiscard]] virtual Alignment getDefaultAlignment() const noexcept {
        return Alignment::Stretch;
    }
    [[nodiscard]] virtual Alignment getDefaultRowAlignment() const noexcept {
        return Alignment::Center;
    }
    [[nodiscard]] virtual bool isFocusable() const noexcept {
        return false;
    }

    // Whether the command `focus` and `autofocus` reach the node, which a kind that is no control itself answers when it hands the focus to a part of its own, such as a splitter to its first handle, and which a node that hears the keys of the clipboard always takes.
    [[nodiscard]] virtual bool takesFocusRequests() const noexcept {
        return isFocusable() || isListeningToClipboard();
    }

    // The bounds of the control of the node that the keyboard, a gamepad, a remote or a screen reader gave a long press in this frame, which the node listens to, or nothing.
    [[nodiscard]] std::optional<math::Rect2D> findHeldControl(const Context& context) const;

    // A floating component, such as a dialog or a window, draws over everything and takes no room in the layout that holds it.
    [[nodiscard]] virtual bool isFloating() const noexcept {
        return false;
    }

    // Checks the properties against each other and works out what follows from them once the properties that the reader holds were read, such as a value that the new range of a slider keeps inside it, where the reader tells which properties changed.
    virtual void completeProperties(const PropertyReader&) {}

    // Returns the size of the node without its margin under the constraints of its content, and reports the first baseline of its text with `reportBaseline`.
    [[nodiscard]] virtual math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) = 0;

    // Returns the width that the longest value of the kind needs to show whole, for a kind that shows a value on one line and would cut it.
    [[nodiscard]] virtual float measureLeastWidth(Context&) {
        return 0.0F;
    }

    // Places the children of the node inside its bounds, which leave its margin out. A leaf has nothing to place.
    virtual void arrangeContent(LayoutContext&, const math::Rect2D&) {}

    // Runs the items of the node in its content, the bounds it was arranged in inside the padding of its style, which take the pointer, the keyboard and the focus, with `drawChildren` where its children go, and measures and paints nothing. An item that the whole box of the node presses, such as the item of a button, takes the box from `getBounds`.
    virtual void render(Context& context, const math::Rect2D& bounds) = 0;

    // Draws the children of the flow in the order of their z-index, and in their order among siblings of the same z-index.
    void drawChildren(Context& context);

    // Writes the look of the kind before any theme, class or node styles it, such as the colors and the radius of the surface of a button from the metrics and colors of the theme around the node. The style of every node holds the outline of its `focusRing` part.
    virtual void writeDefaultStyle(Context& context, ComponentStyle& style) const;

    // Records what the node paints into its draw list in the bounds of the paint context, which its children draw over unless the painter places them. The node records again only in a frame its paint changed, such as a property, its layout, the theme or a call of `invalidatePaint`.
    virtual void paint(PaintContext&, Painter&) {}

    // Records what the node paints under its paint that follows the pointer and the presses on the node and its parts, such as the fill of a hovered button, which the node records again alone when they change, so a hover records no text.
    virtual void paintHighlight(PaintContext&, Painter&) {}

    // Records the paint, or the highlight, again at the end of the frame, for a change its properties do not tell, such as a knob that slides or a spinner that turns.
    void invalidatePaint() noexcept {
        paintDirty = true;
    }
    void invalidateHighlight() noexcept {
        highlightDirty = true;
    }

    // Clears a layer of the node, such as the caret of a field, and returns it for a painter that records it again, which the node replays where its paint places the layer.
    [[nodiscard]] DrawList& beginLayer(PaintLayer layer);

    // A node that begins a window of its own, such as a dialog, replays its paint itself inside that window with `playPaint`, under its children and then over them, once it placed itself.
    [[nodiscard]] virtual bool playsOwnPaint() const noexcept {
        return false;
    }
    void playPaint(Context& context, bool beforeChildren);

    // Tells the layout where the first baseline of the text of the node lies, from the top of the size `measureContent` returns.
    void reportBaseline(float value) noexcept {
        pendingBaseline = value;
    }

    // Lays the node out again from the next frame, for a change of its own that its properties do not tell, such as text that the person typed or a section that opens, which reaches the nodes around it up to the first one whose size never follows its content.
    void invalidateLayout();

    // Runs in the first frame a component that was drawn is no longer drawn, because it or its GUI was hidden, so it lets go of what it held.
    virtual void drawingStopped(Context&) {}

    // Runs when the GUI of the component unmounts, after the component heard that it stopped drawing, so it lets go of what lasts only while its GUI is mounted, such as the view of a native view. The app may keep the GUI and mount it again.
    virtual void mountEnded(Context&) {}

    // A kind that reports presses itself, such as a touch button that follows every finger, leaves out the press, release and drag every kind reports.
    [[nodiscard]] virtual bool reportsPresses() const noexcept {
        return false;
    }

    // Builds what the node needs from the registry once its properties are applied, such as the cell templates of a collection.
    virtual void compile(const ComponentRegistry&) {}

    // Throws when a fresh node of the same kind with the properties a change would give this one does not fit what this node keeps besides its properties, such as the items of a collection, so such a change leaves the node as it was.
    virtual void checkReplacement(const Component&) const {}

    // Visits the nodes that the kind keeps besides its children, such as the cells of a collection, which read the theme, the style and the direction of the nodes around them too.
    virtual void visitHeld(const std::function<void(Component&)>&) const {}

    // Whether the node prepares itself before the GUIs draw, where Lua may run, such as a collection that binds its cells.
    [[nodiscard]] virtual bool hasPreparation() const noexcept {
        return false;
    }
    virtual void prepare(Context&) {}

    // Whether the kind makes the children of its nodes itself from their properties, such as a kind that a script adds, so a tree gives its node no children. The GUI makes them again once a property of the node changes.
    [[nodiscard]] virtual bool isComposite() const noexcept {
        return false;
    }

    // Makes the list of the trees of the children of a node of a composite kind.
    [[nodiscard]] virtual core::Json makeChildren() {
        return core::Json::array();
    }

    // Keeps what the person did to the node that its properties do not say, such as the place of its scroll, for the node that takes its place when its GUI builds it again, and takes such a state over from the node it replaces.
    virtual void saveKeptState(NodeStateStore::State&) const {}
    virtual void restoreKeptState(const NodeStateStore::State&) {}

    // Runs when the node takes over a press of the node it replaces, which may have ended since that node drew, for a kind that follows the pointer itself, such as a touch button that a finger holds.
    virtual void pressKept(const PointerState::Press&) {}

    // Runs when the node left a GUI that lives on and no other node took its press over, for a kind that told the app of a press and now tells it of the end.
    virtual void pressLost(EventQueue&) {}

    // A floating component places itself while it renders and reports that place as the rectangle it was drawn in, with the rectangle it takes without the keyboard lift.
    void setBounds(const math::Rect2D& value, const math::Rect2D& unlifted) noexcept {
        drawnBounds = value;
        unliftedBounds = unlifted;
    }

    // The visible children the layout of the component places, which leaves out anchored, floating and absolute children, as a view that allocates nothing.
    [[nodiscard]] auto getLayoutChildren() const {
        return children | std::views::filter(&Component::isPlaced) | std::views::transform(&Component::toPointer);
    }
    [[nodiscard]] bool takeFocusRequest() noexcept {
        return std::exchange(focusRequested, false);
    }

    // The cell of the root of a cell that the node draws, as an event of a node inside it names it, after the item took what the person changed in that node, or null for a cell that shows no item, such as one that waits in the pool of its type.
    [[nodiscard]] virtual const NodeEvent::Cell* nameCell(const Component&, const Component&) {
        return nullptr;
    }

    // Takes the direction the player pressed this frame while the control had the focus, for a direction it uses itself.
    [[nodiscard]] std::optional<FocusDirection> takeFocusDirection(Context& context) const;

  private:
    friend class CellTemplate;
    friend class Collection;
    friend class ComponentRegistry;
    friend class Gui;
    friend class GuiInspector;
    friend class MotionSet;
    template <typename Kind> friend class KindBuilder;

    static constexpr float kMinAspectRatio = 0.01F;
    static constexpr float kMaxAspectRatio = 100.0F;
    static constexpr int kMinZIndex = -1000000;
    static constexpr int kMaxZIndex = 1000000;
    static constexpr std::array<std::string_view, 4> kNeighborKeys{"focusLeft", "focusRight", "focusUp", "focusDown"};

    [[nodiscard]] static math::Rect2D fitAspect(const math::Rect2D& area, float ratio) noexcept;
    [[nodiscard]] static bool isPlaced(const std::unique_ptr<Component>& child) noexcept;
    [[nodiscard]] math::Rect2D getAbsoluteBounds(LayoutContext& layout, const math::Rect2D& area);
    void arrangeDetachedChildren(LayoutContext& layout, const math::Rect2D& bounds);

    // A node whose size never follows its content, such as one of a fixed size, ends the walk of a change up the tree, and the layout lays it out again in the rectangle it had.
    [[nodiscard]] bool isRelayoutBoundary() const noexcept;

    // Forgets the layout of the node and of the nodes around it up to a relayout boundary, from the node itself or, for a change of how the node sits in its parent, from its parent, and lists that boundary with its GUI.
    void markLayout(bool fromParent);
    void forgetInnerLayouts();

    void drawInOrder(Context& context, bool detached);
    void readInset(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeInset(std::string_view name) const;
    [[nodiscard]] static Component* toPointer(const std::unique_ptr<Component>& child) noexcept;
    [[nodiscard]] float getBoundedWidth(float width) const noexcept;
    [[nodiscard]] float getBoundedHeight(float height) const noexcept;
    void readAnchor(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeAnchor(std::string_view name) const;
    void readStyle(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeStyle(std::string_view name) const;
    void readBind(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeBind(std::string_view name) const;
    void readKeys(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeKeys(std::string_view name) const;
    void readActions(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeActions(std::string_view name) const;
    void readClasses(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeClasses(std::string_view name) const;
    void readAnimateLayout(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeAnimateLayout(std::string_view name) const;

    // Takes a style that `Gui::setStyle` sets, which marks the layout of the node only when a value that takes room changes.
    void setStyle(std::shared_ptr<const ComponentStyle> value);

    // Resolves the style of the node for its states and the conditions of the context, from its cache when it resolved them before, and marks what changed since the style it had: its layout, the highlight for its box and its paint for its text. A node that measures marks nothing of its layout, which it works out already.
    void updateStyle(Context& context, bool measuring);

    void markStyleReach(std::uint8_t reach, bool measuring);

    // Moves the look of the node from the one on the screen to the style it resolved, from the look it appears from when it shows for the first time, or to the look it disappears to once it left its GUI.
    void moveStyle(Context& context, const ResolvedStyle* previous, const ResolvedStyle& found, bool appears);

    // Slides the node from where it drew to where its layout put it, relative to its parent, when its parent animates the layout of its children.
    void slideFrom(LayoutContext& layout, const math::Rect2D& previous);

    // Draws the children that left the GUI and still disappear, without input or focus, and lets go of those whose motion ended.
    void drawDeparting(Context& context);
    void markTextChanged(bool layout) noexcept;

    // Forgets the resolved styles of the node, and of every node inside it for a change that they read too, such as the theme roles of a style.
    void clearStyles(bool subtree);
    void clearInnerStyles();
    [[nodiscard]] static const ResolvedStyle& getEmptyStyle() noexcept;

    void readNeighbor(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeNeighbor(std::string_view name) const;
    [[nodiscard]] static std::size_t toNeighborIndex(std::string_view key) noexcept;

    // Lets the node take a property that the inspector or a tween wrote, as a change of its GUI does.
    void settleChange(const KindDescriptor::Property& property);
    [[nodiscard]] bool pushWriting(Context& context) const;
    // Forgets the styles that a change of the themes changed, and reads the theme roles that the layers of the style of the node set again once one of them may have changed.
    void followThemes(const Context& context);
    [[nodiscard]] bool readRoles(const Context& context);
    // Pushes the theme and the roles of the node, resolves its style and pushes the roles of its text, and returns how many layers it pushed, which `popStyles` takes off.
    [[nodiscard]] int pushStyle(Context& context, bool drawing, bool measuring);
    static void popStyles(Context& context, int count);
    [[nodiscard]] int pushText(Context& context, bool drawing);
    [[nodiscard]] int popText(Context& context);
    [[nodiscard]] bool isPointerOver() const noexcept {
        return pointerState.isOver();
    }
    [[nodiscard]] static constexpr std::uint64_t toBit(Notice notice) noexcept {
        return std::uint64_t{1} << static_cast<unsigned>(notice);
    }
    [[nodiscard]] bool isListeningToPointer() const noexcept {
        return isListeningToPinch() || (listening & (toBit(Notice::Hover) | toBit(Notice::Move) | toBit(Notice::Press) | toBit(Notice::Release) | toBit(Notice::LongPress) | toBit(Notice::Swipe) | toBit(Notice::Drag) | toBit(Notice::Scroll))) != 0U;
    }
    void readAccepts(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeAccepts(std::string_view name) const;
    [[nodiscard]] std::optional<math::Vec2> followDrag(Context& context);
    void followDrop(Context& context, const math::Rect2D& bounds);

    // Remembers what left the node until it is back or taken, and reports the end of its way once.
    void followDeparture(Context& context);

    // Returns the end of the way of what left the node, or nothing once it was told.
    [[nodiscard]] std::optional<DragEnded> tellDragEnd();

    // Ends the way of what left a node that stops drawing or leaves its GUI, which the caller reports.
    [[nodiscard]] std::optional<DragEnded> endDeparture();
    void reportPointer(Context& context);
    void reportPress(Context& context, bool over);

    // Reports a pointer that rested on the node, or accept, the menu key or a screen reader that gave a control of the node a long press.
    void reportLongPress(Context& context);

    // Reports the two fingers that pinch the node, whose drag it keeps from the areas around it, and the end of the pinch.
    void reportPinch(Context& context);
    void endPinch(Context& context, bool cancelled);

    // Reports that the node came into the view of the areas around it or left it.
    void reportView(Context& context, bool shown);

    // Reports a press that ended as a swipe.
    void reportSwipe(Context& context);

    // Whether the node takes the focus itself so the keyboard, gamepads, remotes and screen readers reach the long press or the keys of the clipboard it listens to: it is no control and no touch control, and nothing inside it took the focus in the frame.
    [[nodiscard]] bool focusesForItsEvents(const FocusNavigator& focus, std::size_t firstTarget) const;

    [[nodiscard]] static std::string_view getButtonName(int button);
    [[nodiscard]] static PointerReading readPointer(const PointerFrame& pointer) noexcept;
    void reportFocus(Context& context, FocusNavigator::Notice notice);

    // Reports the pictures that the paint of the node asked for and that arrived or failed since it told them, and forgets those that a whole paint asked for no more.
    void reportPictures(Context& context, bool repainted);
    [[nodiscard]] bool isListeningToPictures() const noexcept {
        return (listening & (toBit(Notice::Load) | toBit(Notice::Fail))) != 0U;
    }

    // Reports the place that the layout gave the node once it differs from the one that the node told before.
    void reportLayout(Context& context);
    void drawTooltip(Context& context);

    void renderPainted(Context& context, const math::Rect2D& bounds);

    // Whether the node drew in the last frame, for the time between the start of a frame and its drawing.
    [[nodiscard]] bool drewLast(const Context& context) const noexcept;

    // Moves the bounds that the node reports from where it was arranged to where it is now, by the scroll and the keyboard lift that it last drew with.
    void moveAhead(Context& context, const math::Rect2D& arranged);

    // Empties the bounds of the nodes that drew in the last frame and that the pass ahead of this one gave no place, besides a window, which places itself.
    void forgetUnplaced(const Context& context);

    // Whether what the node and the nodes inside it draw lies over itself, where an opacity below 1 draws them as one group, since a plain opacity on each draw would show the lower ones through the upper ones.
    [[nodiscard]] bool drawsOverlapping() const noexcept;
    [[nodiscard]] math::Rect2D getPlacedArea() const noexcept;

    // Updates the effects of the node in place for the bounds it draws in, hands them to the backend and returns their place among the effects of the frame.
    std::size_t pushEffect(Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& own, std::optional<float> groupOpacity);
    void noticeStoppedDrawing(Context& context);
    void stopDrawing(Context& context);

    // Tells the node and the nodes inside it that their GUI unmounted, which comes between two frames, when the nodes that drew in the last one did not hear yet that they stop.
    void endMount(Context& context);
    void describeDrawnElements(Context& context, const math::Rect2D& bounds);
    void recordPaint(Context& context);
    [[nodiscard]] math::Rect2D getPaintArea() const noexcept;
    [[nodiscard]] bool isRepaintDue(const Context& context) const noexcept;
    void recordFocusRing(Context& context, bool repainting);

    // The states that only the highlight and the focus ring of a node show.
    [[nodiscard]] static InteractionState getSteadyState(InteractionState state) noexcept;
    void requestFocus(Context& context);
    void dropFocusRequests() noexcept;
    void commitInteraction(Context& context, std::size_t firstTarget);

    // Marks what changed, where a change of layout repaints and a change of style or of the children lays out again, and lists the node as changed in its GUI the first time.
    void invalidate(Invalidation what);

    // The registry and the nodes of a kind share its description, so a kind that leaves while its nodes still show stays described until the last one goes.
    std::shared_ptr<const KindDescriptor> kindDescriptor;
    std::string id;
    CommonProperties common;
    std::vector<std::unique_ptr<Component>> children;

    // The node that holds this one, which is null for the root of a GUI and of a collection cell.
    Component* parent = nullptr;
    math::Rect2D drawnBounds;
    math::Rect2D unliftedBounds;

    // The effects of the node, made the first time they draw and kept, so the effects of a node allocate only once.
    std::shared_ptr<NodeEffect> effect;

    // What the layout keeps of the node, the bounds it was arranged in and the baseline of its last measure, and the baseline that its content reports while it measures.
    LayoutCache layoutCache;
    math::Rect2D layoutBounds;
    std::optional<float> baseline;
    float leastWidth = 0.0F;

    // The least width of a node whose text the text scale makes larger, which widens a width of the app as far as its room goes, or zero at the size that the theme gives the text.
    float grownWidth = 0.0F;
    std::optional<float> pendingBaseline;

    // The storage of the keys that an apply uses, which every apply reuses and leaves empty.
    std::vector<std::string_view> appliedKeys;

    // The relayout roots of the GUI that holds the node, which a boundary joins once until its GUI lays it out.
    std::vector<NodeHandle>* relayoutRoots = nullptr;
    bool relayoutListed = false;
    std::shared_ptr<Transform> transform = std::make_shared<Transform>();
    ItemStack::Id drawId = 0;

    // Names the items of the node, so a node that its GUI builds again keeps the state of its items: its id, or its kind and its place among its siblings, and in the template of a collection cell its place in the template, so the items follow the item the cell shows.
    NodeKey key;
    NodeHandle handle;

    // The node table that handed out the handle, which the node gives the handle back to as it goes, since a node of a collection cell takes its handle as it first draws and leaves with its cell.
    NodeTable* nodeTable = nullptr;

    // The collection that draws the node as the root of one of its cells. The cell lays out on its own, so the collection is no parent of it.
    Component* cellHolder = nullptr;

    // Where the events of the nodes of the GUI that holds the node wait, which a node of a collection cell finds through its collection.
    EventQueue* guiEvents = nullptr;

    // The changed nodes of the GUI that holds the node, which a node joins once while it is marked.
    std::vector<NodeHandle>* changedNodes = nullptr;

    // The model of the GUI that holds the node, whose fields the node binds.
    const std::shared_ptr<Model>* guiModel = nullptr;

    // Whether a property changed through its type since the GUI last made the children of the node, which a composite kind makes again.
    bool childrenStale = false;
    Invalidation invalidation;
    InteractionState interaction;
    InteractionState pendingInteraction;
    PointerState pointerState;

    // The focus ring of the node in the coordinates of its layout.
    struct FocusRing {
        math::Rect2D bounds;
        float radius = 0.0F;
        bool clipped = false;
        std::shared_ptr<const graphics2d::PolygonShape2D> polygon{};

        friend bool operator==(const FocusRing&, const FocusRing&) = default;
    };

    static constexpr std::size_t kPaintLayerCount = 4;

    // What the node paints and its layers, which the frame that replays them keeps alive, so a node that goes away before the frame renders, such as one whose GUI a script unmounts while it draws, leaves its paint to that frame.
    struct PaintStore {
        DrawList content;
        std::array<DrawList, kPaintLayerCount> layers;
    };

    std::shared_ptr<PaintStore> paintStore = std::make_shared<PaintStore>();

    // Lets go of the pictures of the paint, which a node that no longer draws would keep on the GPU, and records the paint again once the node draws.
    void releasePictures() noexcept;

    // The rectangle in the coordinates of the layout that the paint of the node records in, which starts at the place of its layout and takes the size the node drew in, and the paint revision of the context it recorded at.
    math::Rect2D paintBounds;
    std::uint64_t paintRevision = 0;
    std::uint64_t paintRecords = 0;

    // The magnitude of the scale of the transforms the node last drew at and of those it recorded its paint at, which its pictures rasterize for when they read it.
    math::Vec2 drawnScale{1.0F, 1.0F};
    math::Vec2 paintedScale{1.0F, 1.0F};
    bool paintReadsScale = false;
    std::uint64_t partSignature = core::Fnv1a<std::uint64_t>::kOffsetBasis;
    core::Fnv1a<std::uint64_t> pendingPartSignature;
    std::optional<FocusRing> focusRing;
    std::optional<FocusRing> pendingFocusRing;
    bool paintDirty = true;
    bool highlightDirty = true;

    // The polygon of the transform that the box of the node was recorded with.
    std::shared_ptr<const graphics2d::PolygonShape2D> recordedPolygon;

    // The resolved styles of the node, made the first time it resolves, the one it draws with, the key it was resolved for and the roles of its text that the node pushed while it draws.
    std::unique_ptr<StyleCache> styleCache;
    const ResolvedStyle* resolvedStyle = nullptr;
    StyleKey styleKey;

    // The revisions of the theme use of the kind and of the classes of the themes that the resolved styles of the node follow.
    std::uint64_t themeRevision = 0;
    std::uint64_t classRevision = 0;
    std::shared_ptr<const Style> pushedText;

    // The place of the node in the template of a collection cell.
    int identity = -1;
    std::uint64_t drawnFrame = 0;

    // The frame whose pass ahead of the drawing last moved the bounds.
    std::uint64_t aheadFrame = 0;

    // Whether the node drew and did not hear yet that it stopped drawing.
    bool drawsNow = false;
    double hoverStarted = -1.0;
    std::uint64_t listening = 0;

    // Whether the popup of the node was open in the last frame.
    bool popupOpen = false;

    // Whether a part of the node showed inside the clip of the areas around it in the last frame, for a node that listens to it.
    bool inView = false;

    // A picture that a node with a listener shows: its state as the paint last found it and whether the node still has to tell it.
    struct Picture {
        std::string path;
        math::Vec2 size;
        std::string code;
        std::string message;
        bool untold = false;
        bool shown = true;
    };

    std::vector<Picture> pictures;

    // The place that the node last told its listeners, which it keeps while it listens to its layout.
    std::unique_ptr<math::Rect2D> toldLayout;

    // The pinch on a node that listens to one, while two fingers hold it.
    std::unique_ptr<input::PinchMotion> pinch;

    // Whether a payload that the node accepts lay over it in the last frame.
    bool dragOver = false;

    // The entry that drag and drop takes away from the node, with the drag of the UI, which holds the node until then, and whether the node told its end.
    struct Departure {
        DragSession* drag = nullptr;
        std::string item;
        bool told = false;
    };

    std::unique_ptr<Departure> departure;

    // The elements that the app describes for what the node draws itself, made the first time it describes some.
    std::shared_ptr<DrawnElements> drawnElements;

    // The mouse button that pressed the node while the node listens to presses, until it lets go.
    std::optional<int> pressedButton;
    bool hovered = false;

    // Whether the node told that it joined its GUI, which it tells once.
    bool mountReported = false;
    bool focusRequested = false;
    std::uint64_t focusRequestPresses = 0;

    // The motion of the GUI that holds the node with the slot of the node while it moves, and the look on the screen while its style moves.
    MotionSet* motions = nullptr;
    std::uint32_t motionSlot = std::numeric_limits<std::uint32_t>::max();
    const ResolvedStyle* shownStyle = nullptr;

    // The children that left the GUI and disappear, and whether the style of the node gives it a look to disappear to.
    std::vector<std::unique_ptr<Component>> departing;
    bool disappears = false;
    bool leaving = false;
    bool departureStarted = false;

    // Where the node of the same key drew before its GUI built it again, which it slides from, and the place the node had at the start of its arrange, which its children slide relative to.
    std::optional<math::Rect2D> handedBounds;
    math::Vec2 arrangedFrom{};
    core::LifetimeSource lifetime;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Component::Position> : EnumTable<haylen::ui::Component::Position> {
    static constexpr std::array<Entry, 2> kNames{{
        {"relative", Value::Relative},
        {"absolute", Value::Absolute},
    }};
};

template <> struct EnumNames<haylen::ui::Component::Overflow> : EnumTable<haylen::ui::Component::Overflow> {
    static constexpr std::array<Entry, 2> kNames{{
        {"visible", Value::Visible},
        {"clip", Value::Clip},
    }};
};

template <> struct EnumNames<haylen::ui::Component::Pointer> : EnumTable<haylen::ui::Component::Pointer> {
    static constexpr std::array<Entry, 2> kNames{{
        {"auto", Value::Auto},
        {"none", Value::None},
    }};
};

template <> struct EnumNames<ui::Component::Direction> : EnumTable<ui::Component::Direction> {
    static constexpr std::array<Entry, 3> kNames{{{"inherit", Value::Inherit}, {"leftToRight", Value::LeftToRight}, {"rightToLeft", Value::RightToLeft}}};
};

template <> struct EnumNames<ui::Component::Swiped::Direction> : EnumTable<ui::Component::Swiped::Direction> {
    static constexpr std::array<Entry, 4> kNames{{{"left", Value::Left}, {"right", Value::Right}, {"up", Value::Up}, {"down", Value::Down}}};
};

template <> struct EnumNames<ui::Component::Notice> : EnumTable<ui::Component::Notice> {
    static constexpr std::array<Entry, 42> kNames{{{"mount", Value::Mount}, {"unmount", Value::Unmount}, {"show", Value::Show}, {"hide", Value::Hide}, {"hover", Value::Hover}, {"move", Value::Move}, {"press", Value::Press}, {"release", Value::Release}, {"longPress", Value::LongPress}, {"drag", Value::Drag}, {"scroll", Value::Scroll}, {"key", Value::Key}, {"action", Value::Action}, {"dragStart", Value::DragStart}, {"dragEnter", Value::DragEnter}, {"dragOver", Value::DragOver}, {"dragLeave", Value::DragLeave}, {"drop", Value::Drop}, {"dragEnd", Value::DragEnd}, {"scrollStart", Value::ScrollStart}, {"offsetChange", Value::OffsetChange}, {"scrollEnd", Value::ScrollEnd}, {"pinchStart", Value::PinchStart}, {"pinch", Value::Pinch}, {"pinchEnd", Value::PinchEnd}, {"swipe", Value::Swipe}, {"open", Value::Open}, {"close", Value::Close}, {"enterView", Value::EnterView}, {"leaveView", Value::LeaveView}, {"layout", Value::Layout}, {"transitionEnd", Value::TransitionEnd}, {"selectionChange", Value::SelectionChange}, {"copy", Value::Copy}, {"cut", Value::Cut}, {"paste", Value::Paste}, {"filesEnter", Value::FilesEnter}, {"filesOver", Value::FilesOver}, {"filesLeave", Value::FilesLeave}, {"filesDrop", Value::FilesDrop}, {"load", Value::Load}, {"fail", Value::Fail}}};
};

} // namespace haylen::core
