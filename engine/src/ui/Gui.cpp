#include "haylen/ui/Gui.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Model.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "ui/motion/MotionSet.hpp"
#include "ui/native/NativeViewCompositor.hpp"

namespace haylen::ui {

debug::ObjectCounter& Gui::counter = *new debug::ObjectCounter("Gui", debug::ObjectCounter::Kind::Native);

// Points the context at the event queue of the GUI while it draws or unmounts, and back at the queue before it afterwards even when drawing fails, since a node that draws may run a script that unmounts another GUI.
class Gui::EventScope final {
  public:
    EventScope(Context& drawing, EventQueue& queue) : context(drawing), outer(drawing.getEventQueue()) {
        context.setEventQueue(&queue);
    }

    ~EventScope() {
        context.setEventQueue(outer);
    }

    EventScope(const EventScope&) = delete;
    EventScope& operator=(const EventScope&) = delete;

  private:
    Context& context;
    EventQueue* outer;
};

// Records the nodes of the GUI into its display list and hands out its handles while it lives, and gives the context back the list and the table of the GUI it drew before.
class Gui::RecordingScope final {
  public:
    RecordingScope(Context& drawing, DisplayList& list, NodeTable& table) : context(drawing), outerList(drawing.getDisplayList()), outerTable(drawing.getNodeTable()) {
        list.begin();
        context.setDisplayList(&list);
        context.setNodeTable(&table);
        if (NativeViewCompositor* views = context.getNativeViews()) {
            views->noteList(list, &table);
        }
    }

    ~RecordingScope() {
        context.setDisplayList(outerList);
        context.setNodeTable(outerTable);
    }

    RecordingScope(const RecordingScope&) = delete;
    RecordingScope& operator=(const RecordingScope&) = delete;

  private:
    Context& context;
    DisplayList* outerList;
    NodeTable* outerTable;
};

// Marks the GUI as walked while it lives, also when a binder fails, since a GUI that draws may make the children of a node within.
class Gui::WalkScope final {
  public:
    explicit WalkScope(bool& flag) noexcept : walked(flag), outer(std::exchange(flag, true)) {}

    ~WalkScope() {
        walked = outer;
    }

    WalkScope(const WalkScope&) = delete;
    WalkScope& operator=(const WalkScope&) = delete;

