#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Anchor.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/FocusWrap.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/NodeKey.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/TextValue.hpp"
#include "haylen/ui/Transform.hpp"

namespace haylen::ui {

class ComponentRegistry;
template <typename Kind> class KindBuilder;
class Context;

// A node of a retained tree. Its kind describes its properties, which arrive as JSON or Lua tables and which the inspector and tweens reach by name, and the node measures, draws and reports its events on its own. Sizes are in design units.
class Component {
  public:
    // The names of the alignments, which nodes and their children take.
    static constexpr std::array<std::pair<std::string_view, Alignment>, 4> kAlignments{{
        {"start", Alignment::Start},
        {"center", Alignment::Center},
        {"end", Alignment::End},
        {"stretch", Alignment::Stretch},
    }};

    struct CommonProperties {
        static constexpr float kUnbounded = std::numeric_limits<float>::max();

        bool visible = true;
        bool enabled = true;
        TextValue tooltip;
        float grow = 0.0F;
        std::optional<float> width;
        std::optional<float> height;

        // The width divided by the height, which the node keeps whatever room its parent gives it.
        std::optional<float> aspectRatio;
        float minWidth = 0.0F;
        float maxWidth = kUnbounded;
        float minHeight = 0.0F;
        float maxHeight = kUnbounded;
        std::optional<Alignment> align;
        std::optional<Anchor> anchor;
        Anchor::Area anchorArea = Anchor::Area::Safe;
        math::Insets margin;
        bool focusable = true;
        bool autofocus = false;
        bool focusScope = false;
        FocusWrap focusWrap = FocusWrap::None;

        // Whether the focus ring shows around the node and its children, so an app can draw the focus itself.
        bool focusRing = true;

        // The node ids the focus moves to from this node, in the order of `FocusDirection`, where an empty id leaves the choice to the search.
        std::array<std::string, 4> focusNeighbors;

        // The direction and language of the node and its children, which inherit those of the node around them when unset.
        std::optional<text::Direction> direction;
        std::string language;

        // The registered theme and the style the node and its children read their colors, metrics, fonts and surfaces from, on top of the theme around them.
        std::string theme;
        std::shared_ptr<const Style> style;

        // The shape of the mouse cursor while it is over the node.
        std::optional<platform::Window::Cursor> cursor;

        // What screen readers say of the node instead of what its kind describes, and whether they leave the node and its children out.
        TextValue accessibilityLabel;
        TextValue accessibilityHint;
        std::optional<platform::AccessibilityElement::Role> accessibilityRole;
        bool accessibilityHidden = false;
    };

    // The events every kind reports, each only for the nodes that listen to it, since telling them apart costs a check every frame.
    enum class Notice : std::uint8_t {
        Mount,
        Unmount,
        Show,
        Hide,
        Hover,
        Press,
        Release,
        Drag,
        Scroll,
    };

    static constexpr std::array<std::string_view, 9> kNoticeNames{"mount", "unmount", "show", "hide", "hover", "press", "release", "drag", "scroll"};

    // The events every kind reports while its node listens to them, which Lua hears by the names of `kNoticeNames`.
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
    struct Hovered {
        static constexpr std::string_view kName = "hover";

        bool hovered = false;

        static void describe(core::TypeBuilder<Hovered>& type) {
            type.name("ComponentHovered").category(core::TypeDescriptor::Category::Event).field<&Hovered::hovered>("hovered");
        }
    };

    // The press of a mouse button over the node, where the point is in design units and the button is a name such as `left`.
    struct Pressed {
        static constexpr std::string_view kName = "press";

        float x = 0.0F;
        float y = 0.0F;
        std::string button;

        static void describe(core::TypeBuilder<Pressed>& type) {
            type.name("ComponentPressed").category(core::TypeDescriptor::Category::Event).field<&Pressed::x>("x").field<&Pressed::y>("y").field<&Pressed::button>("button");
        }
    };

    // The release of the button that pressed the node, wherever the pointer is, and whether it was over the node.
    struct Released {
        static constexpr std::string_view kName = "release";

        float x = 0.0F;
        float y = 0.0F;
        std::string button;
        bool inside = false;

