#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/GuiAnchor.hpp"
#include "haylen/ui/GuiHandover.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/NodeHandle.hpp"
#include "haylen/ui/NodeKey.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "haylen/ui/NodeTable.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/DrawnElements.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/layout/LayoutEnvironment.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

class Collection;
class ComponentRegistry;
class Context;
class Model;
class MotionSet;

// A tree of components that the UI mounts. A node is an object with `kind`, an optional `id`, `children` and its properties, and ids are unique within the GUI. Events wait in a queue until the owner takes them. The stop of the UI ends every GUI that still lives, mounted or not, so its nodes never outlive the kinds that made them, and every call on an ended GUI but `isEnded` throws `std::logic_error`.
class Gui final {
  public:
    // Hands over an event at once, for the unmount of nodes that leave, whose handlers end with them.
    using Delivery = std::function<void(Gui&, const NodeEvent&)>;

    static constexpr std::size_t kMaxDepth = 64;
    static constexpr std::size_t kMaxNodes = 20000;

    Gui(const ComponentRegistry& componentRegistry, const core::Json& tree, Placement where = Placement::Safe);
    ~Gui();

    Gui(const Gui&) = delete;
    Gui& operator=(const Gui&) = delete;

    // Destroys the nodes of the GUI and lets go of its model and its anchor, as the UI does with every GUI when it stops.
    void end();
    [[nodiscard]] bool isEnded() const noexcept {
        return root == nullptr;
    }

    // Throws `std::logic_error` once the GUI ended.
    void checkLiving() const {
        if (isEnded()) {
            failEnded();
        }
    }

    [[nodiscard]] Component& getRoot() {
        checkLiving();
        return *root;
    }
    [[nodiscard]] const Component& getRoot() const {
        checkLiving();
        return *root;
    }
    [[nodiscard]] Component* find(std::string_view id) const;

    // The ids of the nodes that left the GUI and still move to the look that their style disappears to, whose end they then report as their last event. The texts live as long as the nodes.
    [[nodiscard]] std::set<std::string_view> getDisappearing() const;

    // The node of a handle, or nothing once the node left the GUI.
    [[nodiscard]] Component* findNode(NodeHandle handle) const {
        checkLiving();
        return nodes.find(handle);
    }

    // The nodes that changed since the GUI last began to draw, each once, with what changed in their `Component::getInvalidation`.
    [[nodiscard]] std::span<const NodeHandle> getChangedNodes() const {
        checkLiving();
        return changedNodes;
    }

    // Returns the collection with the id, and throws for an unknown id or a node of another kind.
    [[nodiscard]] Collection& getCollection(std::string_view id) const;

    // Keeps what the person did to the nodes for a GUI that a hot reload builds in the place of this one, and takes over what the person did to the nodes of the same keys in the GUI that this one replaces, the focus included.
    [[nodiscard]] GuiHandover::Kept saveHandover() const;
    void takeHandover(Context& context, GuiHandover::Kept& kept);

    // Returns the current value of every property of a node, which reads back into the same node, or nothing for an unknown id.
    [[nodiscard]] std::optional<core::Json> getProperties(std::string_view id) const;
    [[nodiscard]] Placement getPlacement() const {
        checkLiving();
        return placement;
    }

    // Changes the given properties of a node, leaves the others as they are and marks only what the changed properties invalidate.
    void set(std::string_view id, const core::Json& changes);

    // Sets the style of a node, which marks its layout only when a value that takes room changes, such as a padding or a border width, and its paint otherwise. Throws for an unknown id or a part that the kind of the node does not name.
    void setStyle(std::string_view id, ComponentStyle style);

    // Sets the style of a node from a table of style values, parts and blocks of states and conditions, as its property `style` reads it.
    void setStyle(std::string_view id, const core::Json& style);

    // Replaces the children of a node with new trees, checking every id before anything changes. A new node that takes the key of a node that leaves takes over what the person did to it, such as the place of its scroll. Returns the ids of the nodes that left, without those that a new node took.
    std::vector<std::string> replaceChildren(std::string_view id, const core::Json& trees);

    void command(Context& context, std::string_view id, std::string_view name, const core::Json& arguments);

