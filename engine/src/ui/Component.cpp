#include "haylen/ui/Component.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/SimilarName.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/KindEvent.hpp"
#include "haylen/ui/Model.hpp"
#include "haylen/ui/NodeTable.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/input/InputContext.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintStats.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/StyleStats.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "input/EditingKeys.hpp"
#include "text/Editing.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/motion/MotionSet.hpp"
#include "ui/style/StyleReader.hpp"
#include "ui/style/StyleResolver.hpp"

namespace haylen::ui {

Component::~Component() {
    if (departure != nullptr) {
        departure->drag->forget(*this);
    }

    if (motions != nullptr) {
        motions->release(*this);
    }

    if (nodeTable != nullptr) {
        nodeTable->remove(handle);
    }
}

std::vector<std::map<std::string, std::string>> Component::FilesDropped::describeFiles() const {
    std::vector<std::map<std::string, std::string>> described;
    described.reserve(files.size());
    for (const File& file : files) {
        described.push_back({{"path", file.path}, {"name", file.name}});
    }

    return described;
}

float Component::align(Alignment alignment, float start, float available, float size) noexcept {
    switch (alignment) {
    case Alignment::Center:
        return start + (available - size) * 0.5F;
    case Alignment::End:
        return start + available - size;
    default:
        return start;
    }
}

bool Component::takeNamedKey(InputContext& input, const KeyEvent& event) {
    if (std::ranges::find(common.keys, event.key) == common.keys.end()) {
        return false;
    }

    if (isListening(Notice::Key)) {
        const bool down = event.down && !event.cancelled;
        const KeyPressed pressed{.key = std::string(core::EnumNames<input::Key>::name(event.key)), .down = down, .repeat = event.repeat, .shift = event.modifiers.shift, .control = event.modifiers.control, .alt = event.modifiers.alt, .super = event.modifiers.super};
        input.getGui().emit(*this, pressed);
    }

    return true;
}

bool Component::takeNamedAction(InputContext& input, const ActionEvent& event) {
    if (std::ranges::find(common.actions, event.action) == common.actions.end()) {
        return false;
    }

    if (isListening(Notice::Action)) {
        const ActionPressed pressed{.action = std::string(NavigationInput::ActionNames::name(event.action)), .down = event.down && !event.cancelled};
        input.getGui().emit(*this, pressed);
    }

    return true;
}

// A paste that finds no text on the clipboard, such as one of a picture, tells nothing, as in a field.
bool Component::takeClipboardKey(InputContext& input, const KeyEvent& event, const platform::System& system) {
    if (!isListeningToClipboard()) {
        return false;
    }

    const std::optional<input::EditingKeys::Binding> binding = input::EditingKeys::find(event.key, event.modifiers, input::EditingKeys::getConvention(system.getInfo().os));
    if (!binding) {
        return false;
    }

    const bool copies = binding->command == text::Editing::Command::Copy && isListening(Notice::Copy);
    const bool cuts = binding->command == text::Editing::Command::Cut && isListening(Notice::Cut);
    const bool pastes = binding->command == text::Editing::Command::Paste && isListening(Notice::Paste);
    if (!copies && !cuts && !pastes) {
        return false;
    }

    if (!event.down || event.repeat || event.cancelled) {
        return true;
    }

    if (copies) {
        input.getGui().emit(*this, Copied{});
    } else if (cuts) {
        input.getGui().emit(*this, Cut{});
    } else if (std::string text = system.getClipboard(); !text.empty()) {
        input.getGui().emit(*this, Pasted{.text = std::move(text)});
    }

    return true;
}

void Component::setListening(Notice notice, bool value) noexcept {
    listening = value ? listening | toBit(notice) : listening & ~toBit(notice);
    if (notice == Notice::Layout && !value) {
        toldLayout.reset();
    }

    // The next paint tells the pictures that arrived before the node listened.
    if (notice == Notice::Load || notice == Notice::Fail) {
        pictures.clear();
        paintDirty = true;
    }
}

void Component::describe(KindBuilder<Component>& builder) {
    using Common = CommonProperties;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Component").parts({"focusRing"});
    builder.property<&Component::common, &Common::visible>("visible", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&Component::common, &Common::enabled>("enabled", {.invalidation = Invalidation::kStyle | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&Component::common, &Common::tooltip>("tooltip", {.invalidation = Invalidation::kPaint});
    builder.property<&Component::common, &Common::grow>("grow", {.invalidation = Invalidation::kLayout, .min = 0.0, .max = 1000.0, .flags = animated});
    builder.length<&Component::common, &Common::width>("width", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.length<&Component::common, &Common::height>("height", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Component::common, &Common::aspectRatio>("aspectRatio", {.invalidation = Invalidation::kLayout, .min = kMinAspectRatio, .max = kMaxAspectRatio, .flags = {.inspect = true}});
    builder.property<&Component::common, &Common::minWidth>("minWidth", {.invalidation = Invalidation::kLayout, .min = 0.0, .flags = animated});
    builder.property<&Component::common, &Common::maxWidth>("maxWidth", {.invalidation = Invalidation::kLayout, .min = 0.0, .flags = animated});
    builder.property<&Component::common, &Common::minHeight>("minHeight", {.invalidation = Invalidation::kLayout, .min = 0.0, .flags = animated});
    builder.property<&Component::common, &Common::maxHeight>("maxHeight", {.invalidation = Invalidation::kLayout, .min = 0.0, .flags = animated});
    builder.choice<&Component::common, &Common::align>("align", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.custom<&Component::readAnchor, &Component::writeAnchor>("anchor", {.invalidation = Invalidation::kLayout});
    builder.choice<&Component::common, &Common::anchorArea>("anchorTo", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Component::common, &Common::margin>("margin", {.invalidation = Invalidation::kLayout});
    builder.choice<&Component::common, &Common::position>("position", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.custom<&Component::readInset, &Component::writeInset>("inset", {.invalidation = Invalidation::kLayout});
    builder.property<&Component::common, &Common::zIndex>("zIndex", {.invalidation = Invalidation::kPaint, .min = kMinZIndex, .max = kMaxZIndex, .flags = inspected});
    builder.choice<&Component::common, &Common::overflow>("overflow", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.choice<&Component::common, &Common::pointer>("pointer", {.invalidation = Invalidation::kNone, .flags = inspected});
    builder.choice<&Component::common, &Common::direction>("direction", {.invalidation = Invalidation::kStyle, .flags = inspected});
    builder.property<&Component::common, &Common::language>("language", {.invalidation = Invalidation::kStyle, .flags = inspected});
    builder.property<&Component::common, &Common::maxTextScale>("maxTextScale", {.invalidation = Invalidation::kStyle, .min = 1.0, .flags = inspected});
    builder.property<&Component::common, &Common::touchTarget>("touchTarget", {.invalidation = Invalidation::kPaint, .min = 0.0, .flags = inspected});
    builder.property<&Component::common, &Common::theme>("theme", {.invalidation = Invalidation::kStyle, .flags = inspected});
    builder.property<&Component::common, &Common::variant>("variant", {.invalidation = Invalidation::kStyle, .flags = inspected});
    builder.custom<&Component::readClasses, &Component::writeClasses>("class", {.invalidation = Invalidation::kStyle});
    builder.custom<&Component::readStyle, &Component::writeStyle>("style", {.invalidation = Invalidation::kPaint});
    builder.custom<&Component::readBind, &Component::writeBind>("bind");
    builder.custom<&Component::readAnimateLayout, &Component::writeAnimateLayout>("animateLayout");
    builder.property<&Component::common, &Common::transitionId>("transitionId", {.flags = inspected});
    builder.choice<&Component::common, &Common::cursor>("cursor", {.flags = inspected});
    builder.property<&Component::common, &Common::focusable>("focusable", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.choice<&Component::common, &Common::focusMode>("focusMode", {.flags = inspected});
    builder.property<&Component::common, &Common::autofocus>("autofocus", {.flags = inspected});
    builder.property<&Component::common, &Common::focusScope>("focusScope", {.flags = inspected});
    builder.property<&Component::common, &Common::focusRing>("focusRing", {.flags = inspected});
    builder.choice<&Component::common, &Common::focusWrap>("focusWrap", {.flags = inspected});
    for (const std::string_view key : kNeighborKeys) {
        builder.custom<&Component::readNeighbor, &Component::writeNeighbor>(std::string(key));
    }

    builder.custom<&Component::readKeys, &Component::writeKeys>("keys");
    builder.custom<&Component::readActions, &Component::writeActions>("actions");
    builder.property<&Component::common, &Common::draggable>("draggable", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Component::common, &Common::dragType>("dragType", {.flags = inspected});
    builder.custom<&Component::readAccepts, &Component::writeAccepts>("accepts");
    builder.property<&Component::common, &Common::accessibilityLabel>("accessibilityLabel", {.invalidation = Invalidation::kAccessibility});
    builder.property<&Component::common, &Common::accessibilityHint>("accessibilityHint", {.invalidation = Invalidation::kAccessibility});
    builder.property<&Component::common, &Common::accessibilityRoleDescription>("accessibilityRoleDescription", {.invalidation = Invalidation::kAccessibility});
    builder.property<&Component::common, &Common::accessibilityHidden>("accessibilityHidden", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.choice<&Component::common, &Common::accessibilityRole>("accessibilityRole", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.choice<&Component::common, &Common::accessibilityLive>("accessibilityLive", {.invalidation = Invalidation::kAccessibility, .flags = inspected});
    builder.event<Mounted>().event<Unmounted>().event<Shown>().event<Hidden>().event<Hovered>().event<Moved>().event<Pressed>().event<Released>().event<LongPressed>().event<ViewEntered>().event<ViewLeft>().event<Swiped>().event<PinchStarted>().event<Pinched>().event<PinchEnded>().event<Dragged>().event<Scrolled>().event<KeyPressed>().event<ActionPressed>().event<Focused>().event<Blurred>().event<Cancelled>().event<AccessibilityActed>();
    builder.event<DragStarted>().event<DragEntered>().event<DraggedOver>().event<DragLeft>().event<Dropped>().event<DragEnded>();
    builder.event<LaidOut>();
    builder.event<TransitionEnded>();
    builder.event<SelectionChanged>();
    builder.event<Copied>().event<Cut>().event<Pasted>();
    builder.event<FilesEntered>().event<FilesOver>().event<FilesLeft>().event<FilesDropped>();
    builder.event<Loaded>().event<LoadFailed>();
}

void Component::readAnchor(PropertyReader& reader, std::string_view name, Invalidation what) {
    std::string anchor;
    reader.read(name, what, anchor);
    if (anchor == "none") {
        common.anchor.reset();
    } else if (!anchor.empty()) {
        common.anchor = Anchor::fromName(anchor);
        if (!common.anchor) {
            reader.fail(name, "must be \"none\" or an anchor name such as \"topLeft\", \"center\" or \"stretchHorizontal\"");
        }
    }
}

core::Json Component::writeAnchor(std::string_view) const {
    return common.anchor ? core::Json(common.anchor->getName()) : core::Json("none");
}

// An inset may reach past the side of its container, so its sides take negative distances too.
void Component::readInset(PropertyReader& reader, std::string_view name, Invalidation what) {
    reader.read(name, what, common.inset, PropertyReader::Sign::Any);
}

core::Json Component::writeInset(std::string_view) const {
    return PropertyWriter::toJson(common.inset);
}

// The parts a style names must be parts of the kind, and a style that changes marks what its changes reach.
void Component::readStyle(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (value->is_null()) {
        setStyle(nullptr);
        return;
    }

    const std::string path = reader.getQualifiedName(name);
    ComponentStyle style = ComponentStyle::fromJson(*value, path);
    style.requireKind(getKindDescriptor(), path);
    setStyle(std::make_shared<const ComponentStyle>(std::move(style)));
}

// A binding names a property of the kind, never `bind` itself, and a field of the model of the GUI.
void Component::readBind(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::vector<std::pair<std::string, std::string>> found;
    bool valid = value->is_object();
    for (auto entry = value->begin(); valid && entry != value->end(); ++entry) {
        valid = entry.key() != name && getKindDescriptor().findProperty(entry.key()) != nullptr && entry->is_string() && !entry->get_ref<const std::string&>().empty();
        if (valid) {
            found.emplace_back(entry.key(), entry->get<std::string>());
        }
    }

    if (!valid) {
        reader.fail(name, "must map properties of the node to fields of the model of its GUI, such as \"{value = 'volume'}\"");
    }

    common.bindings = std::move(found);
}

core::Json Component::writeBind(std::string_view) const {
    if (common.bindings.empty()) {
        return {};
    }

    core::Json bind = core::Json::object();
    for (const auto& [property, field] : common.bindings) {
        bind[property] = field;
    }

    return bind;
}

void Component::writeBound() const {
    Model* model = guiModel != nullptr ? guiModel->get() : nullptr;
    if (model == nullptr || common.bindings.empty()) {
        return;
    }

    core::Json values = core::Json::object();
    getKindDescriptor().writePlayerValues(*this, values);
    for (const auto& [property, field] : common.bindings) {
        if (const auto found = values.find(property); found != values.end()) {
            model->set(field, *found);
        }
    }
}

// The bound fields take the values before the event waits, as they do for the events of the engine.
void Component::emit(std::string_view event, core::Variant fields) {
    const std::span<const std::string> named = kindDescriptor->getNamedEvents();
    if (std::ranges::find(named, event) == named.end()) {
        throw std::invalid_argument(std::format("The kind of a \"{}\" node names no event \"{}\". Name it in the \"events\" of the kind.{}", getKind(), event, core::SimilarName::ask(event, named)));
    }

    const KindEvent told(getKind(), event, std::move(fields));
    const Component* root = this;
    while (root->parent != nullptr) {
        root = root->parent;
    }

    Component* collection = root->cellHolder;
    const Component* holder = collection != nullptr ? collection : this;
    while (holder != nullptr && holder->guiEvents == nullptr) {
        holder = holder->getAround();
    }

    if (holder == nullptr) {
        throw std::invalid_argument(std::format("The \"{}\" node belongs to no GUI, so nobody hears its event \"{}\".", getKind(), event));
    }

    if (collection == nullptr) {
        writeBound();
        holder->guiEvents->push(id, told);
    } else if (const NodeEvent::Cell* cell = collection->nameCell(*root, *this)) {
        holder->guiEvents->push(collection->id, told, cell);
    } else {
        throw std::invalid_argument(std::format("The cell of the \"{}\" node shows no item now, so nobody hears its event \"{}\".", getKind(), event));
    }

    invalidate(Invalidation::kLayout | Invalidation::kAccessibility);
}

// The keys and the actions are lists of their names, such as `{"enter", "f2"}` and `{"uiAccept"}`.
void Component::readKeys(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::vector<input::Key> found;
    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list of key names, such as \"enter\" or \"f2\"");
    }

    for (const core::Json& entry : *value) {
        const std::optional<input::Key> named = entry.is_string() ? core::EnumNames<input::Key>::fromName(entry.get_ref<const std::string&>()) : std::nullopt;
        if (!named || *named == input::Key::Unknown) {
            reader.fail(name, "must be a list of key names, such as \"enter\" or \"f2\"");
        }

        found.push_back(*named);
    }

    common.keys = std::move(found);
}

core::Json Component::writeKeys(std::string_view) const {
    core::Json list = core::Json::array();
    for (const input::Key listed : common.keys) {
        list.push_back(core::EnumNames<input::Key>::name(listed));
    }

    return list;
}

void Component::readActions(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::vector<NavigationInput::Action> found;
    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list of navigation action names, such as \"uiAccept\" or \"uiCancel\"");
    }

    for (const core::Json& entry : *value) {
        const std::optional<NavigationInput::Action> action = entry.is_string() ? NavigationInput::ActionNames::fromName(entry.get_ref<const std::string&>()) : std::nullopt;
        if (!action) {
            reader.fail(name, "must be a list of navigation action names, such as \"uiAccept\" or \"uiCancel\"");
        }

        found.push_back(*action);
    }

    common.actions = std::move(found);
}

core::Json Component::writeActions(std::string_view) const {
    core::Json list = core::Json::array();
    for (const NavigationInput::Action action : common.actions) {
        list.push_back(NavigationInput::ActionNames::name(action));
    }

    return list;
}

Component::CommonProperties Component::makeEntryDefaults(bool draggable) {
    CommonProperties defaults;
    defaults.draggable = draggable;
    defaults.accepts.push_back(defaults.dragType);
    return defaults;
}

Component::CommonProperties Component::makeLeftToRightDefaults() {
    CommonProperties defaults;
    defaults.direction = Direction::LeftToRight;
    return defaults;
}

// The types that a target accepts are a list of names, such as `{"card"}`.
void Component::readAccepts(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list of the types of drag and drop that the node takes, such as \"card\"");
    }

    std::vector<std::string> found;
    for (const core::Json& entry : *value) {
        if (!entry.is_string() || entry.get_ref<const std::string&>().empty()) {
            reader.fail(name, "must be a list of the types of drag and drop that the node takes, such as \"card\"");
        }

        found.push_back(entry.get<std::string>());
    }

    common.accepts = std::move(found);
}

core::Json Component::writeAccepts(std::string_view) const {
    return core::Json(common.accepts);
}

// A class is a name, a list of names or a string of names separated by spaces, which the theme styles in their order.
void Component::readClasses(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    std::vector<std::string> names;
    if (value->is_string()) {
        const std::string& text = value->get_ref<const std::string&>();
        for (std::size_t start = 0; start < text.size();) {
            const std::size_t space = std::min(text.find(' ', start), text.size());
            if (space > start) {
                names.push_back(text.substr(start, space - start));
            }

            start = space + 1;
        }
    } else if (PropertyReader::isList(*value)) {
        for (const core::Json& entry : *value) {
            if (!entry.is_string() || entry.get_ref<const std::string&>().empty() || entry.get_ref<const std::string&>().find(' ') != std::string::npos) {
                reader.fail(name, "must be a class name, a list of class names or names separated by spaces");
            }

            names.push_back(entry.get<std::string>());
        }
    } else if (!value->is_null()) {
        reader.fail(name, "must be a class name, a list of class names or names separated by spaces");
    }

    common.classes = std::move(names);
}

// The layout of the children animates with `true`, which takes the `motion.medium` duration and the `motion.standard` easing of the theme, or with a transition as the style takes it, and stops with `false`.
void Component::readAnimateLayout(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (value->is_boolean() || value->is_null()) {
        common.animateLayout.reset();
        if (value->is_boolean() && value->get<bool>()) {
            common.animateLayout = Transition{.durationToken = Theme::Duration::Medium, .easeToken = Theme::Easing::Standard};
        }

        return;
    }

    if (value->is_object() && value->contains("properties")) {
        reader.fail(name, "takes a transition without \"properties\", since it moves the places of the children");
    }

    common.animateLayout = StyleReader::readTransition(reader, name, *value);
}

core::Json Component::writeAnimateLayout(std::string_view) const {
    return common.animateLayout.has_value();
}

core::Json Component::writeClasses(std::string_view) const {
    if (common.classes.empty()) {
        return {};
    }

    return common.classes.size() == 1 ? core::Json(common.classes.front()) : core::Json(common.classes);
}

void Component::setStyle(std::shared_ptr<const ComponentStyle> value) {
    const Invalidation changed = ComponentStyle::compare(common.style.get(), value.get());
    const bool roles = (common.style != nullptr && common.style->getRoles() != nullptr) || (value != nullptr && value->getRoles() != nullptr);
    common.style = std::move(value);
    clearStyles(roles);
    invalidate(changed);
}

core::Json Component::writeStyle(std::string_view) const {
    return common.style != nullptr ? common.style->getDefinition() : core::Json();
}

std::size_t Component::toNeighborIndex(std::string_view key) noexcept {
    return static_cast<std::size_t>(std::ranges::find(kNeighborKeys, key) - kNeighborKeys.begin());
}

void Component::readNeighbor(PropertyReader& reader, std::string_view name, Invalidation what) {
    reader.read(name, what, common.focusNeighbors[toNeighborIndex(name)]);
}

core::Json Component::writeNeighbor(std::string_view name) const {
    const std::string& neighbor = common.focusNeighbors[toNeighborIndex(name)];
    return neighbor.empty() ? core::Json() : core::Json(neighbor);
}

core::Json Component::getProperties() const {
    return kindDescriptor->write(*this);
}

// The properties of a kind of C++ settle as the accessors of their type write them, and those of a kind added while the app runs settle here, since their accessors write an object of a plugin or a script.
void Component::writeProperty(const core::TypeDescriptor::Property& property, const core::Variant& value) {
    const bool shown = common.visible;
    property.write(getTarget(), value);
    if (shown && !common.visible) {
        dropFocusRequests();
    }

    for (const KindDescriptor::Property& described : kindDescriptor->getProperties()) {
        if (described.getContext() == &property) {
            settleChange(described);
            return;
        }
    }
}

void Component::settleChange(const KindDescriptor::Property& property) {
    childrenStale = true;
    const PropertyReader changed(getKind(), property.getName());
    completeProperties(changed);
    if (property.getInvalidation().has(Invalidation::kStyle)) {
        clearStyles(true);
    }

    invalidate(property.getInvalidation());
}

// The theme and the roles of the layers of the node come first, each over the one before, since its style resolves with the colors they give, and the roles of its text go over them for the node and the nodes inside it.
int Component::pushStyle(Context& context, bool drawing, bool measuring) {
    int count = 0;
    if (!common.theme.empty()) {
        context.pushStyle(common.theme, nullptr, drawing);
        ++count;
    }

    followThemes(context);
    for (const std::shared_ptr<const Style>& roles : styleCache->getRoles()) {
        context.pushStyle({}, roles.get(), drawing);
        ++count;
    }

    updateStyle(context, measuring);
    return count + pushText(context, drawing);
}

int Component::pushText(Context& context, bool drawing) {
    pushedText = getStyle().getTextRoles();
    if (pushedText == nullptr) {
        return 0;
    }

    context.pushStyle({}, pushedText.get(), drawing);
    return 1;
}

int Component::popText(Context& context) {
    if (pushedText == nullptr) {
        return 0;
    }

    context.popStyle();
    pushedText.reset();
    return 1;
}

void Component::popStyles(Context& context, int count) {
    for (int index = 0; index < count; ++index) {
        context.popStyle();
    }
}

// A node that sets its direction or language measures and draws itself and its children in them.
bool Component::pushWriting(Context& context) const {
    if (common.direction == Direction::Inherit && common.language.empty()) {
        return false;
    }

    const std::optional<text::Direction> direction = common.direction == Direction::Inherit ? std::nullopt : std::optional(common.direction == Direction::LeftToRight ? text::Direction::LeftToRight : text::Direction::RightToLeft);
    context.pushWriting(direction, common.language.empty() ? std::nullopt : std::optional<std::string>(common.language));
    return true;
}

Invalidation Component::apply(const core::Json& properties) {
    const bool shown = common.visible;
    PropertyReader reader(properties, getKind(), appliedKeys);
    kindDescriptor->read(reader, *this);
    completeProperties(reader);
    reader.finish();
    layoutCache.invalidate();
    if (shown && !common.visible) {
        dropFocusRequests();
    }

    if (reader.getInvalidation().has(Invalidation::kStyle)) {
        clearStyles(true);
    }

    return reader.getInvalidation();
}

void Component::invalidate(Invalidation what) {
    if (what.has(Invalidation::kStyle | Invalidation::kStructure)) {
        what |= Invalidation::kLayout;
    }

    if (what.has(Invalidation::kLayout)) {
        what |= Invalidation::kPaint;
    }

    if (what.isEmpty()) {
        return;
    }

    if (what.has(Invalidation::kPaint)) {
        paintDirty = true;
    }

    if (invalidation.isEmpty() && changedNodes != nullptr) {
        changedNodes->push_back(handle);
    }

    invalidation |= what;

    // A change of a property may change how the node sits in its parent, such as its size or its margin, so the layout starts from the parent.
    if (what.has(Invalidation::kLayout)) {
        markLayout(true);
    }

    // The nodes inside read the theme, the style, the direction, the language and the text scale of the node, so a change of one of them forgets their measures too.
    if (what.has(Invalidation::kStyle)) {
        forgetInnerLayouts();
    }
}

void Component::forgetInnerLayouts() {
    for (const std::unique_ptr<Component>& child : children) {
        child->layoutCache.invalidate();
        child->forgetInnerLayouts();
    }

    // clang-format off
    visitHeld([](Component& held) {
        held.layoutCache.invalidate();
        held.forgetInnerLayouts();
    });
    // clang-format on
}

void Component::invalidateLayout() {
    markLayout(false);
}

bool Component::isRelayoutBoundary() const noexcept {
    const bool fixedWidth = getFixedWidth().has_value() || (getFixedHeight().has_value() && common.aspectRatio.has_value());
    const bool fixedHeight = getFixedHeight().has_value() || (getFixedWidth().has_value() && common.aspectRatio.has_value());
    const bool inGui = relayoutRoots != nullptr;
    return parent == nullptr || (inGui && (isFloating() || (fixedWidth && fixedHeight && grownWidth == 0.0F)));
}

// The walk forgets the measures of every node it passes and stops at the first relayout boundary, which its GUI lays out again in the next frame in the rectangle it had. A node of a collection cell has no GUI, so its walk reaches the root of the cell, which its collection measures and arranges every frame.
void Component::markLayout(bool fromParent) {
    layoutCache.invalidate();
    Component* boundary = this;
    if (fromParent || !isRelayoutBoundary()) {
        for (Component* node = parent; node != nullptr; node = node->parent) {
            node->layoutCache.invalidate();
            boundary = node;
            if (node->isRelayoutBoundary()) {
                break;
            }
        }
    }

    if (boundary->relayoutRoots != nullptr && !boundary->relayoutListed) {
        boundary->relayoutRoots->push_back(boundary->handle);
        boundary->relayoutListed = true;
    }
}

// The states that the node and its parts gathered while it drew replace those of the last frame. A change of the pointer, the presses or the focus records the highlight and the focus ring again, and a change of any other state, such as a check box that the person checked, records the whole paint.
void Component::commitInteraction(Context& context, std::size_t firstTarget) {
    using State = InteractionState::State;
    FocusNavigator& focus = context.getFocus();
    const bool focusWithin = focus.findFocusedSince(firstTarget).has_value();
    const bool ownFocus = focus.getFocusedTarget() == drawId;
    const bool focused = (focusWithin && isFocusable() && children.empty()) || ownFocus;
    pendingInteraction.set(State::Disabled, !isEnabled());
    pendingInteraction.set(State::FocusWithin, focusWithin);
    pendingInteraction.set(State::Focused, focused);
    pendingInteraction.set(State::FocusVisible, focused && focus.isRingVisible());

    if (pendingInteraction != interaction) {
        if (isPaintInteractive() || getSteadyState(pendingInteraction) != getSteadyState(interaction)) {
            paintDirty = true;
        }

        interaction = pendingInteraction;
        highlightDirty = true;
    }

    if (pendingPartSignature.getValue() != partSignature) {
        partSignature = pendingPartSignature.getValue();
        highlightDirty = true;
        paintDirty = paintDirty || isPaintInteractive();
    }

    pendingInteraction.clear();
    pendingPartSignature = {};
}

InteractionState Component::getSteadyState(InteractionState state) noexcept {
    using State = InteractionState::State;
    for (const State moving : {State::Hovered, State::Pressed, State::Focused, State::FocusVisible, State::FocusWithin}) {
        state.set(moving, false);
    }

    return state;
}

void Component::addPartState(ItemStack::Id item, const InteractionState& state) noexcept {
    using State = InteractionState::State;
    const std::uint64_t pressed = state.has(State::Pressed) ? 2U : 0U;
    const std::uint64_t value = (std::uint64_t{item} << 2U) | pressed | (state.has(State::Hovered) ? 1U : 0U);
    pendingPartSignature.mix(value);
}

void Component::setFocusRing(const math::Rect2D& ring, float radius, bool clipped, std::shared_ptr<const graphics2d::PolygonShape2D> polygon) noexcept {
    pendingFocusRing = FocusRing{.bounds = ring, .radius = radius, .clipped = clipped, .polygon = std::move(polygon)};
}

std::shared_ptr<const graphics2d::PolygonShape2D> Component::getPolygon() const noexcept {
    if (transform->polygon != nullptr) {
        return transform->polygon;
    }

    return getStyle().getNode().box.polygon;
}

DrawList& Component::beginLayer(PaintLayer layer) {
    DrawList& list = paintStore->layers[static_cast<std::size_t>(layer)];
    list.clear();
    return list;
}

// The paint of the node replays where the node draws, moved from the place of its layout to the place it draws in, under its children with the layers that it does not place after them, and then over them.
void Component::playPaint(Context& context, bool beforeChildren) {
    const math::Vec2 offset = drawnBounds.getMin() - layoutBounds.getMin();
    if (beforeChildren) {
        context.playNode(paintStore, paintStore->content, paintStore->layers, DrawListPlayer::Part::BeforeChildren, offset);
        return;
    }

    // A node that records its paint again at the end of this frame may paint over its children only then, and the frame replays the paint it records.
    if (isRepaintDue(context) || paintStore->content.findChildren() < paintStore->content.size()) {
        context.playNode(paintStore, paintStore->content, paintStore->layers, DrawListPlayer::Part::AfterChildren, offset);
    }
}

math::Rect2D Component::getPaintArea() const noexcept {
    return {layoutBounds.x, layoutBounds.y, drawnBounds.width, drawnBounds.height};
}

bool Component::isRepaintDue(const Context& context) const noexcept {
    return paintDirty || getPaintArea() != paintBounds || context.getPaintRevision() != paintRevision || (paintReadsScale && drawnScale != paintedScale);
}

// The node records its paint at the end of the frame it drew in, once its parts told their states, and only what changed: its paint, its highlight or its focus ring.
void Component::recordPaint(Context& context) {
    const math::Rect2D area = getPaintArea();
    const math::Insets padding = getStylePadding();
    const bool repainting = isRepaintDue(context);
    if (transform->polygon != recordedPolygon) {
        recordedPolygon = transform->polygon;
        highlightDirty = true;
    }

    const Context::PictureListening listeningNode(context, isListeningToPictures() ? this : nullptr);
    if (repainting) {
        std::ranges::fill(pictures | std::views::transform(&Picture::shown), false);
    }

    PaintStats& stats = context.getPaintStats();
    if (repainting) {
        ++stats.records;
    } else if (highlightDirty) {
        ++stats.highlights;
    } else {
        ++stats.kept;
    }

    if (repainting) {
        paintDirty = false;
        highlightDirty = true;
        paintBounds = area;
        paintRevision = context.getPaintRevision();
        ++paintRecords;
        paintStore->content.clear();
        PaintContext paintContext(context, area, padding, drawnBounds.getMin() - layoutBounds.getMin());
        Painter painter(paintStore->content);
        const Context::PaintScale scale(context, drawnScale);
        paint(paintContext, painter);
        paintedScale = drawnScale;
        paintReadsScale = scale.isRead();
    }

    if (highlightDirty) {
        highlightDirty = false;
        PaintContext paintContext(context, area, padding, drawnBounds.getMin() - layoutBounds.getMin());
        Painter painter(beginLayer(PaintLayer::Highlight));
        Surfaces::drawBox(painter, context, area, getStyle().getNode(), getPolygon());
        paintHighlight(paintContext, painter);
    }

    recordFocusRing(context, repainting);
    if (isListeningToPictures()) {
        reportPictures(context, repainting);
    }
}

void Component::notePicture(std::string_view path, math::Vec2 size, const core::Failure* failure) {
    auto found = std::ranges::find(pictures, path, &Picture::path);
    if (found == pictures.end()) {
        found = pictures.insert(pictures.end(), Picture{.path = std::string(path), .size = {}, .code = {}, .message = {}});
    }

    found->shown = true;
    const bool arrived = failure == nullptr && size.x > 0.0F && size.y > 0.0F;
    const bool changed = arrived ? found->size != size : failure != nullptr && found->message != failure->message;
    if (!changed) {
        return;
    }

    found->size = arrived ? size : math::Vec2{};
    found->code = arrived ? std::string() : failure->code;
    found->message = arrived ? std::string() : failure->message;
    found->untold = true;
}

void Component::reportPictures(Context& context, bool repainted) {
    if (repainted) {
        std::erase_if(pictures, [](const Picture& picture) { return !picture.shown; });
    }

    for (Picture& picture : pictures) {
        if (!std::exchange(picture.untold, false)) {
            continue;
        }

        if (!picture.message.empty() && isListening(Notice::Fail)) {
            context.emit(*this, LoadFailed{.path = picture.path, .code = picture.code, .message = picture.message});
        } else if (picture.message.empty() && isListening(Notice::Load)) {
            context.emit(*this, Loaded{.path = picture.path, .width = picture.size.x, .height = picture.size.y});
        }
    }
}

// The ring lies in UI coordinates while the node draws and records in the coordinates of its layout, so a ring that only scrolls with its node records nothing, while a node that records its paint again records its ring too, which follows the theme.
void Component::recordFocusRing(Context& context, bool repainting) {
    std::optional<FocusRing> ring = std::exchange(pendingFocusRing, std::nullopt);
    if (ring) {
        ring->bounds = ring->bounds.translated(layoutBounds.getMin() - drawnBounds.getMin());
    }

    if (ring == focusRing && (!repainting || !ring)) {
        return;
    }

    focusRing = ring;
    Painter painter(beginLayer(PaintLayer::Focus));
    if (focusRing) {
        Widgets::paintFocusRing(painter, context, focusRing->bounds, focusRing->radius, focusRing->clipped, getPartStyle("focusRing").box.outline, focusRing->polygon);
    }
}

float Component::getBoundedWidth(float width) const noexcept {
    const ResolvedStyle::Part& own = getStyle().getNode();
    const float minimum = own.minWidth.value_or(common.minWidth);
    return std::clamp(width, minimum, std::max(minimum, own.maxWidth.value_or(common.maxWidth)));
}

float Component::getBoundedHeight(float height) const noexcept {
    const ResolvedStyle::Part& own = getStyle().getNode();
    const float minimum = own.minHeight.value_or(common.minHeight);
    return std::clamp(height, minimum, std::max(minimum, own.maxHeight.value_or(common.maxHeight)));
}

float Component::clampWidth(float outer) const noexcept {
    const float margin = getMarginWidth();
    const std::optional<float> fixed = getFixedWidth(outer - margin);
    return fixed ? *fixed + margin : getBoundedWidth(outer - margin) + margin;
}

float Component::clampHeight(float outer) const noexcept {
    const float margin = getMarginHeight();
    const std::optional<float> fixed = getFixedHeight();
    return fixed ? *fixed + margin : getBoundedHeight(outer - margin) + margin;
}

float Component::boundWidth(float outer) const noexcept {
    const float margin = getMarginWidth();
    return getBoundedWidth(outer - margin) + margin;
}

float Component::boundHeight(float outer) const noexcept {
    const float margin = getMarginHeight();
    return getBoundedHeight(outer - margin) + margin;
}

math::Vec2 Component::measure(LayoutContext& layout, const Constraints& constraints) {
    if (!common.visible || isFloating()) {
        baseline.reset();
        return {};
    }

    LayoutStats& stats = layout.getStats();
    if (const LayoutCache::Measure* kept = layoutCache.find(layout, constraints)) {
        ++stats.cacheHits;
        baseline = kept->baseline;
        return kept->size;
    }

    ++stats.measures;
    Context& context = layout.getContext();
    const Context::ReadingScope reading(context, getKindDescriptor().getThemeUse().reads);
    const Context::TextScaleScope textScale(context, common.maxTextScale);
    const bool writing = pushWriting(context);
    const int styled = pushStyle(context, false, true);

    // The style of the node sets its margin and sizes over its properties, and its padding takes room around what the kind measures.
    const math::Insets padding = getStylePadding();
    const float least = measureLeastWidth(context);
    leastWidth = least > 0.0F ? least + padding.getHorizontal() : 0.0F;
    grownWidth = context.getTextScale() > 1.0F ? leastWidth : 0.0F;
    const float marginWidth = getMarginWidth();
    const float marginHeight = getMarginHeight();
    const float availableWidth = constraints.getAvailableWidth();
    const float inner = std::max(0.0F, availableWidth - marginWidth);
    const std::optional<float> fixedWidth = getFixedWidth(inner);
    const std::optional<float> fixedHeight = getFixedHeight();

    // A parent that gives the node an exact width draws it there, so its content measures at that width and not at the width of its own. A node that holds others gives them its whole width, so a row that just fits keeps its children on one line, and a node of its own content measures it in the pixels that it surely draws in.
    const bool exactWidth = constraints.getWidthMode() == Constraints::Mode::Exactly;
    const float room = std::max(0.0F, (fixedWidth && !exactWidth ? *fixedWidth : getBoundedWidth(inner)) - padding.getHorizontal());
    const float offered = children.empty() ? layout.getDrawnWidth(room, padding.getHorizontal()) : room;
    const float availableHeight = constraints.isHeightBounded() ? std::max(0.0F, constraints.getAvailableHeight() - marginHeight) : Constraints::kUnbounded;
    const float offeredHeight = std::max(0.0F, fixedHeight.value_or(getBoundedHeight(availableHeight)) - padding.getVertical());

    // The content knows its height when the parent offers one or the node sets its own height or a largest height, so a column that wraps breaks its lines at it.
    const bool heightKnown = constraints.isHeightBounded() || fixedHeight || getBoundedHeight(Constraints::kUnbounded) < Constraints::kUnbounded;
    const Constraints content = heightKnown ? Constraints::atMost({offered, offeredHeight}) : Constraints::forWidth(offered);
    pendingBaseline.reset();
    const math::Vec2 measured = measureContent(layout, content) + math::Vec2{padding.getHorizontal(), padding.getVertical()};
    popStyles(context, styled);

    if (writing) {
        context.popWriting();
    }

    // What the content measures rounds up to whole pixels, so the edges that the arrange rounds never cut a pixel of it, such as the end of a line of text that then would wrap or shrink, while the width it was offered still bounds it.
    const math::Vec2 whole{std::min(layout.ceilX(measured.x), std::max(measured.x, offered + padding.getHorizontal())), layout.ceilY(measured.y)};
    math::Vec2 size{fixedWidth.value_or(getBoundedWidth(whole.x)), fixedHeight.value_or(getBoundedHeight(whole.y))};

    // A node with an aspect ratio takes its height from its width, its width from a fixed height, or the whole width it is offered when neither is fixed.
    if (common.aspectRatio) {
        const float ratio = *common.aspectRatio;
        if (fixedHeight && !fixedWidth) {
            size.x = getBoundedWidth(*fixedHeight * ratio);
        } else {
            size.x = fixedWidth.value_or(inner < Constraints::kUnbounded ? getBoundedWidth(inner) : size.x);
            size.y = getBoundedHeight(size.x / ratio);
        }
    }

    // A parent that gives the node an exact size gets that size whatever the content asks for.
    if (exactWidth) {
        size.x = std::max(0.0F, constraints.getAvailableWidth() - marginWidth);
    }

    if (constraints.getHeightMode() == Constraints::Mode::Exactly) {
        size.y = std::max(0.0F, constraints.getAvailableHeight() - marginHeight);
    }

    const math::Vec2 outer{size.x + marginWidth, size.y + marginHeight};
    baseline = pendingBaseline ? std::optional<float>(getMarginTop() + padding.top + *pendingBaseline) : std::nullopt;
    layoutCache.store(layout, constraints, outer, baseline);
    return outer;
}

math::Vec2 Component::measureWithin(LayoutContext& layout, float width) {
    const math::Vec2 measured = measure(layout, Constraints::forWidth(width));
    return {std::min(measured.x, clampWidth(width)), measured.y};
}

// The edges of the bounds land on the pixels of the screen, so neighbors that share an edge never leave a gap between them, and the bounds keep the aspect ratio of the node.
void Component::arrange(LayoutContext& layout, const math::Rect2D& rect) {
    if (!common.visible) {
        return;
    }

    if (!layout.isForced() && layoutCache.isArranged(layout, rect)) {
        return;
    }

    ++layout.getStats().arranges;
    Context& context = layout.getContext();
    math::Rect2D bounds = rect.inset(getMargin(context.isRightToLeft()));
    if (common.aspectRatio) {
        const math::Rect2D fitted = fitAspect(bounds, *common.aspectRatio);
        bounds = {layout.alignX(Alignment::Center, bounds.x, bounds.width, fitted.width), layout.alignY(Alignment::Center, bounds.y, bounds.height, fitted.height), fitted.width, fitted.height};
    }

    // A node that drew before, or that takes the place of a node of its key, knows where it was, which its children slide relative to while it arranges them.
    const bool placed = drawnFrame != 0 || handedBounds.has_value();
    const math::Rect2D previous = handedBounds.value_or(layoutBounds);
    handedBounds.reset();
    const math::Rect2D arranged = layoutBounds;
    layoutBounds = layout.roundEdges(bounds);
    if (layout.isAhead() && !isFloating()) {
        moveAhead(context, arranged);
    }

    layoutCache.setArranged(layout, rect);
    arrangedFrom = previous.getMin();

    const Context::ReadingScope reading(context, getKindDescriptor().getThemeUse().reads);
    const Context::TextScaleScope textScale(context, common.maxTextScale);
    const bool writing = pushWriting(context);
    const int styled = pushStyle(context, false, true);
    // The children lie at their places in the unrounded node, so the edges of every node round once, from where they lie in the GUI, and nothing drifts through containers inside one another.
    arrangeContent(layout, bounds.inset(getStylePadding()));
    arrangeDetachedChildren(layout, bounds);
    popStyles(context, styled);

    if (writing) {
        context.popWriting();
    }

    arrangedFrom = layoutBounds.getMin();
    if (placed && motions != nullptr && parent != nullptr && parent->common.animateLayout) {
        slideFrom(layout, previous);
    }
}

bool Component::drewLast(const Context& context) const noexcept {
    return drawnFrame != 0 && drawnFrame + 1 >= context.getFrame();
}

void Component::moveAhead(Context& context, const math::Rect2D& arranged) {
    if (!drewLast(context)) {
        return;
    }

    const math::Vec2 drawn = drawnBounds.getMin() - arranged.getMin();
    const math::Vec2 unlifted = unliftedBounds.getMin() - arranged.getMin();
    drawnBounds = layoutBounds.translated(drawn);
    unliftedBounds = layoutBounds.translated(unlifted);
    aheadFrame = context.getFrame();
}

void Component::forgetUnplaced(const Context& context) {
    if (!isFloating() && drewLast(context) && aheadFrame != context.getFrame()) {
        drawnBounds = {};
        unliftedBounds = {};
    }

    for (const auto& child : children) {
        child->forgetUnplaced(context);
    }
}

// The node slides by how far it moved and grew relative to its parent, so a parent that moves as a whole, such as a page that scrolls or slides, moves its children without a slide of their own.
void Component::slideFrom(LayoutContext& layout, const math::Rect2D& previous) {
    const math::Vec2 before = previous.getCenter() - parent->arrangedFrom;
    const math::Vec2 after = layoutBounds.getCenter() - parent->layoutBounds.getMin();
    const math::Vec2 offset = before - after;
    const math::Vec2 scale{layoutBounds.width > 0.0F ? previous.width / layoutBounds.width : 1.0F, layoutBounds.height > 0.0F ? previous.height / layoutBounds.height : 1.0F};
    Context& context = layout.getContext();
    Transition transition = *parent->common.animateLayout;
    transition.resolveTokens(context.getTheme());
    motions->moveLayout(*this, offset, scale, transition, context.getConditions().has(StyleKey::Condition::ReducedMotion));
}

// Children outside the flow lie over their parent: anchored ones where their anchor places them, floating ones from the position of the parent, and absolute ones at their inset from its sides.
void Component::arrangeDetachedChildren(LayoutContext& layout, const math::Rect2D& bounds) {
    for (const auto& child : children) {
        if (!child->common.visible) {
            continue;
        }

        if (child->common.anchor) {
            child->arrange(layout, child->getAnchoredBounds(layout, bounds));
        } else if (child->isFloating()) {
            child->arrange(layout, {bounds.x, bounds.y, 0.0F, 0.0F});
        } else if (child->common.position == Position::Absolute) {
            child->arrange(layout, child->getAbsoluteBounds(layout, bounds));
        }
    }
}

// A node with both sides of an axis set stretches between them unless it has a size of its own, and a node with neither side set sits at the start of the area, where start follows the direction of the container.
math::Rect2D Component::getAbsoluteBounds(LayoutContext& layout, const math::Rect2D& area) {
    const bool rightToLeft = layout.getContext().isRightToLeft();
    const DirectionalInsets::Sides sides = common.inset.resolveSides(rightToLeft);
    const float room = std::max(0.0F, area.width - sides.left.value_or(0.0F) - sides.right.value_or(0.0F));
    const float tall = std::max(0.0F, area.height - sides.top.value_or(0.0F) - sides.bottom.value_or(0.0F));
    const math::Vec2 size = measure(layout, Constraints::forWidth(room));
    const float width = sides.left && sides.right && !getFixedWidth() ? boundWidth(room) : size.x;
    const float height = sides.top && sides.bottom && !getFixedHeight() ? boundHeight(tall) : size.y;

    float x = rightToLeft ? area.getRight() - width : area.x;
    if (sides.left) {
        x = area.x + *sides.left;
    } else if (sides.right) {
        x = area.getRight() - *sides.right - width;
    }

    float y = area.y;
    if (sides.top) {
        y = area.y + *sides.top;
    } else if (sides.bottom) {
        y = area.getBottom() - *sides.bottom - height;
    }

    return {x, y, width, height};
}

GestureInterest Component::getGestureInterest(const PointerEvent&) const {
    return {.tap = isFocusable(), .dragSource = common.draggable && !id.empty() && isDragNode()};
}

void Component::draw(Context& context) {
    if (!common.visible) {
        return;
    }

    // A node that the pointer drags draws where the pointer takes it, in the drag layer above every GUI.
    const std::optional<math::Vec2> lifted = followDrag(context);
    if (lifted) {
        context.pushTranslation(*lifted);
    }

    const math::Rect2D bounds = layoutBounds.translated(context.getTranslation() + transform->offset);
    const bool appeared = !drawsNow || drawnFrame + 1 < context.getFrame();
    drawnBounds = bounds;
    unliftedBounds = layoutBounds.translated(context.getUnliftedTranslation() + transform->offset);
    drawnFrame = context.getFrame();
    drawsNow = true;

    // A node of a collection cell, which its GUI never builds, takes a handle of the GUI that draws it as it first draws, so the pointer and screen readers reach it as they reach every node.
    if (handle.isNull() && nodeTable == nullptr) {
        if (NodeTable* table = context.getNodeTable()) {
            handle = table->add(*this);
            nodeTable = table;
        }
    }

    context.pushId(static_cast<int>(key.getValue()));
    drawId = context.getId(kNodeItem);
    FocusNavigator& focus = context.getFocus();
    focus.enter(*this, drawId, bounds);
    AccessibilityTree& accessibility = context.getAccessibility();
    if (accessibility.isEnabled()) {
        accessibility.enter(context, *this, drawId, bounds);
    }

    while (const std::optional<FocusNavigator::Notice> notice = focus.takeNotice(drawId)) {
        reportFocus(context, *notice);
    }

    if (appeared && isListening(Notice::Show)) {
        context.emit(*this, Shown{});
    }

    // Autofocus takes the focus when the node appears and the focus is elsewhere, such as when its GUI mounts or its dialog opens. A focus that the GUI asked for holds only while the person presses nothing after it, since a press chose a control of its own.
    if (common.autofocus && appeared && takesFocusRequests() && !focus.hasFocusHere()) {
        requestFocus(context);
    }

    if (focusRequested && focusRequestPresses != context.getBackend().getPressCount()) {
        focusRequested = false;
    }

    const Context::ReadingScope reading(context, getKindDescriptor().getThemeUse().reads);
    const Context::TextScaleScope textScale(context, common.maxTextScale);
    const bool writing = pushWriting(context);
    int styled = pushStyle(context, true, false);
    if (GuiInspector& inspector = context.getInspector(); inspector.isRecording()) {
        inspector.noteDrawn(context, *this, bounds);
    }

    if (focus.takeArrival(drawId)) {
        context.playSound(Theme::Sound::Focus);
    }

    const bool enabled = isEnabled();
    if (!enabled) {
        context.beginDisabled(true);
    }

    // A node that the app disables lets the pointer that presses it go, itself or through a node around it.
    if (context.isDisabled()) {
        pointerState.cancelPresses();
    }

    // The node enters the display list of its GUI before what it draws, so the nodes inside it lie in it and over it. A node that the pointer drags leaves the pointer to the targets under it.
    DisplayList* displayList = context.getDisplayList();
    const bool ignoresPointer = common.pointer == Pointer::None || lifted.has_value() || leaving;
    if (displayList != nullptr) {
        displayList->enter({.handle = handle, .rect = bounds, .pane = context.getPointerPane(), .coverage = getPointerCoverage(), .ignoresPointer = ignoresPointer, .enabled = enabled, .touchTarget = common.touchTarget, .polygon = getPolygon(), .clipsContent = getStyle().getNode().clip == Effects::Clip::Shape});
    }

    if (ignoresPointer) {
        context.beginIgnoringPointer();
    }

    if (common.cursor && isPointerOver()) {
        context.getBackend().setCursor(*common.cursor);
    }

    // A shared element that flies between two screens draws with what lies inside it above both screens.
    const std::optional<math::Rect2D> flight = motionSlot != MotionSet::kNoSlot ? motions->findFlightArea(*this) : std::nullopt;
    if (flight) {
        context.beginFlight(*flight);
    }

    if (lifted) {
        context.beginDragLayer();
    }

    const bool clips = common.overflow == Overflow::Clip;
    if (clips) {
        context.pushClip(bounds);
    }

    // A node of drag and drop that is no control of its own takes the focus, so the keyboard, gamepads, remotes and screen readers carry it and drop on it.
    Component* outer = context.getDrawingNode();
    const std::size_t firstTarget = focus.getTargetCount();
    if (isDragNode() && !isFocusable()) {
        focus.addTarget(drawId, bounds);
        if (takeFocusRequest()) {
            Widgets::focusItem(context, drawId, bounds);
        }
    }

    if (drawnElements != nullptr) {
        describeDrawnElements(context, bounds);
    }

    context.setDrawingNode(this);
    context.pushTranslation(transform->offset);
    renderPainted(context, bounds);
    drawInOrder(context, true);
    context.popTranslation();

    // A request for the focus that the node cannot take, such as one of a node whose button took the only place, ends in this frame and never takes the focus later.
    const bool focusesItself = focusesForItsEvents(focus, firstTarget);
    const bool requested = isListeningToClipboard() && !isFocusable() && takeFocusRequest();
    if (focusesItself) {
        focus.addTarget(drawId, bounds);
        if (requested && focus.isFocusable()) {
            Widgets::focusItem(context, drawId, bounds);
        }

        Widgets::showFocusRing(context, bounds, drawId, getStyle().getNode().radius.resolve({bounds.width, bounds.height}, context.isRightToLeft()).front().x);
    }

    // The keys of the clipboard go to the focus, so a press on a node that hears them gives it the focus, while a node that hears only pointers leaves the focus where it is, such as on a play area.
    const std::optional<PointerState::Press>& press = pointerState.getPress();
    if (press && !context.isDisabled() && isListeningToClipboard() && (focusesItself || (isDragNode() && !isFocusable()))) {
        context.focusPress(*press, drawId, bounds);
    }

    context.setDrawingNode(outer);

    if (clips) {
        context.popClip();
    }

    if (lifted) {
        context.endDragLayer();
    }

    if (flight) {
        context.endFlight();
    }

    if (ignoresPointer) {
        context.endIgnoringPointer();
    }

    if (displayList != nullptr) {
        displayList->leave();
    }

    // The nodes inside a target draw first, so the innermost target under the pointer takes the drop.
    if (isDragNode()) {
        followDrop(context, bounds);
    }

    followDeparture(context);

    // The states the node gathered while it drew pick its style, which it records its paint with, over the roles of the text of the style it drew its children with.
    commitInteraction(context, firstTarget);
    styled -= popText(context);
    updateStyle(context, false);
    styled += pushText(context, true);
    recordPaint(context);

    // A node that is disabled, itself or through a node around it, reports nothing of the pointer.
    if (isListeningToPointer() && !context.isDisabled()) {
        reportPointer(context);
    }

    if (isListening(Notice::EnterView) || isListening(Notice::LeaveView)) {
        reportView(context, Widgets::isVisible(context, bounds));
    }

    context.dropItems(*this);
    if (isListening(Notice::Layout)) {
        reportLayout(context);
    }

    if (!enabled) {
        context.endDisabled();
    }

    drawTooltip(context);

    if (writing) {
        context.popWriting();
    }

    popStyles(context, styled);

    if (accessibility.isEnabled()) {
        accessibility.leave(focus);
    }

    focus.leave();
    pointerState.settle();
    context.popId();

    if (lifted) {
        context.popTranslation();
    }
}

void Component::describeElements(std::vector<DrawnElements::Element> value) {
    if (drawnElements == nullptr) {
        if (value.empty()) {
            return;
        }

        drawnElements = std::make_shared<DrawnElements>();
    }

    if (drawnElements->set(std::move(value))) {
        invalidate(Invalidation::kAccessibility);
    }
}

// The actions that screen readers asked of the elements since the last frame reach the app before the node describes them again, under its own element and before its children.
void Component::describeDrawnElements(Context& context, const math::Rect2D& bounds) {
    while (std::optional<DrawnElements::Action> acted = drawnElements->takeAction()) {
        context.emit(*this, AccessibilityActed{.element = std::move(acted->element), .action = acted->action});
    }

    AccessibilityTree& accessibility = context.getAccessibility();
    if (accessibility.isEnabled()) {
        drawnElements->setOrigin(bounds.inset(getStylePadding()).getMin());
        accessibility.graftUnderNode(context, drawnElements);
    }
}

// The paint of the node replays around its items and its children, with the transform of the node, which the nodes inside it, the content of its scroll areas included, take too, while popups, tooltips and the other windows of their own keep their look.
// A plain opacity multiplies the colors of every draw, which matches a group only while nothing the node draws lies over something else it draws, so the node opens a group only for overlapping draws or for effects that need its whole image.
// The move and the scale of the style and of a motion change only how the node looks, so its items keep their input where its layout put them.
void Component::renderPainted(Context& context, const math::Rect2D& bounds) {
    const ResolvedStyle::Part& own = getStyle().getNode();
    const bool grouped = own.isGrouped() || (own.opacity < 1.0F && drawsOverlapping());
    Transform shown = *transform;
    shown.opacity *= grouped ? 1.0F : own.opacity;
    shown.tint = shown.tint * own.tint;
    shown.scale = shown.scale * own.scale;
    math::Vec2 shift = own.translate;
    if (motionSlot != MotionSet::kNoSlot) {
        const MotionSet::Visual visual = motions->getVisual(*this);
        shift = shift + visual.shift;
        shown.scale = shown.scale * visual.scale;
        shown.opacity *= visual.opacity;
    }

    const bool reshaping = shown.isReshaping() || shift != math::Vec2{};
    if (reshaping) {
        context.pushReshape(shown, bounds.getCenter(), shift);
    }

    const math::Vec2 scale = context.getReshape().scale;
    drawnScale = {std::fabs(scale.x), std::fabs(scale.y)};

    // The group takes everything the node draws, while the clip takes only what lies inside the box, so the shadows and the outline of the box stay whole.
    const bool clipped = own.clip != Effects::Clip::None;
    std::optional<std::size_t> effectIndex;
    if (grouped || clipped) {
        effectIndex = pushEffect(context, bounds, own, grouped ? std::optional<float>(own.opacity) : std::nullopt);
    }

    const bool ownPaint = playsOwnPaint();
    if (!ownPaint) {
        playPaint(context, true);
    }

    if (clipped) {
        context.getBackend().pushEffectClip(*effectIndex);
    }

    render(context, bounds.inset(getStylePadding()));
    drawDeparting(context);

    if (clipped) {
        context.getBackend().popEffectClip(*effectIndex);
    }

    if (!ownPaint) {
        playPaint(context, false);
    }

    if (effectIndex) {
        context.getBackend().popEffect(*effectIndex);
    }

    if (reshaping) {
        context.popReshape();
    }
}

// A child that departs draws in the place it last had and takes no pointer, keyboard or focus, and screen readers no longer find it.
void Component::drawDeparting(Context& context) {
    if (departing.empty()) {
        return;
    }

    FocusNavigator& focus = context.getFocus();
    const bool suspended = focus.areTargetsSuspended();
    focus.suspendTargets(true);
    for (const std::unique_ptr<Component>& child : departing) {
        child->draw(context);
    }

    focus.suspendTargets(suspended);
    motions->tellEnds(context);
    std::erase_if(departing, [this](const std::unique_ptr<Component>& child) { return motions->hasDeparted(*child); });
}

// A painted box lies under what the node draws over it, and the children of the node overlap when their places meet or when one of them draws over itself. A node with many children counts as overlapping without comparing every pair.
bool Component::drawsOverlapping() const noexcept {
    if (getStyle().getNode().isPainted()) {
        return true;
    }

    constexpr std::size_t kComparedChildren = 8;
    std::array<math::Rect2D, kComparedChildren> areas{};
    std::size_t count = 0;
    for (const auto& child : children) {
        if (!child->common.visible) {
            continue;
        }

        if (count == kComparedChildren || child->drawsOverlapping()) {
            return true;
        }

        const math::Rect2D area = child->getPlacedArea();
        const bool meets = std::ranges::any_of(std::span(areas).first(count), [&area](const math::Rect2D& other) { return other.intersects(area); });
        if (meets) {
            return true;
        }

        areas[count] = area;
        ++count;
    }

    return false;
}

// The place of the node among its siblings, as its layout and the offset of its transform put it.
math::Rect2D Component::getPlacedArea() const noexcept {
    return layoutBounds.translated(transform->offset);
}

// The effects lie where the transforms around the node, its own included, draw it, so its clip and its mask follow its scale.
std::size_t Component::pushEffect(Context& context, const math::Rect2D& bounds, const ResolvedStyle::Part& own, std::optional<float> groupOpacity) {
    if (!effect) {
        effect = std::make_shared<NodeEffect>();
    }

    const Context::Reshape shape = context.getReshape();
    const math::Rect2D shown = shape.apply(bounds);
    const float scale = std::sqrt(std::fabs(shape.scale.x * shape.scale.y));
    effect->clip = own.clip;
    effect->bounds = shown;

    const std::array<math::Vec2, 4> radii = own.radius.resolve({bounds.width, bounds.height}, context.isRightToLeft());
    effect->shape.background.color = math::Color::white();
    effect->shape.polygon = getPolygon();
    for (std::size_t index = 0; index < radii.size(); ++index) {
        graphics2d::Box2D::Corner& corner = effect->shape.corners[index];
        corner = own.box.corners[index];
        corner.radius = radii[index] * shape.scale;
    }

    effect->grouped = groupOpacity.has_value();
    if (!groupOpacity) {
        return context.getBackend().pushEffect(effect);
    }

    graphics2d::Renderer2D::GroupOptions& group = effect->group;
    group.opacity = *groupOpacity;
    group.order.blend = own.blendMode;
    group.filter = own.filter;
    group.filter.blur *= scale;
    if (group.filter.dropShadow) {
        group.filter.dropShadow->offset = group.filter.dropShadow->offset * shape.scale;
        group.filter.dropShadow->blur *= scale;
    }

    // The map of a blur lies over the box of the node, and a node whose picture of the map still loads draws sharp.
    if (group.filter.blurMap) {
        group.filter.blurMap->scale(scale);
        group.filter.blurMap->area = shown;
        if (!own.filterBlurImage.empty()) {
            group.filter.blurMap->image = context.getImage(own.filterBlurImage, {bounds.width, bounds.height});
        }

        if (group.filter.blurMap->kind == graphics2d::BlurMap2D::Kind::Map && !group.filter.blurMap->image.isValid()) {
            group.filter.blurMap.reset();
        }
    }

    graphics::Texture picture;
    if (own.mask && !own.mask->image.empty()) {
        picture = context.getImage(own.mask->image, {bounds.width, bounds.height});
    }

    // A mask whose picture still loads shows nothing inside it and everything outside it, as a picture of the node that has not arrived shows nothing.
    const bool loading = own.mask && !own.mask->gradient && !picture.isValid();
    if (!own.mask || loading) {
        group.mask.reset();
        group.opacity = loading && own.mask->mode == graphics2d::Renderer2D::MaskMode::Inside ? 0.0F : group.opacity;
        return context.getBackend().pushEffect(effect);
    }

    graphics2d::Renderer2D::GroupMask& mask = group.mask ? *group.mask : group.mask.emplace();
    mask.area = shown;
    mask.mode = own.mask->mode;
    mask.gradient = own.mask->gradient;
    mask.image = picture;
    return context.getBackend().pushEffect(effect);
}

// The root of a GUI stays inside its area, where a word wider than it breaks, while a child may reach past the node it lies on, such as a badge on a small picture, and is as tall as its lines at the width that it takes.
math::Rect2D Component::getAnchoredBounds(LayoutContext& layout, const math::Rect2D& container) {
    const Backend& backend = layout.getContext().getBackend();
    math::Rect2D area = container;
    if (common.anchorArea == Anchor::Area::Safe) {
        area = backend.getSafeRect();
    } else if (common.anchorArea == Anchor::Area::Screen) {
        area = backend.getDisplayRect();
    }

    math::Vec2 size = measureWithin(layout, area.width);
    if (parent != nullptr) {
        const float natural = measure(layout, Constraints::forWidth(area.width)).x;
        size = measure(layout, Constraints::forWidth(std::max(area.width, natural)));
    }

    const Anchor anchor = common.anchor.value_or(Anchor{});
    const math::Rect2D placed = anchor.place(size, area);
    const float left = anchor.horizontal == Alignment::Center ? layout.alignX(Alignment::Center, area.x, area.width, placed.width) : placed.x;
    return {left, layout.alignY(anchor.vertical, area.y, area.height, placed.height), placed.width, placed.height};
}

void Component::drawChildren(Context& context) {
    drawInOrder(context, false);
}

// The children draw by ascending z-index without sorting, one pass for each z-index they use, and siblings of one z-index keep their order, so a later sibling draws over an earlier one.
void Component::drawInOrder(Context& context, bool detached) {
    std::optional<int> lowest;
    std::optional<int> highest;
    for (const auto& child : children) {
        if (!child->common.visible || child->isDetached() != detached) {
            continue;
        }

        const int order = child->common.zIndex;
        lowest = std::min(lowest.value_or(order), order);
        highest = std::max(highest.value_or(order), order);
    }

    std::optional<int> current = lowest;
    while (current) {
        std::optional<int> following;
        for (const auto& child : children) {
            if (!child->common.visible || child->isDetached() != detached) {
                continue;
            }

            const int order = child->common.zIndex;
            if (order == *current) {
                child->draw(context);
            } else if (order > *current && order <= *highest) {
                following = std::min(following.value_or(order), order);
            }
        }

        current = following;
    }
}

// The press of a draggable node with an id that won the drag of its arena holds the drag of the node itself, which follows the pointer from where the press took it until the press ends. A press that the person cancels, such as with a second finger, ends the drag without a drop.
std::optional<math::Vec2> Component::followDrag(Context& context) {
    if (!common.draggable || id.empty() || !isDragNode()) {
        return std::nullopt;
    }

    // The node stays where the pointer let go of it until a target took it.
    DragSession& drag = context.getDrag();
    const std::optional<PointerState::Press>& press = pointerState.getPress();
    if (!press || press->won != GestureArena::Gesture::DragSource || press->cancelled) {
        return drag.findOffset(*this, id);
    }

    // A press that won the drag and ended between two frames takes the node in the frame that lets it go, unless the person put the node back.
    const math::Rect2D home = layoutBounds.translated(context.getTranslation() + transform->offset);
    const bool holds = press->isHeld() || !drag.isPulling(*this, id);
    if (holds && drag.hold(*this, {.type = common.dragType, .source = id, .item = id}, {.backend = context.getBackend(), .start = press->start, .position = press->position, .home = home.getMin()})) {
        context.carryItem();
        addInteraction(InteractionState::State::Dragging);
    }

    if (!press->down) {
        drag.release(press->position);
    }

    return drag.findOffset(*this, id);
}

// A node of drag and drop needs an id, which names it as the source and the entry of what it gives. A target hears a payload of a type it accepts come over it, move over it and leave it, through the pointer over its bounds or the focus on the node, and takes its drop: the pointer that lets go over it or accept while the focus carries it there. Accept on a draggable node while nothing is carried picks the node up, and accept on the node that a payload came from puts it back. A payload of a type the node does not accept never drops on it.
void Component::followDrop(Context& context, const math::Rect2D& bounds) {
    DragSession& drag = context.getDrag();
    FocusNavigator& focus = context.getFocus();
    const bool owned = !isFocusable();
    const bool activated = owned && focus.isActivated(drawId);
    if (id.empty()) {
        return;
    }

    if (drag.isFrom(id, id)) {
        addInteraction(InteractionState::State::Dragging);
        if (activated && drag.isCarried()) {
            drag.cancel();
        }

        return;
    }

    if (activated && common.draggable && !drag.isActive()) {
        drag.carry(*this, {.type = common.dragType, .source = id, .item = id});
        addInteraction(InteractionState::State::Dragging);
        return;
    }

    const bool accepted = drag.isAcceptedBy(common.accepts);
    const bool pointed = accepted && drag.isDragged() && isPointerOver() && bounds.contains(drag.getPosition());
    const bool focused = accepted && drag.isCarried() && owned && focus.getFocusedTarget() == drawId;
    const bool over = pointed || focused;
    if (over != dragOver) {
        dragOver = over;
        const DragSession::Payload& payload = drag.getPayload();
        if (over && isListening(Notice::DragEnter)) {
            context.emit(*this, DragEntered{.type = payload.type, .source = payload.source, .sourceItem = payload.item});
        } else if (!over && isListening(Notice::DragLeave)) {
            context.emit(*this, DragLeft{});
        }
    }

    if (!over) {
        return;
    }

    addInteraction(InteractionState::State::DropTarget);
    const math::Vec2 point = pointed ? context.toDesign(drag.getPosition()) : math::Vec2{};
    if (pointed && isListening(Notice::DragOver) && !context.getBackend().getPointer().getMotion().isZero()) {
        context.emit(*this, DraggedOver{.x = point.x, .y = point.y});
    }

    const bool dropping = (pointed && drag.isDropping()) || (focused && activated);
    if (!dropping) {
        return;
    }

    const DragSession::Payload& payload = drag.getPayload();
    if (isListening(Notice::Drop)) {
        context.emit(*this, Dropped{.type = payload.type, .source = payload.source, .sourceItem = payload.item, .x = point.x, .y = point.y});
    }

    dragOver = false;
    drag.takeDrop();
}

// What glides back holds the node until it lies in its place, although the node told its end before, and a new drag that starts meanwhile has an end of its own.
void Component::followDeparture(Context& context) {
    DragSession& drag = context.getDrag();
    const bool away = drag.isHeldBy(*this);
    if (departure != nullptr && (!away || departure->told || drag.getPayload().item != departure->item)) {
        if (std::optional<DragEnded> ended = tellDragEnd()) {
            context.emit(*this, std::move(*ended));
        }

        if (away || !drag.isReturning()) {
            departure.reset();
        }
    }

    if (away && departure == nullptr) {
        departure = std::make_unique<Departure>(Departure{.drag = &drag, .item = drag.getPayload().item});
        if (isDragNode() && isListening(Notice::DragStart)) {
            context.emit(*this, DragStarted{.type = common.dragType, .item = departure->item});
        }
    }
}

std::optional<Component::DragEnded> Component::tellDragEnd() {
    if (std::exchange(departure->told, true) || !isListening(Notice::DragEnd)) {
        return std::nullopt;
    }

    return DragEnded{.type = common.dragType, .item = departure->item, .dropped = departure->drag->isTaken(id, departure->item)};
}

std::optional<Component::DragEnded> Component::endDeparture() {
    if (departure == nullptr) {
        return std::nullopt;
    }

    std::optional<DragEnded> ended = tellDragEnd();
    departure->drag->forget(*this);
    departure.reset();
    return ended;
}

std::optional<FocusDirection> Component::takeFocusDirection(Context& context) const {
    return context.getFocus().takeDirection(drawId);
}

// Every listening node under the pointer reports it, where the hit test of its GUI found it under the pointer of the frame.
void Component::reportPointer(Context& context) {
    const PointerFrame& pointer = context.getBackend().getPointer();
    const bool over = isPointerOver();
    if (over != hovered) {
        hovered = over;

        if (isListening(Notice::Hover)) {
            context.emit(*this, Hovered{.hovered = over, .device = pointer.getDevice()});
        }
    }

    reportPinch(context);
    reportSwipe(context);

    // A press comes before its long press, and its release after it.
    const bool held = pressedButton.has_value();
    if (held) {
        reportLongPress(context);
    }

    if (!reportsPresses()) {
        reportPress(context, over);
    }

    if (!held) {
        reportLongPress(context);
    }

    // A pointer that moves over the node reports where it went, while a press of the node reports its drags instead.
    if (over && !pressedButton && isListening(Notice::Move) && !pointer.getMotion().isZero()) {
        const math::Vec2 point = context.toDesign(pointer.getLastPosition());
        context.emit(*this, Moved{.x = point.x, .y = point.y, .hovering = pointer.isHovering(), .pointer = readPointer(pointer)});
    }

    const math::Vec2 distance = context.getWheelDistance();
    if (over && isListening(Notice::Scroll) && !distance.isZero()) {
        context.emit(*this, Scrolled{.deltaX = distance.x, .deltaY = distance.y});
    }
}

// A press that starts over the node follows its button wherever the pointer goes, until the button lets go.
void Component::reportPress(Context& context, bool over) {
    const PointerFrame& pointer = context.getBackend().getPointer();
    const math::Vec2 point = context.toDesign(pointer.getLastPosition());
    if (!pressedButton) {
        for (int button = 0; button < static_cast<int>(input::Controls::kMouseButtonCount); ++button) {
            if (!over || !pointer.hasBegun(static_cast<input::MouseButton>(button))) {
                continue;
            }

            pressedButton = button;

            if (isListening(Notice::Press)) {
                context.emit(*this, Pressed{.x = point.x, .y = point.y, .button = std::string(getButtonName(button)), .clicks = pointer.getButton(static_cast<input::MouseButton>(button)).clicks, .item = std::string(context.findItem(*this, pointer.getLastPosition())), .pointer = readPointer(pointer)});
            }

            break;
        }

        return;
    }

    const int button = *pressedButton;
    if (pointer.isDown(static_cast<input::MouseButton>(button))) {
        const math::Vec2 motion = pointer.getMotion();
        if (isListening(Notice::Drag) && !motion.isZero()) {
            context.emit(*this, Dragged{.x = point.x, .y = point.y, .deltaX = motion.x, .deltaY = motion.y, .button = std::string(getButtonName(button)), .pointer = readPointer(pointer)});
        }

        return;
    }

    pressedButton.reset();

    if (isListening(Notice::Release)) {
        context.emit(*this, Released{.x = point.x, .y = point.y, .button = std::string(getButtonName(button)), .inside = over, .cancelled = pointer.getButton(static_cast<input::MouseButton>(button)).cancelled, .pointer = readPointer(pointer)});
    }
}

// The finger that lies first in the state of the node leads, so the angle of the pinch never flips while the fingers stay.
void Component::reportPinch(Context& context) {
    if (!pointerState.isPinched() || !isListeningToPinch()) {
        const std::optional<PointerState::Press>& lead = pointerState.getPress();
        const std::optional<PointerState::Press>& other = pointerState.getPartner();
        endPinch(context, (lead && lead->cancelled) || (other && other->cancelled));
        return;
    }

    static_cast<void>(context.takeDrag(drawId, getBounds(), true));
    static_cast<void>(context.takeDrag(drawId, getBounds(), false));
    const math::Vec2 lead = pointerState.getPress()->position;
    const math::Vec2 other = pointerState.getPartner()->position;
    if (pinch == nullptr) {
        input::PinchMotion started;
        if (!started.move(lead, other)) {
            return;
        }

        pinch = std::make_unique<input::PinchMotion>(started);
        if (isListening(Notice::PinchStart)) {
            const math::Vec2 center = context.toDesign(pinch->getCenter());
            context.emit(*this, PinchStarted{.x = center.x, .y = center.y});
        }

        return;
    }

    const input::PinchMotion before = *pinch;
    pinch->move(lead, other);
    if (!isListening(Notice::Pinch) || *pinch == before) {
        return;
    }

    const math::Vec2 center = context.toDesign(pinch->getCenter());
    const math::Vec2 moved = pinch->getCenter() - before.getCenter();
    context.emit(*this, Pinched{.x = center.x, .y = center.y, .deltaX = moved.x, .deltaY = moved.y, .scale = pinch->getScale(), .rotation = pinch->getRotation()});
}

void Component::reportView(Context& context, bool shown) {
    if (std::exchange(inView, shown) == shown) {
        return;
    }

    if (shown && isListening(Notice::EnterView)) {
        context.emit(*this, ViewEntered{});
    } else if (!shown && isListening(Notice::LeaveView)) {
        context.emit(*this, ViewLeft{});
    }
}

void Component::followPopup(Context& context, bool open) {
    if (std::exchange(popupOpen, open) == open) {
        return;
    }

    if (open && isListening(Notice::Open)) {
        context.emit(*this, Opened{});
    } else if (!open && isListening(Notice::Close)) {
        context.emit(*this, Closed{});
    }
}

void Component::reportSwipe(Context& context) {
    const std::optional<PointerState::Press>& press = pointerState.getPress();
    if (!press || !press->swiped || press->cancelled || press->down || !isListening(Notice::Swipe)) {
        return;
    }

    const math::Vec2 way = press->position - press->start;
    const Swiped::Direction across = way.x < 0.0F ? Swiped::Direction::Left : Swiped::Direction::Right;
    const Swiped::Direction along = way.y < 0.0F ? Swiped::Direction::Up : Swiped::Direction::Down;
    const math::Vec2 point = context.toDesign(press->position);
    const float speed = way.getLength() / std::max(*press->swiped, 1.0F / 1000.0F);
    context.emit(*this, Swiped{.x = point.x, .y = point.y, .direction = std::fabs(way.x) > std::fabs(way.y) ? across : along, .deltaX = way.x, .deltaY = way.y, .speed = speed, .device = press->device});
}

void Component::endPinch(Context& context, bool cancelled) {
    const std::unique_ptr<input::PinchMotion> ended = std::exchange(pinch, nullptr);
    if (ended == nullptr || !isListening(Notice::PinchEnd)) {
        return;
    }

    const math::Vec2 center = context.toDesign(ended->getCenter());
    context.emit(*this, PinchEnded{.x = center.x, .y = center.y, .scale = ended->getScale(), .rotation = ended->getRotation(), .cancelled = cancelled});
}

void Component::reportLongPress(Context& context) {
    if (!isListening(Notice::LongPress)) {
        return;
    }

    const std::optional<PointerState::Press>& press = pointerState.getPress();
    if (press && press->rested && !press->cancelled) {
        const math::Vec2 point = context.toDesign(press->position);
        const PointerReading reading = readPointer(context.getBackend().getPointer());
        context.emit(*this, LongPressed{.x = point.x, .y = point.y, .button = std::string(core::EnumNames<input::MouseButton>::name(press->button)), .item = std::string(context.findItem(*this, press->position)), .device = press->device, .pressure = reading.pressure, .tiltX = reading.tiltX, .tiltY = reading.tiltY, .rotation = reading.rotation});
        return;
    }

    if (const std::optional<math::Rect2D> control = findHeldControl(context)) {
        const math::Vec2 middle = control->getCenter();
        const math::Vec2 point = context.toDesign(middle);
        context.emit(*this, LongPressed{.x = point.x, .y = point.y, .button = std::nullopt, .item = std::string(context.findItem(*this, middle)), .device = std::nullopt});
    }
}

std::optional<math::Rect2D> Component::findHeldControl(const Context& context) const {
    return context.getFocus().findLongPress(drawId);
}

bool Component::focusesForItsEvents(const FocusNavigator& focus, std::size_t firstTarget) const {
    const bool passive = !isFocusable() && !isDragNode() && !getGestureInterest({}).claim;
    return passive && (isListening(Notice::LongPress) || isListeningToClipboard()) && focus.getTargetCount() == firstTarget;
}

std::string_view Component::getButtonName(int button) {
    return core::EnumNames<input::MouseButton>::name(static_cast<input::MouseButton>(button));
}

Component::PointerReading Component::readPointer(const PointerFrame& pointer) noexcept {
    const platform::Pen& pen = pointer.getPen();
    return {.device = pointer.getDevice(), .pressure = pen.pressure, .tiltX = pen.tilt.x, .tiltY = pen.tilt.y, .rotation = pen.rotation};
}

void Component::reportFocus(Context& context, FocusNavigator::Notice notice) {
    switch (notice) {
    case FocusNavigator::Notice::Focus:
        context.emit(*this, Focused{});
        break;
    case FocusNavigator::Notice::Blur:
        context.emit(*this, Blurred{});
        break;
    case FocusNavigator::Notice::Cancel:
        context.emit(*this, Cancelled{});
        break;
    }
}

// The layout runs before the node draws, so the node tells the place that every change of the frame led to, once. A node that places itself, such as a window, tells the place it took without the lift of the keyboard.
void Component::reportLayout(Context& context) {
    const math::Rect2D& place = isFloating() ? unliftedBounds : layoutBounds;
    if (context.isPosed() || (toldLayout != nullptr && *toldLayout == place)) {
        return;
    }

    if (toldLayout == nullptr) {
        toldLayout = std::make_unique<math::Rect2D>();
    }

    *toldLayout = place;
    const math::Rect2D shown = context.toDesign(drawnBounds);
    context.emit(*this, LaidOut{.x = shown.x, .y = shown.y, .width = shown.width, .height = shown.height});
}

void Component::drawTooltip(Context& context) {
    if (common.tooltip.isEmpty() || !isPointerOver()) {
        hoverStarted = -1.0;
        return;
    }

    if (hoverStarted < 0.0) {
        hoverStarted = context.getTime();
    }

    // The delay counts the time of the frames, and the frame that ends it shows the tooltip.
    const double waited = context.getTime() - hoverStarted;
    const double delay = context.getMetric(Theme::Metric::TooltipDelay);
    if (waited < delay) {
        context.requestFrameAfter(delay - waited);
        return;
    }

    showTooltip(context, context.getText(common.tooltip));
}

// The tooltip takes the size of the text, and the theme paints the tooltip surface behind it, keeping the text inside the padding of a surface image. It takes no input, so the pointer reaches what lies under it.
void Component::showTooltip(Context& context, std::string_view text) {
    const math::Insets padding = Surfaces::getPadding(context, Theme::Surface::Tooltip);
    const float spacing = context.getMetric(Theme::Metric::PanelPadding);
    const math::Vec2 inset{spacing + std::max(padding.left, padding.right), spacing + std::max(padding.top, padding.bottom)};
    const math::Vec2 measured = Typography::measureWithin(context, Theme::Font::Caption, text, context.getMetric(Theme::Metric::TooltipWidth));
    const std::optional<math::Rect2D> placed = context.getBackend().placeTooltip({measured.x + inset.x * 2.0F, measured.y + inset.y * 2.0F});
    if (!placed) {
        return;
    }

    const math::Rect2D& frame = *placed;
    context.beginPane({.id = Panes::makeId("tooltip", context.getId("##tooltip")), .area = frame, .input = false, .stack = Panes::Stack::Front});
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Surfaces::drawShadow(painter, context, frame, context.getMetric(Theme::Metric::ControlRadius));
    Surfaces::draw(painter, context, Theme::Surface::Tooltip, frame, context.getColor(Theme::Color::Tooltip));
    Typography::drawParagraph(painter, context, Theme::Font::Caption, {frame.x + inset.x, frame.y + inset.y, measured.x, measured.y}, context.getColor(Theme::Color::OnTooltip), text, Alignment::Start);
    context.play(list);
    context.endPane();
}

void Component::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name != "focus" || !(takesFocusRequests() || isDragNode())) {
        throw std::invalid_argument("The component kind \"" + std::string(getKind()) + "\" does not answer the command \"" + std::string(name) + "\".");
    }

    if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
        throw std::invalid_argument("The \"focus\" command takes no arguments.");
    }

    requestFocus(context);
}

void Component::requestFocus(Context& context) {
    focusRequested = true;
    focusRequestPresses = context.getBackend().getPressCount();
}

// A node that hides lets go of the focus that it or a node inside it still waits for, so showing it again never takes a focus that was asked for before.
void Component::dropFocusRequests() noexcept {
    focusRequested = false;
    for (const std::unique_ptr<Component>& child : children) {
        child->dropFocusRequests();
    }
}

void Component::noticeStoppedDrawing(Context& context) {
    if (drawsNow && drawnFrame != context.getFrame()) {
        stopDrawing(context);
    }

    for (const auto& child : children) {
        child->noticeStoppedDrawing(context);
    }
}

void Component::endMount(Context& context) {
    if (drawsNow) {
        stopDrawing(context);
    }

    mountEnded(context);
    for (const auto& child : children) {
        child->endMount(context);
    }

    for (const auto& child : departing) {
        child->endMount(context);
    }
}

void Component::releasePictures() noexcept {
    bool released = paintStore->content.getDraws().releaseTextures();
    for (DrawList& layer : paintStore->layers) {
        released = layer.getDraws().releaseTextures() || released;
    }

    paintDirty = paintDirty || released;
}

// A node that stops drawing lets go of the pictures it painted and of the pointer, so a hover or a press never stays on while it is hidden, and puts back what left it by drag and drop, so nothing drops a payload whose source is gone.
void Component::stopDrawing(Context& context) {
    drawsNow = false;
    drawingStopped(context);
    releasePictures();

    if (std::optional<DragEnded> ended = endDeparture()) {
        context.emit(*this, std::move(*ended));
    }

    dragOver = false;
    endPinch(context, true);
    followPopup(context, false);
    reportView(context, false);

    // A node that no longer draws is neither under the pointer, pressed nor focused.
    pointerState.clear();
    if (!interaction.isEmpty()) {
        interaction.clear();
        invalidate(Invalidation::kPaint | Invalidation::kStyle);
    }

    if (std::exchange(hovered, false) && isListening(Notice::Hover)) {
        context.emit(*this, Hovered{.hovered = false, .device = context.getBackend().getPointer().getDevice()});
    }

    if (const std::optional<int> button = std::exchange(pressedButton, std::nullopt); button && isListening(Notice::Release)) {
        const PointerFrame& pointer = context.getBackend().getPointer();
        const math::Vec2 point = context.toDesign(pointer.getLastPosition());
        context.emit(*this, Released{.x = point.x, .y = point.y, .button = std::string(getButtonName(*button)), .inside = false, .cancelled = true, .pointer = readPointer(pointer)});
    }

    if (isListening(Notice::Hide)) {
        context.emit(*this, Hidden{});
    }
}

bool Component::isPlaced(const std::unique_ptr<Component>& child) noexcept {
    return child->common.visible && !child->isDetached();
}

Component* Component::toPointer(const std::unique_ptr<Component>& child) noexcept {
    return child.get();
}

// A rectangle of another shape keeps the ratio by shrinking along its longer side around its center.
math::Rect2D Component::fitAspect(const math::Rect2D& area, float ratio) noexcept {
    if (area.height <= 0.0F || area.width / area.height > ratio) {
        const float width = area.height * ratio;
        return {area.x + (area.width - width) * 0.5F, area.y, width, area.height};
    }

    const float height = area.width / ratio;
    return {area.x, area.y + (area.height - height) * 0.5F, area.width, height};
}

void Component::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    BoxStyle& ring = style.getPart("focusRing").getBase().box;
    ring.outline = BoxStyle::Outline{.width = context.getMetric(Theme::Metric::FocusWidth), .color = Theme::Color::Focus, .offset = context.getMetric(Theme::Metric::FocusGap)};
}

// A change of theme that reaches the kind, or a change of a class the node names, forgets the styles the node resolved and records its paint again, and the nodes inside, which read the roles of the node, do so once these change.
void Component::followThemes(const Context& context) {
    if (styleCache == nullptr) {
        styleCache = std::make_unique<StyleCache>();
    }

    const std::uint64_t kindRevision = getKindDescriptor().getThemeUse().revision;
    const bool classesChanged = !common.classes.empty() && classRevision != context.getClassRevision();
    if (kindRevision != themeRevision || classesChanged) {
        themeRevision = kindRevision;
        classRevision = context.getClassRevision();
        styleCache->clear();
        resolvedStyle = nullptr;
        paintDirty = true;
        highlightDirty = true;
        if (motions != nullptr) {
            motions->stopStyle(*this);
        }
    }

    const std::uint64_t revision = context.getPaintRevision();
    if (styleCache->hasCurrentRoles(revision)) {
        return;
    }

    if (readRoles(context)) {
        clearInnerStyles();
    }

    styleCache->setCurrentRoles(revision);
}

// Returns whether the roles differ from those that the node read before, whose storage they take.
bool Component::readRoles(const Context& context) {
    std::vector<std::shared_ptr<const Style>>& roles = styleCache->getRoles();
    const StyleResolver::Layers layers(styleCache->getDefaults(), getKindDescriptor(), context.getTheme(), common.variant, common.classes, common.style.get());
    std::size_t count = 0;
    bool changed = false;

    // clang-format off
    layers.visitRoles([&](const std::shared_ptr<const Style>& found) {
        if (count == roles.size()) {
            roles.push_back(nullptr);
        }

        changed = changed || roles[count] != found;
        roles[count] = found;
        ++count;
    });
    // clang-format on

    changed = changed || count != roles.size();
    roles.resize(count);
    return changed;
}

// The cache keeps the defaults of the kind and the names that the layers hold for one paint revision, since both follow the theme, and a key holds only the states and conditions that some layer names, so a state that no layer names never resolves the style again.
void Component::updateStyle(Context& context, bool measuring) {
    const std::uint64_t revision = context.getPaintRevision();
    ComponentStyle& defaults = styleCache->getDefaults();
    const StyleResolver::Layers layers(defaults, getKindDescriptor(), context.getTheme(), common.variant, common.classes, common.style.get());
    if (!styleCache->isCurrent(revision)) {
        styleCache->clearStyles();
        defaults = ComponentStyle{};
        writeDefaultStyle(context, defaults);
        styleCache->setCurrent(revision, layers.getKeys());
        disappears = layers.hasEdge(PartStyle::Edge::Disappear);
        resolvedStyle = nullptr;
        if (motions != nullptr && motions->findHeldStyle(*this) == nullptr) {
            motions->stopStyle(*this);
        }
    }

    const StyleKey stateKey = (StyleKey::of(interaction) | context.getConditions()).intersect(styleCache->getKeys());
    const bool departs = leaving && !departureStarted;
    if (resolvedStyle != nullptr && stateKey == styleKey && !departs) {
        return;
    }

    StyleStats& stats = context.getStyleStats();
    ++stats.changes;
    const ResolvedStyle* found = styleCache->find(stateKey, revision);
    if (found == nullptr) {
        ResolvedStyle& stored = styleCache->store(stateKey, revision);
        StyleResolver::resolve(context, layers, getKindDescriptor().getParts(), stateKey, stored);
        found = &stored;
        ++stats.resolves;
    } else {
        ++stats.cacheHits;
    }

    const std::uint8_t reach = resolvedStyle != nullptr ? layers.getReach(styleKey, stateKey) : StyleBlock::kReachBox | StyleBlock::kReachText;
    const ResolvedStyle* previous = resolvedStyle;
    resolvedStyle = found;
    styleKey = stateKey;
    markStyleReach(reach, measuring);
    if (motions == nullptr) {
        return;
    }

    // The look that the node appears from or disappears to resolves for the states of the node over every layer of its style.
    const bool appears = previous == nullptr && drawnFrame == 0 && !handedBounds && layers.hasEdge(PartStyle::Edge::Appear);
    if (appears || departs) {
        departureStarted = departs;
        ResolvedStyle& edge = motions->getEdgeStyle(*this);
        StyleResolver::resolve(context, layers, getKindDescriptor().getParts(), stateKey, edge, departs ? PartStyle::Edge::Disappear : PartStyle::Edge::Appear);
    }

    moveStyle(context, previous, *found, appears);
}

// A node moves while its style gives transitions or while a motion runs, from the look it held as its resolved styles were forgotten, the look on the screen, or the style it had.
void Component::moveStyle(Context& context, const ResolvedStyle* previous, const ResolvedStyle& found, bool appears) {
    const bool reduced = context.getConditions().has(StyleKey::Condition::ReducedMotion);
    if (departureStarted) {
        motions->moveStyle(*this, getStyle(), motions->getEdgeStyle(*this), reduced);
        return;
    }

    if (appears) {
        motions->appear(*this, found, reduced);
        return;
    }

    if (const ResolvedStyle* held = motions->findHeldStyle(*this)) {
        motions->moveStyle(*this, *held, found, reduced);
        return;
    }

    if (previous != nullptr && (shownStyle != nullptr || found.hasTransitions())) {
        motions->moveStyle(*this, shownStyle != nullptr ? *shownStyle : *previous, found, reduced);
    }
}

// A box that changes records the highlight, a style property of the kind that changes records the paint of the node, a text that changes records the paint of the node and of every node inside it, which read its text, and a value that takes room lays them out again.
void Component::markStyleReach(std::uint8_t reach, bool measuring) {
    if ((reach & (StyleBlock::kReachBox | StyleBlock::kReachPaint)) != 0) {
        highlightDirty = true;
    }

    if ((reach & StyleBlock::kReachPaint) != 0) {
        paintDirty = true;
    }

    if ((reach & (StyleBlock::kReachText | StyleBlock::kReachLayout)) != 0) {
        markTextChanged((reach & StyleBlock::kReachLayout) != 0);
    }

    if ((reach & StyleBlock::kReachLayout) != 0 && !measuring) {
        markLayout(true);
    }
}

void Component::markTextChanged(bool layout) noexcept {
    paintDirty = true;
    if (layout) {
        layoutCache.invalidate();
    }

    for (const std::unique_ptr<Component>& child : children) {
        child->markTextChanged(layout);
    }

    visitHeld([layout](Component& held) { held.markTextChanged(layout); });
}

// A node whose style moves, or may move, keeps its look on the screen before the styles it resolved go away, so its next style moves from there.
void Component::clearStyles(bool subtree) {
    if (motions != nullptr && resolvedStyle != nullptr && (shownStyle != nullptr || resolvedStyle->hasTransitions())) {
        motions->holdStyle(*this, getStyle());
    }

    if (styleCache != nullptr) {
        styleCache->clear();
    }

    resolvedStyle = nullptr;
    paintDirty = true;
    highlightDirty = true;
    if (subtree) {
        clearInnerStyles();
    }
}

void Component::clearInnerStyles() {
    for (const std::unique_ptr<Component>& child : children) {
        child->clearStyles(true);
    }

    visitHeld([](Component& held) { held.clearStyles(true); });
}

const ResolvedStyle& Component::getEmptyStyle() noexcept {
    static const ResolvedStyle& empty = *new const ResolvedStyle();
    return empty;
}

const ResolvedStyle::Part& Component::getPartStyle(std::string_view part) const noexcept {
    const std::span<const std::string> parts = getKindDescriptor().getParts();
    const auto found = std::ranges::find(parts, part);
    const std::size_t index = found != parts.end() ? static_cast<std::size_t>(found - parts.begin()) : parts.size();
    return getStyle().getPart(index);
}

math::Insets Component::getMargin(bool rightToLeft) const noexcept {
    const std::optional<math::Insets>& own = getStyle().getNode().margin;
    return own ? *own : common.margin.resolve(rightToLeft);
}

math::Insets Component::getStylePadding() const noexcept {
    return getStyle().getNode().padding.value_or(math::Insets{});
}

math::Insets Component::getContentPadding(Context&) const {
    return getStylePadding();
}

float Component::getMarginWidth() const noexcept {
    const std::optional<math::Insets>& own = getStyle().getNode().margin;
    return own ? own->getHorizontal() : common.margin.getHorizontal();
}

float Component::getMarginHeight() const noexcept {
    const std::optional<math::Insets>& own = getStyle().getNode().margin;
    return own ? own->getVertical() : common.margin.getVertical();
}

float Component::getMarginTop() const noexcept {
    const std::optional<math::Insets>& own = getStyle().getNode().margin;
    return own ? own->top : common.margin.getTop().value_or(0.0F);
}

std::optional<float> Component::getFixedWidth() const noexcept {
    const std::optional<float>& own = getStyle().getNode().width;
    const std::optional<float>& width = own ? own : common.width;
    return width ? std::optional<float>(getBoundedWidth(*width)) : std::nullopt;
}

// A width in units leaves room for the text at the size that the theme gives it, so a larger text scale widens a control whose longest value no longer fits it.
std::optional<float> Component::getFixedWidth(float room) const noexcept {
    const std::optional<float> width = getFixedWidth();
    return width ? std::optional<float>(getBoundedWidth(std::max(*width, std::min(grownWidth, room)))) : std::nullopt;
}

std::optional<float> Component::getFixedHeight() const noexcept {
    const std::optional<float>& own = getStyle().getNode().height;
    const std::optional<float>& height = own ? own : common.height;
    return height ? std::optional<float>(getBoundedHeight(*height)) : std::nullopt;
}

} // namespace haylen::ui