        static void describe(core::TypeBuilder<Released>& type) {
            type.name("ComponentReleased").category(core::TypeDescriptor::Category::Event).field<&Released::x>("x").field<&Released::y>("y").field<&Released::button>("button").field<&Released::inside>("inside");
        }
    };
    struct Dragged {
        static constexpr std::string_view kName = "drag";

        float x = 0.0F;
        float y = 0.0F;
        float deltaX = 0.0F;
        float deltaY = 0.0F;
        std::string button;

        static void describe(core::TypeBuilder<Dragged>& type) {
            type.name("ComponentDragged").category(core::TypeDescriptor::Category::Event).field<&Dragged::x>("x").field<&Dragged::y>("y").field<&Dragged::deltaX>("deltaX").field<&Dragged::deltaY>("deltaY").field<&Dragged::button>("button");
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

    // The cancel of the player, such as Escape or the east button of a gamepad, inside the focus scope or the GUI whose root the node is.
    struct Cancelled {
        static constexpr std::string_view kName = "cancel";

        static void describe(core::TypeBuilder<Cancelled>& type) {
            type.name("ComponentCancelled").category(core::TypeDescriptor::Category::Event);
        }
    };

    // The child limit of kinds that take any number of children.
    static constexpr std::size_t kUnlimitedChildren = std::numeric_limits<std::size_t>::max();

    virtual ~Component() = default;

    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;

    // Returns where an extent of the given size starts when an alignment places it in the available span.
    [[nodiscard]] static float align(Alignment alignment, float start, float available, float size) noexcept;
    [[nodiscard]] static std::optional<Notice> noticeFromName(std::string_view name) noexcept;

    // Describes the properties that every kind shares, such as `visible` and `margin`.
    static void describe(KindBuilder<Component>& builder);

    // The name of the kind of the node, such as `slider`.
    [[nodiscard]] std::string_view getKind() const noexcept {
        return kindDescriptor->getName();
    }

    // The description of the kind of the node, which the registry that made the node holds.
    [[nodiscard]] const KindDescriptor& getKindDescriptor() const noexcept {
        return *kindDescriptor;
    }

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

    // The handle of the node in the table of its GUI, null while the node belongs to no GUI, such as a node of a collection cell.
    [[nodiscard]] NodeHandle getHandle() const noexcept {
        return handle;
    }

    // The key that names the node and its ImGui items, which a node that its GUI builds again in the same place takes too.
    [[nodiscard]] NodeKey getKey() const noexcept {
        return key;
    }

    // The states of the node as it last drew, which its kind and the parts it draws set.
    [[nodiscard]] const InteractionState& getInteraction() const noexcept {
        return interaction;
    }

    // Sets a state of the node for the frame it draws, such as a part that the pointer is over, which marks its paint once the state differs from the last frame.
    void addInteraction(InteractionState::State state) noexcept {
        pendingInteraction.set(state, true);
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

    // Measures the node with its margin, which a parent places around it, so the size includes the margin.
    [[nodiscard]] math::Vec2 measure(Context& context, float availableWidth);

    // Draws the node inside the rectangle its parent gives it, less its margin.
    void draw(Context& context, const math::Rect& layout);

    // Keeps a length its parent offers along one axis, margin included, within the fixed size or the minimum and maximum sizes of the node.
    [[nodiscard]] float clampWidth(float outer) const noexcept;
    [[nodiscard]] float clampHeight(float outer) const noexcept;

    // Keeps the length a growing node reaches within its minimum and maximum sizes, margin included, while its fixed size does not hold it back, so a node with `grow` and a height of 0 takes the room the others leave.
    [[nodiscard]] float boundWidth(float outer) const noexcept;
    [[nodiscard]] float boundHeight(float outer) const noexcept;

    // The rectangle the component was last drawn in, in UI coordinates.
    [[nodiscard]] const math::Rect& getBounds() const noexcept {
        return drawnBounds;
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
    [[nodiscard]] math::Rect getAnchoredBounds(Context& context, const math::Rect& parent);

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

    // Describes the node to screen readers with its role, label, value, states and actions, and returns whether its kind is an element of its own. Containers leave it alone, so their children join the element around them.
    [[nodiscard]] virtual bool describeAccessibility(Context&, platform::AccessibilityElement&) const {
        return false;
    }

    [[nodiscard]] bool isListening(Notice notice) const noexcept {
        return (listening & toBit(notice)) != 0U;
    }
    void setListening(Notice notice, bool value) noexcept;

    // Reshapes the vertices that the window being drawn took since the vertex count, and every child window that began inside it since the window count, such as scroll areas, or the GUIs behind a sheet.
    static void reshapeSince(int firstVertex, int firstWindow, const Transform& shape, math::Vec2 center);

  protected:
    Component() = default;

    // Scales the vertices drawn into the list since the first one around the center and multiplies their colors by the tint and the opacity, and scales the clip rectangles of its commands too for the list of a child window, which the node drew whole.
    static void reshape(ImDrawList& list, int firstVertex, const Transform& shape, math::Vec2 center, bool clips);

    [[nodiscard]] virtual Alignment getDefaultAlignment() const noexcept {
        return Alignment::Stretch;
    }
    [[nodiscard]] virtual Alignment getDefaultRowAlignment() const noexcept {
        return Alignment::Center;
    }
    [[nodiscard]] virtual bool isFocusable() const noexcept {
        return false;
    }

    // A floating component, such as a dialog or a window, draws over everything and takes no room in the layout that holds it.
    [[nodiscard]] virtual bool isFloating() const noexcept {
        return false;
    }

    // Checks the properties against each other and works out what follows from them once the properties that the reader holds were read, such as a value that the new range of a slider keeps inside it, where the reader tells which properties changed.
    virtual void completeProperties(const PropertyReader&) {}
    [[nodiscard]] virtual math::Vec2 measureContent(Context& context, float availableWidth) = 0;
    virtual void render(Context& context, const math::Rect& bounds) = 0;

    // Runs in the first frame a component that was drawn is no longer drawn, because it or its GUI was hidden, so it lets go of what it held.
    virtual void drawingStopped(Context&) {}

    // A kind that reports presses itself, such as a touch button that follows every finger, leaves out the press, release and drag every kind reports.
    [[nodiscard]] virtual bool reportsPresses() const noexcept {
        return false;
    }

    // Builds what the node needs from the registry once its properties are applied, such as the cell templates of a collection.
    virtual void compile(const ComponentRegistry&) {}

    // Throws when a fresh node of the same kind with the properties a change would give this one does not fit what this node keeps besides its properties, such as the items of a collection, so such a change leaves the node as it was.
    virtual void checkReplacement(const Component&) const {}

    // Whether the node prepares itself before the GUIs draw, where Lua may run, such as a collection that binds its cells.
    [[nodiscard]] virtual bool hasPreparation() const noexcept {
        return false;
    }
    virtual void prepare(Context&) {}

    // Keeps what the person did to the node that its properties do not say, such as the place of its scroll, for the node that takes its place when its GUI builds it again, and takes such a state over from the node it replaces.
    virtual void saveKeptState(NodeStateStore::State&) const {}
    virtual void restoreKeptState(const NodeStateStore::State&) {}

    // A floating component places itself while it renders and reports that place as the rectangle it was drawn in.
    void setBounds(const math::Rect& value) noexcept {
        drawnBounds = value;
    }

    // The visible children the layout of the component places, which leaves out anchored and floating children, as a view that allocates nothing.
    [[nodiscard]] auto getLayoutChildren() const {
        return children | std::views::filter(&Component::isPlaced) | std::views::transform(&Component::toPointer);
    }
    [[nodiscard]] bool takeFocusRequest() noexcept {
        return std::exchange(focusRequested, false);
    }

    // Takes the direction the player pressed this frame while the control had the focus, for a direction it uses itself.
    [[nodiscard]] std::optional<FocusDirection> takeFocusDirection(Context& context) const;

  private:
    friend class CellTemplate;
    friend class Collection;
    friend class ComponentRegistry;
    friend class Gui;
    template <typename Kind> friend class KindBuilder;

    static constexpr float kMinAspectRatio = 0.01F;
    static constexpr float kMaxAspectRatio = 100.0F;
    static constexpr std::array<std::pair<std::string_view, Anchor::Area>, 3> kAnchorAreas{{
        {"safe", Anchor::Area::Safe},
        {"screen", Anchor::Area::Screen},
        {"parent", Anchor::Area::Parent},
    }};
    static constexpr std::array<std::pair<std::string_view, FocusWrap>, 4> kFocusWraps{{
        {"none", FocusWrap::None},
        {"horizontal", FocusWrap::Horizontal},
        {"vertical", FocusWrap::Vertical},
        {"both", FocusWrap::Both},
    }};
    static constexpr std::array<std::string_view, 4> kNeighborKeys{"focusLeft", "focusRight", "focusUp", "focusDown"};
    static constexpr std::array<std::pair<std::string_view, std::optional<text::Direction>>, 3> kDirections{{
        {"inherit", std::nullopt},
        {"leftToRight", text::Direction::LeftToRight},
        {"rightToLeft", text::Direction::RightToLeft},
    }};

    [[nodiscard]] static math::Rect fitAspect(const math::Rect& area, float ratio) noexcept;
    [[nodiscard]] static bool isPlaced(const std::unique_ptr<Component>& child) noexcept;
    [[nodiscard]] static Component* toPointer(const std::unique_ptr<Component>& child) noexcept;
    [[nodiscard]] float getBoundedWidth(float width) const noexcept;
    [[nodiscard]] float getBoundedHeight(float height) const noexcept;
    void readAnchor(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeAnchor(std::string_view name) const;
    void readStyle(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeStyle(std::string_view name) const;
    void readNeighbor(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeNeighbor(std::string_view name) const;
    [[nodiscard]] static std::size_t toNeighborIndex(std::string_view key) noexcept;

    // Lets the node take a property that the inspector or a tween wrote, as a change of its GUI does.
    void settleChange(const KindDescriptor::Property& property);
    [[nodiscard]] bool pushWriting(Context& context) const;
    [[nodiscard]] bool pushStyle(Context& context, bool drawing) const;
    [[nodiscard]] static bool isPointerOver(const math::Rect& bounds);
    [[nodiscard]] static constexpr std::uint16_t toBit(Notice notice) noexcept {
        return static_cast<std::uint16_t>(1U << static_cast<unsigned>(notice));
    }
    [[nodiscard]] bool isListeningToPointer() const noexcept {
        return (listening & (toBit(Notice::Hover) | toBit(Notice::Press) | toBit(Notice::Release) | toBit(Notice::Drag) | toBit(Notice::Scroll))) != 0U;
    }
    void reportPointer(Context& context, const math::Rect& bounds);
    void reportPress(Context& context, bool over);
    [[nodiscard]] static std::string_view getButtonName(int button);
    void reportFocus(Context& context, FocusNavigator::Notice notice);
    void drawTooltip(Context& context, const math::Rect& bounds);

    void renderReshaped(Context& context, const math::Rect& bounds);
    void drawDetachedChildren(Context& context, const math::Rect& bounds);
    void noticeStoppedDrawing(Context& context);
    void requestFocus(Context& context);
    void commitInteraction(Context& context, std::size_t firstTarget);

    // Marks what changed, where a change of layout repaints and a change of style or of the children lays out again, and lists the node as changed in its GUI the first time.
    void invalidate(Invalidation what);

    const KindDescriptor* kindDescriptor = nullptr;
    std::string id;
    CommonProperties common;
    std::vector<std::unique_ptr<Component>> children;
    math::Rect drawnBounds;
    std::shared_ptr<Transform> transform = std::make_shared<Transform>();
    ImGuiID drawId = 0;

    // Names the ImGui items of the node, so a node that its GUI builds again keeps the state of its items: its id, or its kind and its place among its siblings, and in the template of a collection cell its place in the template, so the items follow the item the cell shows.
    NodeKey key;
    NodeHandle handle;

    // The changed nodes of the GUI that holds the node, which a node joins once while it is marked.
    std::vector<NodeHandle>* changedNodes = nullptr;
    Invalidation invalidation;
    InteractionState interaction;
    InteractionState pendingInteraction;

    // The place of the node in the template of a collection cell.
    int identity = -1;
    std::uint64_t measuredFrame = 0;
    std::uint64_t drawnFrame = 0;
    float measuredWidth = -1.0F;
    math::Vec2 measuredSize;
    double hoverStarted = -1.0;
    std::uint16_t listening = 0;

    // The mouse button that pressed the node while the node listens to presses, until it lets go.
    std::optional<int> pressedButton;
    bool hovered = false;

    // Whether the node told that it joined its GUI, which it tells once.
    bool mountReported = false;
    bool focusRequested = false;
    std::uint64_t focusRequestPresses = 0;
    core::LifetimeSource lifetime;
};

} // namespace haylen::ui