    // Describes to screen readers the elements of what a node draws itself, as `Component::describeElements` does. Throws `std::invalid_argument` for an id that no node has.
    void describeElements(std::string_view id, std::vector<DrawnElements::Element> elements);

    // Makes the node report one of the events every kind reports, such as its presses, or stop reporting it.
    void listen(std::string_view id, Component::Notice notice, bool value);

    // The UI plugin attaches a GUI it mounts, whose nodes then report that they joined it the next time it draws, and detaches it when it unmounts with the context it drew with. Its nodes then stop drawing and let go of what they hold only while their GUI is mounted, and it returns their unmount events for the plugin to deliver at once.
    void attach(Delivery handler);
    [[nodiscard]] EventQueue detach(Context& context);

    // Lets the nodes that prepare themselves do it before the GUIs draw, such as collections that bind their cells and run their binders. Meanwhile the GUI refuses to replace nodes or to unmount.
    void prepare(Context& context);

    // Throws while the GUI walks its nodes, as it prepares, lays out or draws them or its composite nodes make their children, when it can neither replace nodes nor unmount.
    void checkNotWalked() const;

    // Makes the children of composite nodes that wait for it and gives the nodes the fields of the model that changed, which `prepare` does too.
    void takeChanges();

    // Lays a GUI that drew in the last frame out again before the frame draws, in the area and the pose it draws in, when what its whole layout depends on changed, so the bounds of its nodes already lie where this frame draws them. A node that gets no place any more has empty bounds.
    void layoutAhead(Context& context, const math::Rect2D& area, const Transform& pose = {});

    // Draws the GUI laid out in the area moved by the offset of the pose, scaled around its center, faded and tinted by the rest of it, as a screen that its transition moves.
    void draw(Context& context, const math::Rect2D& area, const Transform& pose = {});

    // Returns the size the root measures at a width, such as the height that a presented screen needs.
    [[nodiscard]] math::Vec2 measure(Context& context, float width);

    // Tells the components of a GUI that the UI does not draw this frame, such as the GUI of a covered scene, that they stopped drawing.
    void skip(Context& context);

    // The nodes as the GUI drew them in its last frame, which is empty once it stopped drawing.
    [[nodiscard]] const DisplayList& getDisplayList() const {
        checkLiving();
        return displayList;
    }

    // Returns the topmost node of the last frame that takes a point in UI units, or null where every node lets the point through.
    [[nodiscard]] Component* hitTest(math::Vec2 point) const;

    // Reports an event of a node that hears input between two drawings of the GUI, such as a key that the node takes, which waits with the events its nodes report while they draw.
    template <typename T> void emit(const Component& node, const T& event) {
        checkLiving();
        node.writeBound();
        events.push(node.getId(), event);
    }

    // Takes the events that wait into the queue the GUI delivers from, which keeps them until the next take, while the nodes report new events into the queue that waits.
    [[nodiscard]] const EventQueue& takeEvents();

    // Whether events wait for the owner to take them.
    [[nodiscard]] bool hasEvents() const {
        checkLiving();
        return !events.empty();
    }

    // How many nodes of the GUI move: their style, their place in the layout or as a shared element.
    [[nodiscard]] std::size_t getMotionCount() const;

    // Lists the nodes that name a `transitionId`, which a change of screens pairs with the nodes of the same name in the other screen.
    void collectShared(std::vector<Component*>& found) const;

    // Draws a node between a rectangle on the screen and the place it takes once its GUI draws in the area at rest, at a share from 0 at the rectangle to 1 at that place, as a shared element that flies from the screen that leaves. The node flies above every GUI, cut to the area, whatever moves or fades its GUI meanwhile.
    void shareFrom(Component& node, const math::Rect2D& source, const math::Rect2D& area, float share);

    // Hides a node, such as the shared element of the screen that leaves while its pair flies, or shows it again and ends its flight.
    void setSharedHidden(Component& node, bool hidden);

    [[nodiscard]] bool isVisible() const {
        checkLiving();
        return visible;
    }
    void setVisible(bool value) {
        checkLiving();
        visible = value;
    }