  private:
    bool& walked;
    bool outer;
};

Gui::Gui(const ComponentRegistry& componentRegistry, const core::Json& tree, Placement where) : registry(componentRegistry), motions(std::make_unique<MotionSet>()), events(componentRegistry.getTypes()), delivered(componentRegistry.getTypes()), placement(where) {
    kindReload = registry.getReload();
    std::size_t count = 0;
    Built built = build(tree, 0, count, NodeKey(), 0);
    root = std::move(built.component);
    ids = std::move(built.ids);
    nodeCount = count;
    collectPreparations(*root, preparations);
    adopt(*root);
}

Gui::~Gui() = default;

Gui::InputScope::InputScope(Gui& owner) noexcept : gui(owner) {
    ++gui.hearing;
}

// A node that goes may run the code of a plugin, so the list is empty before the first one goes.
Gui::InputScope::~InputScope() {
    --gui.hearing;
    if (gui.hearing == 0) {
        std::exchange(gui.departed, {}).clear();
    }
}

// The nodes leave while the table of handles and the motions still exist, since each node gives back its slot of both as it goes.
void Gui::end() {
    root.reset();
    departed.clear();
    ids.clear();
    nodeCount = 0;
    displayList.clear();
    states.clear();
    changedNodes.clear();
    remaking.clear();
    relayoutRoots.clear();
    ancestors.clear();
    preparations.clear();
    bound.clear();
    model.reset();
    anchor.reset();
    events.clear();
    delivered.clear();
    delivery = nullptr;
}

void Gui::failEnded() {
    throw std::logic_error("The UI has ended, so this GUI holds no nodes anymore.");
}

void Gui::keepPointed(Component& component) {
    const PointerState& state = component.pointerState;
    const bool kept = state.getPress() ? !component.id.empty() : state.isHovered();
    if (!kept) {
        nodes.remove(component.handle);
        return;
    }

    nodes.reserve(component.handle);
    pointed.push_back({.component = &component, .key = component.key, .kind = &component.getKindDescriptor(), .handle = component.handle, .state = state, .hovered = component.hovered});
}

bool Gui::takePointed(Component& component) {
    const auto found = std::ranges::find_if(pointed, [&component](const Pointed& entry) { return entry.key == component.key && entry.kind == &component.getKindDescriptor(); });
    if (found == pointed.end()) {
        return false;
    }

    component.handle = found->handle;
    component.pointerState = found->state;
    component.hovered = found->hovered;
    found->component->pointerState.clear();
    nodes.give(component.handle, component);
    pointing.push_back(component.handle);
    pointed.erase(found);
    return true;
}

void Gui::letUndrawnGo(Context& context) {
    for (const NodeHandle handle : pointing) {
        Component* component = nodes.find(handle);
        if (component != nullptr && !component->drawsNow) {
            component->stopDrawing(context);
        }
    }

    pointing.clear();
}

// A node joins the table of the GUI and takes over the state that a node of its key left, and the pointer over it.
void Gui::adopt(Component& component) {
    if (takePointed(component)) {
        if (const std::optional<PointerState::Press>& press = component.pointerState.getPress()) {
            component.pressKept(*press);
        }
    } else {
        component.handle = nodes.add(component);
    }

    if (const auto left = std::ranges::find_if(departing, [&component](const Component* gone) { return gone->key == component.key && &gone->getKindDescriptor() == &component.getKindDescriptor(); }); left != departing.end()) {
        component.departure = std::move((*left)->departure);
        component.departure->drag->handOver(**left, component);
        departing.erase(left);
    }

    component.nodeTable = &nodes;
    component.guiEvents = &events;
    component.motions = motions.get();
    component.changedNodes = &changedNodes;
    component.relayoutRoots = &relayoutRoots;
    component.relayoutListed = false;
    component.guiModel = &model;
    listBound(component);
    if (states.size() > 0) {
        if (const std::optional<NodeStateStore::State> state = states.take(component.key)) {
            component.restoreKeptState(*state);
        }
    }

    for (const auto& child : component.getChildren()) {
        adopt(*child);
    }
}

// A node that leaves keeps what the person did to it for a node of the same key and stops being found by its handle.
void Gui::release(Component& component) {
    NodeStateStore::State state;
    component.saveKeptState(state);
    if (!state.isEmpty()) {
        states.save(component.key, std::move(state));
    }

    if (component.departure != nullptr) {
        departing.push_back(&component);
    }

    keepPointed(component);
    component.handle = {};
    component.nodeTable = nullptr;
    component.guiEvents = nullptr;
    component.changedNodes = nullptr;
    component.relayoutRoots = nullptr;
    for (const auto& child : component.getChildren()) {
        release(*child);
    }
}

GuiHandover::Kept Gui::saveHandover() const {
    checkLiving();
    GuiHandover::Kept kept{.root = root->getKey()};
    saveHandoverFrom(*root, kept);
    return kept;
}

void Gui::saveHandoverFrom(const Component& component, GuiHandover::Kept& kept) {
    NodeStateStore::State state;
    component.saveKeptState(state);
    if (!state.isEmpty()) {
        kept.states.save(component.key, std::move(state));
    }

    if (component.getInteraction().has(InteractionState::State::Focused)) {
        kept.focused = component.key;
    }

    for (const auto& child : component.getChildren()) {
        saveHandoverFrom(*child, kept);
    }
}

void Gui::takeHandover(Context& context, GuiHandover::Kept& kept) {
    checkLiving();
    takeHandoverFrom(context, *root, kept);
}

// The node of the focused key asks for the focus as an autofocus does, so it takes it in its first frame.
void Gui::takeHandoverFrom(Context& context, Component& component, GuiHandover::Kept& kept) {
    if (const std::optional<NodeStateStore::State> state = kept.states.take(component.key)) {
        component.restoreKeptState(*state);
    }

    if (kept.focused == component.key) {
        component.requestFocus(context);
        kept.focused.reset();
    }

    for (const auto& child : component.getChildren()) {
        takeHandoverFrom(context, *child, kept);
    }
}

// A composite node that changed after the GUI made the children of this frame stays in the list, so the next frame makes them.
void Gui::clearChanges() noexcept {
    // clang-format off
    std::erase_if(changedNodes, [this](NodeHandle handle) {
        Component* component = nodes.find(handle);
        if (component == nullptr) {
            return true;
        }

        if (component->isComposite() && component->childrenStale) {
            return false;
        }

        component->invalidation = {};
        return true;
    });
    // clang-format on
}

void Gui::collectPreparations(Component& component, std::vector<Component*>& found) {
    if (component.hasPreparation()) {
        found.push_back(&component);
    }

    for (const auto& child : component.getChildren()) {
        collectPreparations(*child, found);
    }
}

void Gui::collectIds(const Component& component, std::vector<std::string>& found) {
    if (!component.getId().empty()) {
        found.push_back(component.getId());
    }

    for (const auto& child : component.getChildren()) {
        collectIds(*child, found);
    }
}

std::size_t Gui::countNodes(const Component& component) {
    std::size_t count = 1;
    for (const auto& child : component.getChildren()) {
        count += countNodes(*child);
    }

    return count;
}

std::size_t Gui::getDepth(const Component& component) noexcept {
    std::size_t depth = 0;
    for (const Component* around = component.getAround(); around != nullptr; around = around->getAround()) {
        ++depth;
    }

    return depth;
}

math::Rect2D Gui::place(const Context& context, const Component& component, math::Vec2 size, const math::Rect2D& area) {
    if (component.getAlignment() == Alignment::Stretch) {
        return area;
    }

    return {context.alignHorizontally(component.getAlignment(), area.x, area.width, size.x), Component::align(component.getAlignment(), area.y, area.height, size.y), size.x, size.y};
}

// A node of the same kind that the GUI builds again in the same place among its siblings names its items as before and keeps their state, such as the focus and the editing of a field, and a node with an id of the app names them by that id wherever it moves. The ids that start with `#` are those the engine gives nodes with handlers, which change whenever a tree is built again.
Gui::Built Gui::build(const core::Json& node, std::size_t depth, std::size_t& count, NodeKey parentKey, std::size_t siblingIndex) const {
    if (!node.is_object()) {
        throw std::invalid_argument("A UI node must be an object with a kind.");
    }

    if (depth >= kMaxDepth || ++count > kMaxNodes) {
        throw std::invalid_argument("A GUI is limited to " + std::to_string(kMaxDepth) + " levels and " + std::to_string(kMaxNodes) + " nodes.");
    }

    const auto kind = node.find("kind");
    if (kind == node.end() || !kind->is_string()) {
        throw std::invalid_argument("A UI node needs a kind.");
    }

    Built built{.component = registry.create(kind->get<std::string>()), .ids = {}};
    Component& component = *built.component;
    const std::string& kindName = kind->get_ref<const std::string&>();
    component.key = NodeKey::forPlace(parentKey, kindName, siblingIndex);

    if (const auto id = node.find("id"); id != node.end()) {
        if (!id->is_string() || id->get<std::string>().empty()) {
            throw std::invalid_argument("The id of " + PropertyReader::describeKind(kind->get<std::string>()) + " must be a non-empty string.");
        }

        component.id = id->get<std::string>();
        if (!component.id.starts_with('#')) {
            component.key = NodeKey::forId(component.id);
        }

        built.ids.emplace(component.id, &component);
    }

    component.apply(node);
    component.compile(registry);

    // A composite kind makes its children itself, so its node takes none from the tree.
    const std::optional<core::Json> made = component.isComposite() ? std::optional(component.makeChildren()) : std::nullopt;
    component.childrenStale = false;
    const auto given = node.find("children");
    if (made && given != node.end()) {
        throw std::invalid_argument("The component kind \"" + kindName + "\" makes the children of its nodes from their properties, so its node takes no \"children\".");
    }

    if (!made && given == node.end()) {
        return built;
    }

    const core::Json& children = made ? *made : *given;
    if (!children.is_array()) {
        throw std::invalid_argument("The children of " + PropertyReader::describeKind(kind->get<std::string>()) + " must be a list.");
    }

    if (children.size() > component.getChildLimit()) {
        throw std::invalid_argument("The component kind \"" + kind->get<std::string>() + "\" takes at most " + std::to_string(component.getChildLimit()) + " children.");
    }

    for (const core::Json& child : children) {
        Built nested = build(child, depth + 1, count, component.key, component.children.size());
        for (auto& [nestedId, target] : nested.ids) {
            if (!built.ids.emplace(nestedId, target).second) {
                throw std::invalid_argument("The UI id \"" + nestedId + "\" is used more than once.");
            }
        }

        nested.component->parent = &component;
        component.children.push_back(std::move(nested.component));
    }

    return built;
}

Component* Gui::find(std::string_view id) const {
    checkLiving();
    const auto found = ids.find(id);
    return found != ids.end() ? found->second : nullptr;
}

std::set<std::string_view> Gui::getDisappearing() const {
    checkLiving();
    return motions->getDeparting();
}

std::optional<core::Json> Gui::getProperties(std::string_view id) const {
    const Component* component = find(id);
    if (component == nullptr) {
        return std::nullopt;
    }

    return component->getProperties();
}

Component& Gui::require(std::string_view id) const {
    Component* component = find(id);
    if (component == nullptr) {
        throw std::invalid_argument("The GUI has no node with the id \"" + std::string(id) + "\".");
    }

    return *component;
}

Collection& Gui::getCollection(std::string_view id) const {
    Component& component = require(id);
    auto* collection = dynamic_cast<Collection*>(&component);
    if (collection == nullptr) {
        throw std::invalid_argument("The node \"" + std::string(id) + "\" is " + PropertyReader::describeKind(component.getKind()) + ", not a \"collection\".");
    }

    return *collection;
}

void Gui::checkNotWalked() const {
    checkLiving();
    if (walked) {
        throw std::logic_error("The GUI cannot replace nodes or unmount while it draws, its collections bind cells or its composite nodes make their children.");
    }
}

// Preparing may run Lua, which may change properties but never the structure of the GUI, so the list of nodes stays valid.
void Gui::takeChanges() {
    checkNotWalked();
    takeKinds();
    takeModel();
    remakeComposites();
}

void Gui::prepare(Context& context) {
    takeChanges();
    const WalkScope scope(walked);

    for (Component* component : preparations) {
        component->prepare(context);
    }
}

void Gui::set(std::string_view id, const core::Json& changes) {
    set(require(id), changes);
}

void Gui::set(Component& component, const core::Json& changes) {
    if (!changes.is_object() || changes.contains("kind") || changes.contains("id") || changes.contains("children")) {
        throw std::invalid_argument("The \"set\" method of a GUI changes properties only, so it takes an object without \"kind\", \"id\" or \"children\".");
    }

    // A fresh component of the same kind takes the current state and then the changes first, as the node will, so a bad value never leaves the node half updated.
    const std::unique_ptr<Component> checked = registry.create(component.getKind());
    checked->apply(component.getKindDescriptor().writeSettings(component));
    checked->apply(changes);
    checked->compile(registry);
    component.checkReplacement(*checked);

    const Invalidation changed = component.apply(changes);
    component.compile(registry);
    component.invalidate(changed);
    if (changes.contains("bind")) {
        listBound(component);
    }

    if (!component.isComposite()) {
        return;
    }

    // A script that runs while the GUI walks its nodes, such as a binder or a component that paints, leaves the new children to the next frame.
    if (walked) {
        component.childrenStale = true;
        return;
    }

    remakeChildren(component);
}

// A node whose `bind` changed takes every field again.
void Gui::listBound(const Component& component) {
    if (component.common.bindings.empty()) {
        return;
    }

    const auto found = std::ranges::find(bound, component.handle, &Bound::handle);
    if (found != bound.end()) {
        found->revision = 0;
        return;
    }

    bound.push_back({.handle = component.handle});
}

void Gui::setModel(std::shared_ptr<Model> value) {
    checkLiving();
    model = std::move(value);
    for (Bound& entry : bound) {
        entry.revision = 0;
    }
}

// A value may change a composite node, which makes its children at once, so the bound nodes among them join the list and take their fields in the same pass.
void Gui::takeModel() {
    std::erase_if(bound, [this](const Bound& entry) { return nodes.find(entry.handle) == nullptr; });
    if (model == nullptr) {
        return;
    }

    const std::uint64_t revision = model->getRevision();
    for (std::size_t index = 0; index < bound.size(); ++index) {
        const std::uint64_t since = bound[index].revision;
        if (since == revision) {
            continue;
        }

        bound[index].revision = revision;
        takeFields(bound[index].handle, since);
    }
}

// A value that the node already shows, such as the value that the person changed and the node wrote back, sets nothing. Making the children of a composite node runs its script and the handlers of the nodes that leave, which may take the node or the model away, so each binding finds both again.
void Gui::takeFields(NodeHandle handle, std::uint64_t since) {
    for (std::size_t index = 0;; ++index) {
        Component* component = nodes.find(handle);
        if (component == nullptr || model == nullptr || index >= component->common.bindings.size()) {
            return;
        }

        const auto [property, field] = component->common.bindings[index];
        const core::Json* value = model->find(field);
        if (value == nullptr || model->getRevision(field) <= since) {
            continue;
        }

        core::Json shown = core::Json::object();
        component->getKindDescriptor().findProperty(property)->write(*component, shown);
        if (const auto current = shown.find(property); current != shown.end() && *current == *value) {
            continue;
        }

        try {
            set(*component, core::Json{{property, *value}});
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("The field \"" + field + "\" of the model holds a value that the node that binds it refuses. " + error.what());
        }
    }
}

void Gui::takeKinds() {
    const std::uint64_t reload = registry.getReload();
    if (kindReload == reload) {
        return;
    }

    const std::uint64_t since = std::exchange(kindReload, reload);
    // clang-format off
    nodes.forEach([since](Component& component) {
        if (component.getKindDescriptor().getReload() > since) {
            component.childrenStale = true;
            component.invalidate(Invalidation::kLayout);
        }
    });
    // clang-format on
}

// Making the children may run Lua, which may change the properties of other nodes, so the pass walks a copy of the changed nodes.
void Gui::remakeComposites() {
    remaking.assign(changedNodes.begin(), changedNodes.end());
    for (const NodeHandle handle : remaking) {
        Component* component = nodes.find(handle);
        if (component != nullptr && component->isComposite() && component->childrenStale) {
            remakeChildren(*component);
        }
    }

    remaking.clear();
}

// The GUI refuses to replace nodes or to unmount while the node makes its children, so the node outlives the code that makes them.
void Gui::remakeChildren(Component& component) {
    component.childrenStale = false;
    core::Json trees;
    {
        const WalkScope scope(walked);
        trees = component.makeChildren();
    }

    static_cast<void>(replaceChildren(component, trees));
}

void Gui::setStyle(std::string_view id, ComponentStyle style) {
    Component& component = require(id);
    style.requireKind(component.getKindDescriptor(), std::string(component.getKind()) + ".style");
    component.setStyle(std::make_shared<const ComponentStyle>(std::move(style)));
}

void Gui::setStyle(std::string_view id, const core::Json& style) {
    const Component& component = require(id);
    setStyle(id, ComponentStyle::fromJson(style, std::string(component.getKind()) + ".style"));
}

std::vector<std::string> Gui::replaceChildren(std::string_view id, const core::Json& trees) {
    Component& component = require(id);
    if (component.isComposite()) {
        throw std::invalid_argument("The component kind \"" + std::string(component.getKind()) + "\" makes the children of its nodes from their properties, so its node takes no \"children\".");
    }

    return replaceChildren(component, trees);
}

// The work follows the nodes that leave and those that come, so a change of a small node costs the same on a large screen.
std::vector<std::string> Gui::replaceChildren(Component& component, const core::Json& trees) {
    checkNotWalked();
    if (!trees.is_array()) {
        throw std::invalid_argument("The \"replaceChildren\" method of a GUI takes a list of nodes.");
    }

    if (trees.size() > component.getChildLimit()) {
        throw std::invalid_argument("The component kind \"" + std::string(component.getKind()) + "\" takes at most " + std::to_string(component.getChildLimit()) + " children.");
    }

    // The new children count against the limits of the whole GUI, from the level of the node on and with the nodes they replace left out.
    std::vector<std::string> removed;
    std::size_t count = nodeCount;
    for (const auto& child : component.getChildren()) {
        collectIds(*child, removed);
        count -= countNodes(*child);
    }

    // An id is free once no node that stays and no other new node has it.
    const std::set<std::string_view> freed(removed.begin(), removed.end());
    std::map<std::string, Component*, std::less<>> arriving;

    // The composite nodes among the new children make theirs, while the GUI refuses to replace nodes or to unmount.
    std::vector<std::unique_ptr<Component>> built;
    const std::size_t depth = getDepth(component) + 1;
    {
        const WalkScope building(walked);
        for (const core::Json& child : trees) {
            Built nested = build(child, depth, count, component.key, built.size());
            for (auto& [childId, target] : nested.ids) {
                const bool taken = ids.contains(childId) && !freed.contains(childId);
                if (taken || !arriving.emplace(childId, target).second) {
                    throw std::invalid_argument("The UI id \"" + childId + "\" is used more than once.");
                }
            }

            nested.component->parent = &component;
            built.push_back(std::move(nested.component));
        }
    }

    // The nodes that leave live until their unmount is reported, which runs handlers that may change the GUI, so it comes once the GUI is whole again.
    std::vector<std::unique_ptr<Component>> leaving = std::exchange(component.children, std::move(built));
    for (const auto& child : leaving) {
        release(*child);
    }

    for (const auto& child : component.children) {
        adopt(*child);
    }

    for (const Pointed& gone : pointed) {
        nodes.free(gone.handle);
    }

    pointed.clear();
    departing.clear();
    states.clear();
    component.invalidate(Invalidation::kStructure | Invalidation::kAccessibility);
    for (const std::string& gone : removed) {
        ids.erase(gone);
    }

    ids.merge(arriving);
    nodeCount = count;
    changePreparations(leaving, component.children);

    EventQueue unmounts(registry.getTypes());
    if (delivery) {
        for (const auto& child : leaving) {
            collectLostPresses(*child, unmounts);
            collectDragEnds(*child, unmounts);
            collectUnmounts(*child, unmounts);
        }
    }

    handOver(component, leaving);
    if (hearing > 0) {
        std::ranges::move(leaving, std::back_inserter(departed));
    }

    if (delivery) {
        arrived = true;
        deliver(unmounts);
    }

    std::erase_if(removed, [this](const std::string& gone) { return ids.contains(gone); });
    return removed;
}

// The nodes prepare one by one before the GUI lays out, in no order that another one relies on.
void Gui::changePreparations(std::span<const std::unique_ptr<Component>> leaving, std::span<const std::unique_ptr<Component>> coming) {
    std::vector<Component*> gone;
    for (const auto& child : leaving) {
        collectPreparations(*child, gone);
    }

    // A node that left the GUI knows it, so one look at each preparing node finds those that go.
    if (!gone.empty()) {
        std::erase_if(preparations, [](const Component* component) { return component->nodeTable == nullptr; });
    }

    for (const auto& child : coming) {
        collectPreparations(*child, preparations);
    }
}

// A child that leaves has drawn before it can disappear, and a child whose key a new child takes hands that child its place instead, which the child slides from when the node animates its layout and which keeps it from appearing again.
void Gui::handOver(Component& component, std::vector<std::unique_ptr<Component>>& leaving) {
    std::unordered_map<NodeKey, Component*, NodeKey::Hash> successors;
    for (const auto& child : component.children) {
        successors.try_emplace(child->key, child.get());
    }

    for (std::unique_ptr<Component>& child : leaving) {
        if (child->getDrawnFrame() == 0) {
            continue;
        }

        if (const auto successor = successors.find(child->key); successor != successors.end()) {
            successor->second->handedBounds = child->layoutBounds;
            continue;
        }

        if (!child->disappears) {
            continue;
        }

        child->leaving = true;
        child->common.accessibilityHidden = true;
        motions->markDeparting(*child);
        component.departing.push_back(std::move(child));
    }
}

void Gui::listen(std::string_view id, Component::Notice notice, bool value) {
    require(id).setListening(notice, value);
}

void Gui::attach(Delivery handler) {
    checkLiving();
    delivery = std::move(handler);
    arrived = true;
}

// The events that the nodes report as they stop drawing leave with the events that wait, since nobody hears a GUI that unmounted.
EventQueue Gui::detach(Context& context) {
    checkLiving();
    EventQueue unmounts(registry.getTypes());
    collectDragEnds(*root, unmounts);
    collectUnmounts(*root, unmounts);
    {
        const EventScope scope(context, events);
        root->endMount(context);
    }

    displayList.clear();
    events.clear();
    delivery = nullptr;
    arrived = false;
    return unmounts;
}

// A press that another node took over left the state of the node that it landed on.
void Gui::collectLostPresses(Component& component, EventQueue& found) {
    if (component.pointerState.getPress()) {
        component.pressLost(found);
    }

    for (const auto& child : component.getChildren()) {
        collectLostPresses(*child, found);
    }
}

// What left a node by drag and drop ends its way with the node, so no target takes it later, and the node hears of its drop only here when the app removed it for the drop.
void Gui::collectDragEnds(Component& component, EventQueue& found) {
    if (std::optional<Component::DragEnded> ended = component.endDeparture()) {
        found.push(component.getId(), std::move(*ended));
    }

    for (const auto& child : component.getChildren()) {
        collectDragEnds(*child, found);
    }
}

// A node reports its unmount only after it reported that it joined, and it reports joining again if its GUI mounts again.
void Gui::collectUnmounts(Component& component, EventQueue& found) {
    if (std::exchange(component.mountReported, false) && component.isListening(Component::Notice::Unmount)) {
        found.push(component.getId(), Component::Unmounted{});
    }

    for (const auto& child : component.getChildren()) {
        collectUnmounts(*child, found);
    }
}

void Gui::reportMounts(Component& component) {
    if (!std::exchange(component.mountReported, true) && component.isListening(Component::Notice::Mount)) {
        events.push(component.getId(), Component::Mounted{});
    }

    for (const auto& child : component.getChildren()) {
        reportMounts(*child);
    }
}

// A handler may detach the GUI, so the events go through a copy of the delivery.
void Gui::deliver(const EventQueue& found) {
    const Delivery handler = delivery;
    for (std::size_t index = 0; index < found.size(); ++index) {
        handler(*this, found[index]);
    }
}

void Gui::command(Context& context, std::string_view id, std::string_view name, const core::Json& arguments) {
    require(id).command(context, name, arguments);
}

void Gui::describeElements(std::string_view id, std::vector<DrawnElements::Element> elements) {
    require(id).describeElements(std::move(elements));
}

// The root places itself in the direction it sets for the GUI.
void Gui::draw(Context& context, const math::Rect2D& area, const Transform& pose) {
    checkLiving();
    if (!visible) {
        skip(context);
        return;
    }

    if (std::exchange(arrived, false)) {
        reportMounts(*root);
    }

    clearChanges();
    if (!changedNodes.empty()) {
        context.requestFrame();
    }

    const WalkScope walk(walked);
    const EventScope scope(context, events);
    const RecordingScope recording(context, displayList, nodes);
    context.getFocus().beginGui(*this);
    const math::Rect2D placed = area.translated(pose.offset);
    motions->advance(context);
    motions->tellEnds(context);
    motions->setDrawnArea(placed);

    const StyleKey outerArea = setAreaConditions(context, placed);
    layout(context, placed);

    const bool reshaped = pose.isReshaping();
    if (reshaped) {
        const Transform shape{.scale = pose.scale, .opacity = pose.opacity, .tint = pose.tint};
        context.pushReshape(shape, root->getArrangedRect().getCenter());
    }

    GuiInspector& inspector = context.getInspector();
    const std::size_t firstRecorded = inspector.getRecordedCount();
    context.setPosed(pose.offset != math::Vec2{});
    root->draw(context);
    context.setPosed(false);

    if (reshaped) {
        context.popReshape();
    }

    motions->tellEnds(context);
    inspector.drawLayoutBounds(context, firstRecorded);

    root->noticeStoppedDrawing(context);
    letUndrawnGo(context);
    context.setAreaConditions(outerArea);
}

// A change of the area, of the screen, of its pixels or of what every node reads lays out the whole GUI, and otherwise the GUI lays out again only the subtrees of the nodes that changed, each in the rectangle it had, so a frame where nothing changed measures and arranges nothing.
void Gui::layout(Context& context, const math::Rect2D& area) {
    const Surroundings now{.area = area, .environment = LayoutEnvironment::read(context)};
    if (laidOut != now) {
        layoutWhole(context, now, LayoutContext::Pass::Whole);
        return;
    }

    if (relayoutRoots.empty()) {
        return;
    }

    LayoutContext changes(context);
    for (std::size_t index = 0; index < relayoutRoots.size(); ++index) {
        Component* node = nodes.find(relayoutRoots[index]);
        if (node == nullptr) {
            continue;
        }

        node->relayoutListed = false;
        if (node->layoutCache.needsArrange()) {
            relayout(changes, *node);
        }
    }

    relayoutRoots.clear();
}

void Gui::layoutWhole(Context& context, const Surroundings& now, LayoutContext::Pass pass) {
    LayoutStats& stats = context.getLayoutStats();
    if (laidOut && laidOut->environment.revision != now.environment.revision) {
        ++stats.roots.environment;
    } else {
        ++stats.roots.area;
    }

    laidOut = now;
    forgetRelayoutRoots();
    LayoutContext layout(context, pass);
    placeRoot(layout, now.area);
}

void Gui::layoutAhead(Context& context, const math::Rect2D& area, const Transform& pose) {
    checkLiving();
    const Surroundings now{.area = area.translated(pose.offset), .environment = LayoutEnvironment::read(context)};
    if (!visible || !root->drewLast(context) || laidOut == now) {
        return;
    }

    const WalkScope walk(walked);
    const EventScope scope(context, events);
    const StyleKey outerArea = setAreaConditions(context, now.area);
    layoutWhole(context, now, LayoutContext::Pass::Ahead);
    root->forgetUnplaced(context);
    context.setAreaConditions(outerArea);
}

// The area counts in points of the screen.
StyleKey Gui::setAreaConditions(Context& context, const math::Rect2D& area) {
    const StyleKey outer = context.getAreaConditions();
    const float points = context.getBackend().getPointsPerUnit();
    context.setAreaConditions(StyleKey::forArea(area.width * points, area.height * points));
    return outer;
}

void Gui::placeRoot(LayoutContext& layout, const math::Rect2D& area) {
    Context& context = layout.getContext();
    const bool writing = root->pushWriting(context);
    const math::Rect2D placed = root->getCommon().anchor && !anchor ? root->getAnchoredBounds(layout, area) : place(context, *root, root->measureWithin(layout, area.width), area);
    root->arrange(layout, placed);
    if (writing) {
        context.popWriting();
    }
}

// A root under a node that lays out too waits for that node, whose arrange reaches it, and a root that never had a place waits for its parent to give it one.
void Gui::relayout(LayoutContext& layout, Component& node) {
    if (node.parent == nullptr) {
        ++layout.getStats().roots.change;
        placeRoot(layout, laidOut->area);
        return;
    }

    const std::optional<math::Rect2D> rect = node.layoutCache.getArranged();
    if (!rect) {
        return;
    }

    ancestors.clear();
    for (Component* above = node.parent; above != nullptr; above = above->parent) {
        if (above->layoutCache.needsArrange()) {
            return;
        }

        ancestors.push_back({.node = above});
    }

    Context& context = layout.getContext();
    std::optional<float> textScaleBound;
    for (Ancestor& ancestor : ancestors | std::views::reverse) {
        ancestor.writing = ancestor.node->pushWriting(context);
        ancestor.styled = ancestor.node->pushStyle(context, false, true);
        if (const std::optional<float>& limit = ancestor.node->getCommon().maxTextScale) {
            textScaleBound = std::min(textScaleBound.value_or(*limit), *limit);
        }
    }

    const Context::TextScaleScope textScale(context, textScaleBound);
    ++layout.getStats().roots.change;
    node.arrange(layout, *rect);

    for (const Ancestor& ancestor : ancestors) {
        Component::popStyles(context, ancestor.styled);
        if (ancestor.writing) {
            context.popWriting();
        }
    }
}

void Gui::forgetRelayoutRoots() noexcept {
    for (const NodeHandle handle : relayoutRoots) {
        if (Component* node = nodes.find(handle)) {
            node->relayoutListed = false;
        }
    }

    relayoutRoots.clear();
}

math::Vec2 Gui::measure(Context& context, float width) {
    checkLiving();
    const WalkScope walk(walked);
    LayoutContext layout(context);
    const bool writing = root->pushWriting(context);
    const math::Vec2 size = root->measureWithin(layout, width);
    if (writing) {
        context.popWriting();
    }

    return size;
}

void Gui::setAnchor(std::shared_ptr<GuiAnchor> value) {
    checkLiving();
    if (value && placement == Placement::Region) {
        throw std::invalid_argument("A GUI that a navigation screen shows lays out in the area of its stack, so it cannot follow an anchor.");
    }

    anchor = std::move(value);
    spot = {};
}

void Gui::locate(const GuiAnchor::Frame& frame) {
    checkLiving();

    // An anchor whose target is gone may take itself off the GUI while it answers.
    const std::shared_ptr<GuiAnchor> asked = anchor;
    spot = asked ? asked->locate(frame) : GuiAnchor::Spot{};
}

void Gui::skip(Context& context) {
    checkLiving();
    if (std::exchange(arrived, false)) {
        reportMounts(*root);
    }

    const EventScope scope(context, events);
    displayList.clear();
    root->noticeStoppedDrawing(context);
    letUndrawnGo(context);
}

std::size_t Gui::getMotionCount() const {
    checkLiving();
    return motions->getRunningCount();
}

void Gui::collectShared(std::vector<Component*>& found) const {
    checkLiving();
    collectShared(*root, found);
}

void Gui::collectShared(Component& component, std::vector<Component*>& found) {
    if (!component.common.transitionId.empty()) {
        found.push_back(&component);
    }

    for (const auto& child : component.getChildren()) {
        collectShared(*child, found);
    }
}

void Gui::shareFrom(Component& node, const math::Rect2D& source, const math::Rect2D& area, float share) {
    checkLiving();
    motions->shareFrom(node, source, area, share);
}

void Gui::setSharedHidden(Component& node, bool hidden) {
    checkLiving();
    motions->setHidden(node, hidden);
}

// A node that belongs to no GUI, such as a node of a collection cell, answers as the nearest node around it that does.
Component* Gui::hitTest(math::Vec2 point) const {
    checkLiving();
    const std::optional<std::size_t> hit = displayList.hitTest(point);
    const std::span<const DisplayList::Entry> entries = displayList.getEntries();
    for (std::int32_t index = hit ? static_cast<std::int32_t>(*hit) : DisplayList::kNone; index != DisplayList::kNone; index = entries[static_cast<std::size_t>(index)].parent) {
        if (Component* node = nodes.find(entries[static_cast<std::size_t>(index)].node)) {
            return node;
        }
    }

    return nullptr;
}

const EventQueue& Gui::takeEvents() {
    checkLiving();
    delivered.clear();
    delivered.swap(events);
    return delivered;
}

} // namespace haylen::ui