    // Anchors the GUI to what places it in every frame, such as a point of a 3D world that a camera sees, or lets it go with null, so it lays out in its placement again. An anchored GUI draws its root at the size the root measures where its anchor puts it, ignoring the anchor property of its root, under the other GUIs of its layer, farther GUIs under nearer ones, and draws nothing while its anchor hides it. Throws `std::invalid_argument` for a GUI of the region placement, which the area of its region places.
    void setAnchor(std::shared_ptr<GuiAnchor> value);
    [[nodiscard]] const std::shared_ptr<GuiAnchor>& getAnchor() const {
        checkLiving();
        return anchor;
    }

    // Asks the anchor where the GUI goes in the frame, which the UI plugin does before it orders the GUIs it draws, and returns the spot the anchor gave last.
    void locate(const GuiAnchor::Frame& frame);
    [[nodiscard]] const GuiAnchor::Spot& getSpot() const {
        checkLiving();
        return spot;
    }

    // Binds the nodes of the GUI to the fields of a model, or lets them go with null. Before the GUI draws, each node takes the value of every field that its `bind` names and the model holds, first all of them and then each field that changed, and the node writes the values that the person changes into those fields as it reports the change.
    void setModel(std::shared_ptr<Model> value);
    [[nodiscard]] const std::shared_ptr<Model>& getModel() const {
        checkLiving();
        return model;
    }

    // Lives while a node of the GUI hears an input. A node may replace itself or the nodes around it as it hears one, such as a button of a wizard that shows the next page, so the nodes that leave meanwhile live until the last scope ends.
    class InputScope final {
      public:
        explicit InputScope(Gui& owner) noexcept;
        ~InputScope();

        InputScope(const InputScope&) = delete;
        InputScope& operator=(const InputScope&) = delete;

      private:
        Gui& gui;
    };

    // GUIs that share the focus form one navigation space, so directions and Tab move the focus between them, such as from the pages of an app to the bars around them.
    [[nodiscard]] bool hasSharedFocus() const {
        checkLiving();
        return sharedFocus;
    }
    void setSharedFocus(bool value) {
        checkLiving();
        sharedFocus = value;
    }

  private:
    class EventScope;
    class RecordingScope;
    class WalkScope;

    static debug::ObjectCounter& counter;

    struct Built {
        std::unique_ptr<Component> component;
        std::map<std::string, Component*, std::less<>> ids;
    };

    // A node whose `bind` names fields of the model, with the revision of the model whose changes it took last, 0 before it took any.
    struct Bound {
        NodeHandle handle;
        std::uint64_t revision = 0;
    };

    [[noreturn]] static void failEnded();
    static void collectIds(const Component& component, std::vector<std::string>& found);
    static void collectPreparations(Component& component, std::vector<Component*>& found);
    [[nodiscard]] static std::size_t countNodes(const Component& component);

    // How many nodes lie around a node.
    [[nodiscard]] static std::size_t getDepth(const Component& component) noexcept;
    [[nodiscard]] static math::Rect2D place(const Context& context, const Component& component, math::Vec2 size, const math::Rect2D& area);

    // What the whole layout of the GUI depends on besides its nodes, so a change of any of it lays the whole GUI out again.
    struct Surroundings {
        math::Rect2D area;
        LayoutEnvironment environment;

        friend bool operator==(const Surroundings&, const Surroundings&) = default;
    };

    // A node above a relayout root with what it pushed, so the root lays out in the theme, style, direction and text scale of the nodes around it.
    struct Ancestor {
        Component* node = nullptr;
        bool writing = false;
        int styled = 0;
    };

    // A node that left under a pointer, with what it knew of the pointer.
    struct Pointed {
        Component* component = nullptr;
        NodeKey key;
        const KindDescriptor* kind = nullptr;
        NodeHandle handle;
        PointerState state;
        bool hovered = false;
    };

    // Keeps the handle of a node that leaves under a pointer. A press belongs to a node that the app names, so a node that only takes the place among its siblings, such as the next row of a list, never takes a press that landed on another one, while a hover goes on with any node of the same kind.
    void keepPointed(Component& component);

    // Hands the handle and the pointer of the node it replaces to a new one, and returns whether there was one.
    bool takePointed(Component& component);

    // A node that took a pointer over and does not draw lets it go.
    void letUndrawnGo(Context& context);

    // Lays the GUI out in the area before it draws: the whole tree when the area, the screen or the layout environment changed, and otherwise only the subtrees of the relayout roots that its nodes listed as they changed.
    void layout(Context& context, const math::Rect2D& area);
    void layoutWhole(Context& context, const Surroundings& now, LayoutContext::Pass pass);
    void placeRoot(LayoutContext& layout, const math::Rect2D& area);

    // Sets the width class and the orientation of the area of the GUI for its nodes, and returns those of the GUI around it.
    [[nodiscard]] static StyleKey setAreaConditions(Context& context, const math::Rect2D& area);
    void relayout(LayoutContext& layout, Component& node);
    void forgetRelayoutRoots() noexcept;

    static void collectLostPresses(Component& component, EventQueue& found);
    static void collectUnmounts(Component& component, EventQueue& found);
    static void collectDragEnds(Component& component, EventQueue& found);
    static void collectShared(Component& component, std::vector<Component*>& found);

    // Hands the new children of a node the places of the children of their keys that leave, and keeps the children that leave with a look to disappear to until they disappeared.
    void handOver(Component& component, std::vector<std::unique_ptr<Component>>& leaving);
    void reportMounts(Component& component);
    void deliver(const EventQueue& found);
    void adopt(Component& component);
    void release(Component& component);
    void set(Component& component, const core::Json& changes);
    void listBound(const Component& component);

    // Gives the bound nodes the values of the fields of the model that changed since they took them last.
    void takeModel();
    void takeFields(NodeHandle handle, std::uint64_t since);
    static void saveHandoverFrom(const Component& component, GuiHandover::Kept& kept);
    static void takeHandoverFrom(Context& context, Component& component, GuiHandover::Kept& kept);
    void clearChanges() noexcept;

    [[nodiscard]] Built build(const core::Json& node, std::size_t depth, std::size_t& count, NodeKey parentKey, std::size_t siblingIndex) const;
    [[nodiscard]] Component& require(std::string_view id) const;
    std::vector<std::string> replaceChildren(Component& component, const core::Json& trees);
    void changePreparations(std::span<const std::unique_ptr<Component>> leaving, std::span<const std::unique_ptr<Component>> coming);
    void remakeChildren(Component& component);

    // Marks the nodes whose kind a hot reload changed since the last pass, which make their children, their layout and their paint again.
    void takeKinds();

    // Makes again the children of the composite nodes whose properties changed through their types, before the GUI prepares.
    void remakeComposites();

    const ComponentRegistry& registry;

    // The motion and the handles of the nodes, which outlive them, since a node gives back its slot and its handle as it goes.
    std::unique_ptr<MotionSet> motions;
    NodeTable nodes;
    std::unique_ptr<Component> root;
    std::map<std::string, Component*, std::less<>> ids;
    std::size_t nodeCount = 0;
    DisplayList displayList;
    NodeStateStore states;

    // The nodes that left under a pointer, until the nodes that take their places take the handles by which the pointers find them, and the nodes that took one since the GUI last drew.
    std::vector<Pointed> pointed;
    std::vector<NodeHandle> pointing;

    // The nodes that left while drag and drop took something away from them, until the nodes that take their places take it over.
    std::vector<Component*> departing;
    std::vector<NodeHandle> changedNodes;
    std::vector<NodeHandle> remaking;

    // The `ComponentRegistry::getReload` that the nodes follow.
    std::uint64_t kindReload = 0;
    std::vector<NodeHandle> relayoutRoots;
    std::vector<Ancestor> ancestors;
    std::optional<Surroundings> laidOut;
    std::vector<Component*> preparations;

    // The inputs that nodes hear right now, and the nodes that left since the first of them.
    std::size_t hearing = 0;
    std::vector<std::unique_ptr<Component>> departed;
    std::shared_ptr<Model> model;
    std::vector<Bound> bound;
    bool walked = false;
    EventQueue events;
    EventQueue delivered;
    Delivery delivery;
    Placement placement;
    std::shared_ptr<GuiAnchor> anchor;
    GuiAnchor::Spot spot;
    bool visible = true;
    bool sharedFocus = false;

    // Whether nodes joined the attached GUI since it last drew, so they report it.
    bool arrived = false;
    debug::TrackedObject tracked{counter};
};

} // namespace haylen::ui
