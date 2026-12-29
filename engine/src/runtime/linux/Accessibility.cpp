#include "runtime/linux/Accessibility.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <stdexcept>

#include "haylen/core/Utf8.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"
#include "runtime/linux/X11Desktop.hpp"

namespace haylen::platform::linux {

const Accessibility::InterfaceTable Accessibility::kInterfaceTable{.method = answer, .get = readProperty, .set = writeProperty};
const Accessibility::InterfaceTable Accessibility::kCacheTable{.method = answerCache};
const Accessibility::SubtreeTable Accessibility::kSubtreeTable{.enumerate = enumerate, .introspect = introspect, .dispatch = dispatch};

// The session bus names the accessibility bus, where the app serves its objects, and tells whether assistive technologies run.
void Accessibility::start() {
    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !load(library)) {
        return;
    }

    node = parseNode(kIntrospection, nullptr);
    if (node != nullptr) {
        busGet(kSessionBus, nullptr, sessionReady, ask());
    }
}

void Accessibility::stop() {
    serving.restart();

    if (void* served = std::exchange(bus, nullptr); served != nullptr) {
        unregisterSubtree(served, subtree);
        unregisterObject(served, cache);
        unrefObject(served);
    }

    if (void* followed = std::exchange(session, nullptr); followed != nullptr) {
        unsubscribe(followed, statusSubscription);
        unrefObject(followed);
    }

    if (void* described = std::exchange(node, nullptr); described != nullptr) {
        unrefNode(described);
    }
}

bool Accessibility::load(void* library) {
    return Glib::find(library, busGet, "g_bus_get") && Glib::find(library, busGetFinish, "g_bus_get_finish") && Glib::find(library, call, "g_dbus_connection_call") && Glib::find(library, callFinish, "g_dbus_connection_call_finish") && Glib::find(library, connect, "g_dbus_connection_new_for_address") && Glib::find(library, connectFinish, "g_dbus_connection_new_for_address_finish") && Glib::find(library, registerSubtree, "g_dbus_connection_register_subtree") && Glib::find(library, unregisterSubtree, "g_dbus_connection_unregister_subtree") && Glib::find(library, registerObject, "g_dbus_connection_register_object") && Glib::find(library, unregisterObject, "g_dbus_connection_unregister_object") && Glib::find(library, emitSignal, "g_dbus_connection_emit_signal") && Glib::find(library, subscribe, "g_dbus_connection_signal_subscribe") && Glib::find(library, unsubscribe, "g_dbus_connection_signal_unsubscribe") && Glib::find(library, unrefObject, "g_object_unref") && Glib::find(library, getUniqueName, "g_dbus_connection_get_unique_name") && Glib::find(library, returnValue, "g_dbus_method_invocation_return_value") && Glib::find(library, returnError, "g_dbus_method_invocation_return_dbus_error") && Glib::find(library, parseNode, "g_dbus_node_info_new_for_xml") && Glib::find(library, unrefNode, "g_dbus_node_info_unref") && Glib::find(library, lookupInterface, "g_dbus_node_info_lookup_interface") && Glib::find(library, refInterface, "g_dbus_interface_info_ref") && Glib::find(library, newVariant, "g_variant_new") && Glib::find(library, unpack, "g_variant_get") && Glib::find(library, getChild, "g_variant_get_child_value") && Glib::find(library, countChildren, "g_variant_n_children") && Glib::find(library, getString, "g_variant_get_string") && Glib::find(library, getBoolean, "g_variant_get_boolean") && Glib::find(library, getInner, "g_variant_get_variant") && Glib::find(library, unref, "g_variant_unref") && Glib::find(library, newBuilder, "g_variant_builder_new") && Glib::find(library, addToBuilder, "g_variant_builder_add") && Glib::find(library, endBuilder, "g_variant_builder_end") && Glib::find(library, unrefBuilder, "g_variant_builder_unref") && Glib::find(library, allocateZeroed, "g_malloc0");
}

bool Accessibility::isWanted() const noexcept {
    return bus != nullptr && (enabled || screenReader || asked);
}

void* Accessibility::ask() {
    return std::make_unique<Question>(*this, serving.getLifetime()).release();
}

Accessibility* Accessibility::takeAsker(void* data) {
    const std::unique_ptr<Question> question(static_cast<Question*>(data));
    return question->lifetime.isEnded() ? nullptr : &question->asker;
}

void Accessibility::sessionReady(void*, void* result, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (Accessibility* asker = takeAsker(data); asker != nullptr) {
            asker->openSession(result);
        }
    });
    // clang-format on
}

void Accessibility::openSession(void* result) {
    session = busGetFinish(result, nullptr);
    if (session == nullptr) {
        return;
    }

    statusSubscription = subscribe(session, "org.a11y.Bus", "org.freedesktop.DBus.Properties", "PropertiesChanged", "/org/a11y/bus", "org.a11y.Status", 0, statusChanged, this, nullptr);
    call(session, "org.a11y.Bus", "/org/a11y/bus", "org.freedesktop.DBus.Properties", "GetAll", newVariant("(s)", "org.a11y.Status"), "(a{sv})", 0, kTimeoutMilliseconds, nullptr, statusRead, ask());
    call(session, "org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress", nullptr, "(s)", 0, kTimeoutMilliseconds, nullptr, addressRead, ask());
}

void Accessibility::statusRead(void* source, void* result, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (Accessibility* asker = takeAsker(data); asker != nullptr) {
            asker->readStatus(source, result);
        }
    });
    // clang-format on
}

void Accessibility::readStatus(void* source, void* result) {
    void* reply = callFinish(source, result, nullptr);
    if (reply == nullptr) {
        return;
    }

    void* entries = getChild(reply, 0);
    applyStatus(entries);
    unref(entries);
    unref(reply);
}

// The bus signals the properties of its status that changed, with their names and values in its second argument.
void Accessibility::statusChanged(void*, const char*, const char*, const char*, const char*, void* parameters, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<Accessibility*>(data)->changeStatus(parameters); });
}

void Accessibility::changeStatus(void* parameters) {
    void* entries = getChild(parameters, 1);
    applyStatus(entries);
    unref(entries);
}

// An assistive technology that runs turns `IsEnabled` on, and a screen reader also `ScreenReaderEnabled`.
void Accessibility::applyStatus(void* entries) {
    for (std::size_t index = 0, count = countChildren(entries); index < count; ++index) {
        void* entry = getChild(entries, index);
        void* key = getChild(entry, 0);
        void* boxed = getChild(entry, 1);
        void* value = getInner(boxed);
        const std::string_view name = getString(key, nullptr);
        if (name == "IsEnabled") {
            enabled = getBoolean(value) != 0;
        } else if (name == "ScreenReaderEnabled") {
            screenReader = getBoolean(value) != 0;
        }

        unref(value);
        unref(boxed);
        unref(key);
        unref(entry);
    }
}

void Accessibility::addressRead(void* source, void* result, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (Accessibility* asker = takeAsker(data); asker != nullptr) {
            asker->openBus(source, result);
        }
    });
    // clang-format on
}

void Accessibility::openBus(void* source, void* result) {
    void* reply = callFinish(source, result, nullptr);
    if (reply == nullptr) {
        return;
    }

    void* address = getChild(reply, 0);
    connect(getString(address, nullptr), kConnectionFlags, nullptr, nullptr, busReady, ask());
    unref(address);
    unref(reply);
}

// The objects of the app answer under one path, and the registry of the bus lists the app once it embeds its root.
void Accessibility::busReady(void*, void* result, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (Accessibility* asker = takeAsker(data); asker != nullptr) {
            asker->serve(result);
        }
    });
    // clang-format on
}

void Accessibility::serve(void* result) {
    bus = connectFinish(result, nullptr);
    if (bus == nullptr) {
        return;
    }

    uniqueName = getUniqueName(bus);
    subtree = registerSubtree(bus, kPrefix, &kSubtreeTable, kDispatchToUnenumerated, this, nullptr, nullptr);
    cache = registerObject(bus, kCachePath, lookupInterface(node, kCache), &kCacheTable, this, nullptr, nullptr);
    embedPlugs();
    call(bus, "org.a11y.atspi.Registry", kRootPath, kSocket, "Embed", newVariant("((so))", uniqueName.c_str(), kRootPath), "((so))", 0, kTimeoutMilliseconds, nullptr, embedded, ask());
}

// The registry answers with the desktop, the parent of the root of the app.
void Accessibility::embedded(void* source, void* result, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (Accessibility* asker = takeAsker(data); asker != nullptr) {
            asker->readParent(source, result);
        }
    });
    // clang-format on
}

void Accessibility::readParent(void* source, void* result) {
    void* reply = callFinish(source, result, nullptr);
    if (reply == nullptr) {
        return;
    }

    void* reference = getChild(reply, 0);
    void* name = getChild(reference, 0);
    void* path = getChild(reference, 1);
    parentName = getString(name, nullptr);
    parentPath = getString(path, nullptr);
    unref(path);
    unref(name);
    unref(reference);
    unref(reply);
}

void Accessibility::update(const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) {
    update(app, source, changes);
}

void Accessibility::updateOutput(std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) {
    const auto found = std::ranges::find(outputs, output, &Frame::output);
    if (found != outputs.end()) {
        update(*found, source, changes);
    }
}

// The elements given again tell what changed since the assistive technologies last heard of them, before the children that left and joined their parents, and the focus comes last.
void Accessibility::update(Frame& frame, const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) {
    frame.elements = source;
    const std::uint64_t focusedBefore = frame.focused;
    frame.focused = changes.focused;
    const ToldElements::Report& report = frame.told.apply(*source, changes);
    if (bus == nullptr) {
        return;
    }

    for (const ToldElements::PropertyChange& change : report.properties) {
        announceProperties(frame, change.before, change.after);
    }

    for (const ToldElements::ChildChange& change : report.children) {
        announceChild(frame, change);
    }

    // A view moves into another element only when the elements of a window change their children or the view that one of them shows.
    const bool viewsMoved = std::ranges::any_of(report.properties, [](const ToldElements::PropertyChange& change) { return change.before.nativeView != change.after.nativeView; });
    if (!report.children.empty() || viewsMoved) {
        embedPlugs();
    }

    announceFocus(frame, focusedBefore);
}

// The root tells the assistive technologies that a window joined its children once the window of an output opens, and later changes only measure the window again.
void Accessibility::followOutput(std::uint32_t output, unsigned long window, math::Vec2 pixels, float pixelDensity) {
    const auto found = std::ranges::find(outputs, output, &Frame::output);
    if (found != outputs.end()) {
        found->window = window;
        found->pixels = pixels;
        found->pixelDensity = pixelDensity;
        return;
    }

    outputs.push_back({.output = output, .window = window, .pixels = pixels, .pixelDensity = pixelDensity});
    if (bus != nullptr) {
        emit({.kind = Object::Kind::Root}, kObjectEvents, "ChildrenChanged", "add", static_cast<int>(outputs.size()), 0, newReference({.kind = Object::Kind::Window, .output = output}));
    }
}

void Accessibility::releaseOutput(std::uint32_t output) {
    const auto found = std::ranges::find(outputs, output, &Frame::output);
    if (found == outputs.end()) {
        return;
    }

    const auto index = static_cast<int>(found - outputs.begin()) + 1;
    outputs.erase(found);
    if (bus != nullptr) {
        emit({.kind = Object::Kind::Root}, kObjectEvents, "ChildrenChanged", "remove", index, 0, newReference({.kind = Object::Kind::Window, .output = output}));
    }
}

bool Accessibility::isOutputWanted(std::uint32_t output) const noexcept {
    return std::ranges::find(outputs, output, &Frame::output) != outputs.end() && isWanted();
}

// The window announces the text with the politeness of a live region, as screen readers that read the announcements of AT-SPI expect.
void Accessibility::announce(std::string_view text, bool interrupt) {
    if (bus != nullptr) {
        emit({.kind = Object::Kind::Window}, kObjectEvents, "Announcement", "", interrupt ? kAssertive : kPolite, 0, newVariant("s", core::Utf8::toValid(text).c_str()));
    }
}

// The colon that joins the name and the path follows the colon that starts every unique name of D-Bus.
void Accessibility::addPlug(std::uint64_t view, std::string_view root) {
    const std::size_t colon = root.size() > 1 ? root.find(':', 1) : std::string_view::npos;
    if (colon == std::string_view::npos || colon + 1 == root.size()) {
        throw std::invalid_argument(std::format("A native view named \"{}\" as the root of its accessible tree, which needs the unique name of its connection and the path of its object joined by a colon, as \"atk_plug_get_id\" gives them.", root));
    }

    removePlug(view);
    plugs[view] = {.name = std::string(root.substr(0, colon)), .path = std::string(root.substr(colon + 1))};
    embedPlugs();
}

void Accessibility::removePlug(std::uint64_t view) {
    const auto found = plugs.find(view);
    if (found == plugs.end()) {
        return;
    }

    const Plug& plug = found->second;
    if (bus != nullptr && plug.socket != 0) {
        emit({.kind = Object::Kind::Element, .id = plug.socket, .output = plug.output}, kObjectEvents, "ChildrenChanged", "remove", 0, 0, newReference(plug));
    }

    plugs.erase(found);
}

// Each tree joins the element that shows its view in the window of the app or of an output, and the root of the tree hears that element through the method `Embedded` of AT-SPI, so its parent leads back into the GUI, as the socket of ATK tells its plug.
void Accessibility::embedPlugs() {
    if (bus == nullptr || plugs.empty()) {
        return;
    }

    std::unordered_map<std::uint64_t, Object> sockets;
    findSockets(app, sockets);
    for (const Frame& frame : outputs) {
        findSockets(frame, sockets);
    }

    for (auto& [view, plug] : plugs) {
        const auto found = sockets.find(view);
        const Object socket = found != sockets.end() ? found->second : Object{.kind = Object::Kind::Element};
        if (socket.id == plug.socket && socket.output == plug.output) {
            continue;
        }

        if (plug.socket != 0 && findElement({.kind = Object::Kind::Element, .id = plug.socket, .output = plug.output})) {
            emit({.kind = Object::Kind::Element, .id = plug.socket, .output = plug.output}, kObjectEvents, "ChildrenChanged", "remove", 0, 0, newReference(plug));
        }

        plug.socket = socket.id;
        plug.output = socket.output;
        if (socket.id == 0) {
            continue;
        }

        const Object& element = socket;
        call(bus, plug.name.c_str(), plug.path.c_str(), kSocket, "Embedded", newVariant("(s)", getPath(element).c_str()), nullptr, 0, kTimeoutMilliseconds, nullptr, nullptr, nullptr);
        emit(element, kObjectEvents, "ChildrenChanged", "add", 0, 0, newReference(plug));
    }
}

// The elements of one window that show native views, by their views.
void Accessibility::findSockets(const Frame& frame, std::unordered_map<std::uint64_t, Object>& sockets) const {
    if (frame.elements == nullptr) {
        return;
    }

    std::vector<std::uint64_t> pending = frame.elements->getChildren(0);
    while (!pending.empty()) {
        const std::uint64_t id = pending.back();
        pending.pop_back();
        const Object object{.kind = Object::Kind::Element, .id = id, .output = frame.output};
        const std::optional<AccessibilityElement> element = findElement(object);
        if (element && element->nativeView != 0) {
            sockets[element->nativeView] = object;
        }

        const std::vector<std::uint64_t> children = frame.elements->getChildren(id);
        pending.insert(pending.end(), children.begin(), children.end());
    }
}

void Accessibility::setActive(bool value) {
    active = value;

    if (bus == nullptr) {
        return;
    }

    const Object window{.kind = Object::Kind::Window};
    emit(window, kObjectEvents, "StateChanged", "active", value ? 1 : 0, 0, newVariant("i", 0));
    emit(window, kWindowEvents, value ? "Activate" : "Deactivate", "", 0, 0, newVariant("s", getName(window).c_str()));
}

// The subtree has no fixed children to list, since its elements come and go with the frames.
char** Accessibility::enumerate(void*, const char*, const char*, void* data) {
    return BoundaryGuard::run(__func__, nullptr, [&] { return static_cast<Accessibility*>(data)->listNodes(); });
}

char** Accessibility::listNodes() const {
    return static_cast<char**>(allocateZeroed(sizeof(char*)));
}

void** Accessibility::introspect(void*, const char*, const char*, const char* name, void* data) {
    return BoundaryGuard::run(__func__, nullptr, [&] { return static_cast<Accessibility*>(data)->listInterfaces(name); });
}

void** Accessibility::listInterfaces(const char* name) const {
    const Object object = name == nullptr ? Object{} : findObject((std::string(kPrefix) + "/" + name).c_str());
    if (object.kind == Object::Kind::None) {
        return nullptr;
    }

    const std::vector<const char*> interfaces = getInterfaces(object);
    auto** infos = static_cast<void**>(allocateZeroed((interfaces.size() + 1) * sizeof(void*)));
    for (std::size_t index = 0; index < interfaces.size(); ++index) {
        infos[index] = refInterface(lookupInterface(node, interfaces[index]));
    }

    return infos;
}

const void* Accessibility::dispatch(void*, const char*, const char*, const char* interface, const char* name, void** out, void* data) {
    return BoundaryGuard::run(__func__, nullptr, [&] { return static_cast<Accessibility*>(data)->findTable(interface, name, out); });
}

const void* Accessibility::findTable(const char* interface, const char* name, void** out) {
    const Object object = name == nullptr ? Object{} : findObject((std::string(kPrefix) + "/" + name).c_str());
    const std::vector<const char*> interfaces = object.kind == Object::Kind::None ? std::vector<const char*>{} : getInterfaces(object);
    if (std::ranges::none_of(interfaces, [interface](const char* offered) { return std::strcmp(offered, interface) == 0; })) {
        return nullptr;
    }

    *out = this;
    return &kInterfaceTable;
}

// Screen readers ask the cache for every object of an app at once, and an empty cache makes them ask each object, whose elements change with the frames.
void Accessibility::answerCache(void*, const char*, const char*, const char*, const char*, void*, void* invocation, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<Accessibility*>(data)->answerItems(invocation); });
}

void Accessibility::answerItems(void* invocation) const {
    returnValue(invocation, newVariant("(@a((so)(so)(so)iiassusau))", newEmptyList("a((so)(so)(so)iiassusau)")));
}

void Accessibility::answer(void*, const char*, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<Accessibility*>(data)->answerCall(path, interface, method, parameters, invocation); });
}

void Accessibility::answerCall(const char* path, const char* interface, const char* method, void* parameters, void* invocation) {
    const Object object = findObject(path);
    if (object.kind == Object::Kind::None) {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownObject", "The element is gone.");
        return;
    }

    if (std::strcmp(interface, kAccessible) == 0) {
        answerAccessible(object, method, parameters, invocation);
    } else if (std::strcmp(interface, kComponent) == 0) {
        answerComponent(object, method, parameters, invocation);
    } else if (std::strcmp(interface, kAction) == 0) {
        answerAction(object, method, parameters, invocation);
    } else if (std::strcmp(interface, kText) == 0) {
        answerText(object, method, parameters, invocation);
    } else if (std::strcmp(interface, kEditableText) == 0) {
        answerEditableText(object, method, parameters, invocation);
    } else if (std::strcmp(interface, kApplication) == 0) {
        returnValue(invocation, newVariant("(s)", ""));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

// A screen reader that asks for the children of the app reads it, so the UI builds the tree from then on.
void Accessibility::answerAccessible(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    if (name == "GetChildren" || name == "GetChildAtIndex") {
        asked = true;
    }

    if (name == "GetChildAtIndex") {
        int index = 0;
        unpack(parameters, "(i)", &index);
        if (object.kind == Object::Kind::Root) {
            const std::vector<Object> windows = getWindows();
            const bool window = index >= 0 && static_cast<std::size_t>(index) < windows.size();
            returnValue(invocation, newVariant("(@(so))", window ? newReference(windows[static_cast<std::size_t>(index)]) : newVariant("(so)", "", kNullPath)));
            return;
        }

        if (const Plug* plug = findPlug(object)) {
            returnValue(invocation, newVariant("(@(so))", index == 0 ? newReference(*plug) : newVariant("(so)", "", kNullPath)));
            return;
        }

        const std::vector<std::uint64_t> found = getChildren(object);
        const bool inside = index >= 0 && static_cast<std::size_t>(index) < found.size();
        returnValue(invocation, newVariant("(@(so))", inside ? newReference({.kind = Object::Kind::Element, .id = found[static_cast<std::size_t>(index)], .output = object.output}) : newVariant("(so)", "", kNullPath)));
    } else if (name == "GetChildren") {
        void* builder = newBuilder("a(so)");
        const Plug* plug = findPlug(object);
        if (object.kind == Object::Kind::Root) {
            for (const Object& window : getWindows()) {
                addToBuilder(builder, "@(so)", newReference(window));
            }
        } else if (plug != nullptr) {
            addToBuilder(builder, "@(so)", newReference(*plug));
        } else {
            for (const std::uint64_t child : getChildren(object)) {
                addToBuilder(builder, "@(so)", newReference({.kind = Object::Kind::Element, .id = child, .output = object.output}));
            }
        }

        void* list = endBuilder(builder);
        unrefBuilder(builder);
        returnValue(invocation, newVariant("(@a(so))", list));
    } else if (name == "GetIndexInParent") {
        int index = -1;
        if (object.kind == Object::Kind::Element) {
            const std::vector<std::uint64_t> siblings = getChildren(getParent(object));
            index = static_cast<int>(std::ranges::find(siblings, object.id) - siblings.begin());
        } else if (object.kind == Object::Kind::Window) {
            const std::vector<Object> windows = getWindows();
            index = static_cast<int>(std::ranges::find(windows, object.output, &Object::output) - windows.begin());
        }

        returnValue(invocation, newVariant("(i)", index));
    } else if (name == "GetRelationSet") {
        returnValue(invocation, newVariant("(@a(ua(so)))", newEmptyList("a(ua(so))")));
    } else if (name == "GetRole") {
        returnValue(invocation, newVariant("(u)", getRole(object)));
    } else if (name == "GetRoleName") {
        returnValue(invocation, newVariant("(s)", std::string(getRoleName(object)).c_str()));
    } else if (name == "GetLocalizedRoleName") {
        returnValue(invocation, newVariant("(s)", getLocalizedRoleName(object).c_str()));
    } else if (name == "GetState") {
        const std::array<std::uint32_t, 2> states = getStates(object);
        void* builder = newBuilder("au");
        addToBuilder(builder, "u", states[0]);
        addToBuilder(builder, "u", states[1]);
        void* list = endBuilder(builder);
        unrefBuilder(builder);
        returnValue(invocation, newVariant("(@au)", list));
    } else if (name == "GetAttributes") {
        void* builder = newBuilder("a{ss}");
        addToBuilder(builder, "{ss}", "toolkit", "Haylen");
        // Readers take the place of an item and the count of its list from the attributes that the lists of web pages carry too.
        const Frame* frame = object.kind == Object::Kind::Element ? findFrame(object.output) : nullptr;
        const std::optional<std::pair<std::uint32_t, std::uint32_t>> place = frame != nullptr && frame->elements != nullptr ? frame->elements->findItemPlace(object.id) : std::nullopt;
        if (place) {
            addToBuilder(builder, "{ss}", "posinset", std::to_string(place->first).c_str());
            addToBuilder(builder, "{ss}", "setsize", std::to_string(place->second).c_str());
        }

        void* attributes = endBuilder(builder);
        unrefBuilder(builder);
        returnValue(invocation, newVariant("(@a{ss})", attributes));
    } else if (name == "GetApplication") {
        returnValue(invocation, newVariant("(@(so))", newReference({.kind = Object::Kind::Root})));
    } else if (name == "GetInterfaces") {
        void* builder = newBuilder("as");
        for (const char* offered : getInterfaces(object)) {
            addToBuilder(builder, "s", offered);
        }

        void* list = endBuilder(builder);
        unrefBuilder(builder);
        returnValue(invocation, newVariant("(@as)", list));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

void Accessibility::answerComponent(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    if (name == "Contains" || name == "GetAccessibleAtPoint") {
        int x = 0;
        int y = 0;
        std::uint32_t coordinates = 0;
        unpack(parameters, "(iiu)", &x, &y, &coordinates);
        const math::Rect2D area = getBounds(object, coordinates);
        const bool inside = area.contains(math::Vec2{static_cast<float>(x), static_cast<float>(y)});
        if (name == "Contains") {
            returnValue(invocation, newVariant("(b)", inside ? 1 : 0));
            return;
        }

        // The point moves into the coordinates of the window, where the elements lie.
        const math::Vec2 shift = getBounds(object, 1).getMin() - area.getMin();
        returnValue(invocation, newVariant("(@(so))", inside ? newReference(findAt(object, math::Vec2{static_cast<float>(x), static_cast<float>(y)} + shift)) : newVariant("(so)", "", kNullPath)));
    } else if (name == "GetExtents" || name == "GetPosition") {
        std::uint32_t coordinates = 0;
        unpack(parameters, "(u)", &coordinates);
        const math::Rect2D area = getBounds(object, coordinates);
        const auto x = static_cast<int>(std::lround(area.x));
        const auto y = static_cast<int>(std::lround(area.y));
        if (name == "GetPosition") {
            returnValue(invocation, newVariant("(ii)", x, y));
            return;
        }

        returnValue(invocation, newVariant("(@(iiii))", newRectangle(area)));
    } else if (name == "GetSize") {
        const math::Rect2D area = getBounds(object, 1);
        returnValue(invocation, newVariant("(ii)", static_cast<int>(std::lround(area.width)), static_cast<int>(std::lround(area.height))));
    } else if (name == "GetLayer") {
        returnValue(invocation, newVariant("(u)", object.kind == Object::Kind::Element ? kLayerWidget : kLayerWindow));
    } else if (name == "GetMDIZOrder") {
        returnValue(invocation, newVariant("(n)", 0));
    } else if (name == "GrabFocus") {
        const std::optional<AccessibilityElement> element = findElement(object);
        const bool focusable = element && element->can(AccessibilityElement::Focus);
        if (focusable) {
            perform(object, AccessibilityElement::Focus);
        }

        returnValue(invocation, newVariant("(b)", focusable ? 1 : 0));
    } else if (name == "GetAlpha") {
        returnValue(invocation, newVariant("(d)", 1.0));
    } else if (name == "ScrollTo") {
        // The areas bring the element into view as far as they have to, whichever edge the reader names.
        returnValue(invocation, newVariant("(b)", scrollIntoView(object) ? 1 : 0));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

void Accessibility::answerAction(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    const std::optional<AccessibilityElement> element = findElement(object);
    const std::vector<AccessibilityElement::Action> actions = element ? getActions(*element) : std::vector<AccessibilityElement::Action>{};
    const auto nameOf = [](AccessibilityElement::Action action) { return std::ranges::find(kActions, action, &std::pair<AccessibilityElement::Action, std::string_view>::first)->second.data(); };
    if (name == "GetActions") {
        void* builder = newBuilder("a(sss)");
        for (const AccessibilityElement::Action action : actions) {
            addToBuilder(builder, "(sss)", nameOf(action), "", "");
        }

        void* list = endBuilder(builder);
        unrefBuilder(builder);
        returnValue(invocation, newVariant("(@a(sss))", list));
        return;
    }

    int index = 0;
    unpack(parameters, "(i)", &index);
    const bool valid = index >= 0 && static_cast<std::size_t>(index) < actions.size();
    if (name == "DoAction") {
        if (valid) {
            perform(object, actions[static_cast<std::size_t>(index)]);
        }

        returnValue(invocation, newVariant("(b)", valid ? 1 : 0));
    } else if (name == "GetName" || name == "GetLocalizedName") {
        returnValue(invocation, newVariant("(s)", valid ? nameOf(actions[static_cast<std::size_t>(index)]) : ""));
    } else if (name == "GetDescription" || name == "GetKeyBinding") {
        returnValue(invocation, newVariant("(s)", ""));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

void* Accessibility::readProperty(void*, const char*, const char* path, const char* interface, const char* property, void**, void* data) {
    return BoundaryGuard::run(__func__, nullptr, [&] { return static_cast<Accessibility*>(data)->readValue(path, interface, property); });
}

void* Accessibility::readValue(const char* path, const char* interface, const char* property) const {
    const Object object = findObject(path);
    const std::string_view name = property;
    if (std::strcmp(interface, kAccessible) == 0) {
        if (name == "Name") {
            return newVariant("s", getName(object).c_str());
        }

        if (name == "Description") {
            return newVariant("s", getDescription(object).c_str());
        }

        if (name == "Parent") {
            if (object.kind == Object::Kind::Root) {
                return newVariant("(so)", parentName.c_str(), parentPath.c_str());
            }

            return newReference(getParent(object));
        }

        if (name == "ChildCount") {
            if (object.kind == Object::Kind::Root) {
                return newVariant("i", static_cast<int>(getWindows().size()));
            }

            return newVariant("i", findPlug(object) != nullptr ? 1 : static_cast<int>(getChildren(object).size()));
        }

        if (name == "AccessibleId") {
            return newVariant("s", object.kind == Object::Kind::Element ? std::to_string(object.id).c_str() : "");
        }

        if (name == "HelpText") {
            const std::optional<AccessibilityElement> element = findElement(object);
            return newVariant("s", object.kind == Object::Kind::Element && element ? core::Utf8::toValid(element->hint).c_str() : "");
        }

        return newVariant("s", "");
    }

    if (std::strcmp(interface, kAction) == 0) {
        const std::optional<AccessibilityElement> element = findElement(object);
        return newVariant("i", element ? static_cast<int>(getActions(*element).size()) : 0);
    }

    if (std::strcmp(interface, kValue) == 0) {
        // The engine knows the number of a value and not its range, so the range is the value itself and the text says the rest.
        const std::optional<AccessibilityElement> element = findElement(object);
        const std::string text = element ? core::Utf8::toValid(element->value) : std::string();
        if (name == "Text") {
            return newVariant("s", text.c_str());
        }

        return newVariant("d", name == "MinimumIncrement" ? 0.0 : readNumber(text));
    }

    if (std::strcmp(interface, kText) == 0) {
        const std::optional<AccessibilityElement> element = findElement(object);
        if (!element) {
            return newVariant("i", 0);
        }

        const TextOffsets content(*element);
        return newVariant("i", name == "CharacterCount" ? content.getLength() : content.getCaret());
    }

    if (std::strcmp(interface, kApplication) == 0) {
        if (name == "Id") {
            return newVariant("i", applicationId);
        }

        if (name == "ToolkitName") {
            return newVariant("s", "Haylen");
        }

        if (name == "Version") {
            return newVariant("s", std::string(core::Version::kString).c_str());
        }

        return newVariant("s", "2.1");
    }

    return nullptr;
}

// The registry numbers the app, and a screen reader that sets the value of a slider moves it a step toward the new value.
int Accessibility::writeProperty(void*, const char*, const char* path, const char* interface, const char* property, void* value, void**, void* data) {
    return BoundaryGuard::run(__func__, 0, [&] { return static_cast<Accessibility*>(data)->writeValue(path, interface, property, value); });
}

int Accessibility::writeValue(const char* path, const char* interface, const char* property, void* value) {
    const Object object = findObject(path);

    if (std::strcmp(interface, kApplication) == 0 && std::strcmp(property, "Id") == 0) {
        unpack(value, "i", &applicationId);
        return 1;
    }

    const std::optional<AccessibilityElement> element = findElement(object);
    if (std::strcmp(interface, kValue) == 0 && std::strcmp(property, "CurrentValue") == 0 && element) {
        double target = 0.0;
        unpack(value, "d", &target);
        const double current = readNumber(element->value);
        if (target > current && element->can(AccessibilityElement::Increment)) {
            perform(object, AccessibilityElement::Increment);
        } else if (target < current && element->can(AccessibilityElement::Decrement)) {
            perform(object, AccessibilityElement::Decrement);
        }

        return 1;
    }

    return 0;
}

// The places of AT-SPI count the code points of the text, which the element turns into its characters.
void Accessibility::answerText(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    const AccessibilityElement element = findElement(object).value();
    const TextOffsets content(element);
    if (name == "GetText") {
        int from = 0;
        int to = 0;
        unpack(parameters, "(ii)", &from, &to);
        returnValue(invocation, newVariant("(s)", content.getText({.start = from, .end = to}).c_str()));
    } else if (name == "GetTextBeforeOffset" || name == "GetTextAtOffset" || name == "GetTextAfterOffset" || name == "GetStringAtOffset") {
        answerTextUnit(content, name, parameters, invocation);
    } else if (name == "GetCharacterAtOffset") {
        int place = 0;
        unpack(parameters, "(i)", &place);
        returnValue(invocation, newVariant("(i)", static_cast<std::int32_t>(content.getCodePoint(place))));
    } else if (name == "GetNSelections") {
        const TextOffsets::Range selection = content.getSelection();
        returnValue(invocation, newVariant("(i)", selection.start != selection.end ? 1 : 0));
    } else if (name == "GetSelection") {
        int index = 0;
        unpack(parameters, "(i)", &index);
        const TextOffsets::Range selection = content.getSelection();
        const bool selected = index == 0 && selection.start != selection.end;
        returnValue(invocation, newVariant("(ii)", selected ? selection.start : 0, selected ? selection.end : 0));
    } else if (name == "SetCaretOffset" || name == "AddSelection" || name == "RemoveSelection" || name == "SetSelection") {
        answerSelection(object, element, name, parameters, invocation);
    } else if (name == "GetCharacterExtents" || name == "GetRangeExtents") {
        // The engine knows where the element lies and not where each of its characters lies, so every range of its text lies in the frame of the element.
        int from = 0;
        int to = 0;
        std::uint32_t coordinates = 0;
        if (name == "GetCharacterExtents") {
            unpack(parameters, "(iu)", &from, &coordinates);
        } else {
            unpack(parameters, "(iiu)", &from, &to, &coordinates);
        }

        returnValue(invocation, newRectangle(getBounds(object, coordinates)));
    } else if (name == "GetOffsetAtPoint") {
        returnValue(invocation, newVariant("(i)", -1));
    } else if (name == "GetAttributes" || name == "GetAttributeRun") {
        returnValue(invocation, newVariant("(@a{ss}ii)", newEmptyList("a{ss}"), 0, content.getLength()));
    } else if (name == "GetAttributeValue") {
        returnValue(invocation, newVariant("(s)", ""));
    } else if (name == "GetDefaultAttributes" || name == "GetDefaultAttributeSet") {
        returnValue(invocation, newVariant("(@a{ss})", newEmptyList("a{ss}")));
    } else if (name == "GetBoundedRanges") {
        returnValue(invocation, newVariant("(@a(iisv))", newEmptyList("a(iisv)")));
    } else if (name == "ScrollSubstringTo" || name == "ScrollSubstringToPoint") {
        returnValue(invocation, newVariant("(b)", scrollIntoView(object) ? 1 : 0));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

// The text of the unit that holds a place, or of the unit before or after it, with its range.
void Accessibility::answerTextUnit(const TextOffsets& content, std::string_view method, void* parameters, void* invocation) {
    int place = 0;
    std::uint32_t kind = 0;
    unpack(parameters, "(iu)", &place, &kind);
    const std::optional<TextOffsets::Unit> unit = method == "GetStringAtOffset" ? TextOffsets::fromGranularity(kind) : TextOffsets::fromBoundary(kind);
    if (!unit) {
        returnError(invocation, "org.freedesktop.DBus.Error.InvalidArgs", "The text has no such unit.");
        return;
    }

    int shift = 0;
    if (method == "GetTextBeforeOffset") {
        shift = -1;
    } else if (method == "GetTextAfterOffset") {
        shift = 1;
    }

    const TextOffsets::Range range = content.getRange(*unit, place, shift);
    returnValue(invocation, newVariant("(sii)", content.getText(range).c_str(), range.start, range.end));
}

// The text of an element has one selection, which is its caret when it selects nothing, and an element that takes a selection takes the one that a reader sets.
void Accessibility::answerSelection(const Object& object, const AccessibilityElement& element, std::string_view method, void* parameters, void* invocation) {
    const TextOffsets content(element);
    const TextOffsets::Range selection = content.getSelection();
    const bool selected = selection.start != selection.end;
    TextOffsets::Range wanted = selection;
    bool valid = false;
    if (method == "SetCaretOffset") {
        int place = 0;
        unpack(parameters, "(i)", &place);
        wanted = {.start = place, .end = place};
        valid = true;
    } else if (method == "AddSelection") {
        unpack(parameters, "(ii)", &wanted.start, &wanted.end);
        valid = !selected;
    } else if (method == "SetSelection") {
        int index = 0;
        unpack(parameters, "(iii)", &index, &wanted.start, &wanted.end);
        valid = index == 0;
    } else {
        int index = 0;
        unpack(parameters, "(i)", &index);
        wanted = {.start = selection.end, .end = selection.end};
        valid = index == 0 && selected;
    }

    const bool taken = valid && element.can(AccessibilityElement::SetSelection);
    if (taken) {
        const std::uint32_t first = content.toCharacter(wanted.start);
        const std::uint32_t last = wanted.start == wanted.end ? first : content.toCharacterAfter(wanted.end);
        performText(object, AccessibilityElement::SetSelection, std::min(first, last), std::max(first, last), {});
    }

    returnValue(invocation, newVariant("(b)", taken ? 1 : 0));
}

// A reader replaces the whole text, inserts at a place or deletes a range, which the element takes as a new text of its characters. The engine does not reach the clipboard of the reader, so it neither copies, cuts nor pastes.
void Accessibility::answerEditableText(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    const AccessibilityElement element = findElement(object).value();
    const TextOffsets content(element);
    if (name == "CopyText") {
        returnValue(invocation, nullptr);
        return;
    }

    if (name == "CutText" || name == "PasteText") {
        returnValue(invocation, newVariant("(b)", 0));
        return;
    }

    std::uint32_t first = 0;
    std::uint32_t last = 0;
    std::string replacement;
    if (name == "SetTextContents") {
        const char* contents = nullptr;
        unpack(parameters, "(&s)", &contents);
        last = content.getCharacterCount();
        replacement = contents;
    } else if (name == "InsertText") {
        // Some readers count the length of the text in bytes and others in characters, so the element takes the whole text.
        int place = 0;
        const char* inserted = nullptr;
        int size = 0;
        unpack(parameters, "(i&si)", &place, &inserted, &size);
        first = content.toCharacter(place);
        last = first;
        replacement = inserted;
    } else if (name == "DeleteText") {
        int from = 0;
        int to = 0;
        unpack(parameters, "(ii)", &from, &to);
        first = content.toCharacter(std::min(from, to));
        last = content.toCharacterAfter(std::max(from, to));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
        return;
    }

    const bool editable = element.can(AccessibilityElement::ReplaceText);
    if (editable) {
        performText(object, AccessibilityElement::ReplaceText, first, last, std::move(replacement));
    }

    returnValue(invocation, newVariant("(b)", editable ? 1 : 0));
}

void Accessibility::perform(const Object& object, AccessibilityElement::Action action) {
    if (object.kind == Object::Kind::Element) {
        Process::getCurrent().getSystemState().reportAccessibilityAction({.element = object.id, .action = action});
    }
}

bool Accessibility::scrollIntoView(const Object& object) {
    const std::optional<AccessibilityElement> element = findElement(object);
    if (!element || !element->can(AccessibilityElement::ScrollIntoView)) {
        return false;
    }

    perform(object, AccessibilityElement::ScrollIntoView);
    return true;
}

void Accessibility::performText(const Object& object, AccessibilityElement::Action action, std::uint32_t first, std::uint32_t last, std::string replacement) {
    Process::getCurrent().getSystemState().reportAccessibilityAction({.element = object.id, .action = action, .selectionStart = first, .selectionEnd = last, .text = std::move(replacement)});
}

void* Accessibility::newRectangle(const math::Rect2D& area) const {
    return newVariant("(iiii)", static_cast<int>(std::lround(area.x)), static_cast<int>(std::lround(area.y)), static_cast<int>(std::lround(area.width)), static_cast<int>(std::lround(area.height)));
}

void* Accessibility::newEmptyList(const char* type) const {
    void* builder = newBuilder(type);
    void* list = endBuilder(builder);
    unrefBuilder(builder);
    return list;
}

// The window of the app is `window` and its elements their ids, while the window of an output is `output` with the number of the output, whose elements follow that name with a dash and their ids.
Accessibility::Object Accessibility::findObject(const char* path) const {
    const std::string_view text = path;
    if (text == kRootPath) {
        return {.kind = Object::Kind::Root};
    }

    if (text == kWindowPath) {
        return {.kind = Object::Kind::Window};
    }

    const std::string_view prefix = kPrefix;
    if (!text.starts_with(prefix) || text.size() <= prefix.size() + 1 || text[prefix.size()] != '/') {
        return {};
    }

    std::string_view name = text.substr(prefix.size() + 1);
    Object object{.kind = Object::Kind::Element};
    if (name.starts_with(kOutputName)) {
        name.remove_prefix(kOutputName.size());
        const std::size_t dash = name.find('-');
        const std::optional<std::uint64_t> output = readId(name.substr(0, dash));
        if (!output || *output == 0 || *output > std::numeric_limits<std::uint32_t>::max() || findFrame(static_cast<std::uint32_t>(*output)) == nullptr) {
            return {};
        }

        object.output = static_cast<std::uint32_t>(*output);
        if (dash == std::string_view::npos) {
            return {.kind = Object::Kind::Window, .output = object.output};
        }

        name.remove_prefix(dash + 1);
    }

    const std::optional<std::uint64_t> id = readId(name);
    if (!id) {
        return {};
    }

    object.id = *id;
    return findElement(object) ? object : Object{};
}

std::optional<std::uint64_t> Accessibility::readId(std::string_view text) noexcept {
    std::uint64_t id = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }

    return id;
}

// The window of the app is output 0.
const Accessibility::Frame* Accessibility::findFrame(std::uint32_t output) const noexcept {
    if (output == 0) {
        return &app;
    }

    const auto found = std::ranges::find(outputs, output, &Frame::output);
    return found != outputs.end() ? &*found : nullptr;
}

// The window of the app comes first, and the windows of outputs follow in the order they opened.
std::vector<Accessibility::Object> Accessibility::getWindows() const {
    std::vector<Object> windows{{.kind = Object::Kind::Window}};
    for (const Frame& frame : outputs) {
        windows.push_back({.kind = Object::Kind::Window, .output = frame.output});
    }

    return windows;
}

// The element as the update gave it, with its bounds in the content of its parent.
std::optional<AccessibilityElement> Accessibility::findElement(const Object& object) const {
    const Frame* frame = object.kind == Object::Kind::Element ? findFrame(object.output) : nullptr;
    if (frame == nullptr || frame->elements == nullptr) {
        return std::nullopt;
    }

    std::optional<AccessibilityElements::Entry> entry = frame->elements->find(object.id);
    if (!entry) {
        return std::nullopt;
    }

    return std::move(entry->element);
}

// The part of an element that shows, in framebuffer pixels.
std::optional<math::Rect2D> Accessibility::getScreenBounds(const Object& object) const {
    const Frame* frame = findFrame(object.output);
    return frame != nullptr && frame->elements != nullptr ? frame->elements->getScreenBounds(object.id) : std::nullopt;
}

// The framebuffer of the window of an output is the window itself, pixel for pixel.
math::Vec2 Accessibility::getFramebufferSize(const Frame& frame) noexcept {
    return frame.output == 0 ? NativeWindow::getFramebufferSize() : frame.pixels;
}

float Accessibility::getScale(const Frame& frame) noexcept {
    return frame.output == 0 ? NativeWindow::getScale() : frame.pixelDensity;
}

math::Vec2 Accessibility::getOrigin(const Frame& frame) {
    if (frame.output == 0) {
        return X11Desktop::getOrigin();
    }

    return frame.window != 0 ? X11Desktop::getOrigin(frame.window) : math::Vec2{};
}

std::string Accessibility::getPath(const Object& object) const {
    switch (object.kind) {
    case Object::Kind::Root:
        return kRootPath;
    case Object::Kind::Window:
        return object.output == 0 ? std::string(kWindowPath) : std::format("{}/{}{}", kPrefix, kOutputName, object.output);
    case Object::Kind::Element:
        return object.output == 0 ? std::format("{}/{}", kPrefix, object.id) : std::format("{}/{}{}-{}", kPrefix, kOutputName, object.output, object.id);
    case Object::Kind::None:
        break;
    }

    return kNullPath;
}

void* Accessibility::newReference(const Object& object) const {
    return newVariant("(so)", object.kind == Object::Kind::None ? "" : uniqueName.c_str(), getPath(object).c_str());
}

void* Accessibility::newReference(const Plug& plug) const {
    return newVariant("(so)", plug.name.c_str(), plug.path.c_str());
}

// The tree of the view that an element shows, which takes the place of the children of the element.
const Accessibility::Plug* Accessibility::findPlug(const Object& object) const {
    const std::optional<AccessibilityElement> element = findElement(object);
    if (!element || element->nativeView == 0) {
        return nullptr;
    }

    const auto found = plugs.find(element->nativeView);
    return found != plugs.end() ? &found->second : nullptr;
}

Accessibility::Object Accessibility::getParent(const Object& object) const {
    if (object.kind == Object::Kind::Window) {
        return {.kind = Object::Kind::Root};
    }

    const std::optional<AccessibilityElement> element = findElement(object);
    if (!element) {
        return {};
    }

    const Object parent{.kind = Object::Kind::Element, .id = element->parent, .output = object.output};
    if (element->parent == 0 || !findElement(parent)) {
        return {.kind = Object::Kind::Window, .output = object.output};
    }

    return parent;
}

std::vector<std::uint64_t> Accessibility::getChildren(const Object& object) const {
    const bool window = object.kind == Object::Kind::Window;
    const Frame* frame = window || object.kind == Object::Kind::Element ? findFrame(object.output) : nullptr;
    if (frame == nullptr || frame->elements == nullptr) {
        return {};
    }

    return frame->elements->getChildren(window ? 0 : object.id);
}

std::vector<const char*> Accessibility::getInterfaces(const Object& object) const {
    switch (object.kind) {
    case Object::Kind::Root:
        return {kAccessible, kApplication};
    case Object::Kind::Window:
        return {kAccessible, kComponent};
    case Object::Kind::Element:
        break;
    case Object::Kind::None:
        return {};
    }

    std::vector<const char*> interfaces{kAccessible, kComponent};
    const AccessibilityElement element = findElement(object).value();
    if (!getActions(element).empty()) {
        interfaces.push_back(kAction);
    }

    if (hasValue(element)) {
        interfaces.push_back(kValue);
    }

    if (TextOffsets::hasText(element)) {
        interfaces.push_back(kText);
    }

    if (element.can(AccessibilityElement::ReplaceText)) {
        interfaces.push_back(kEditableText);
    }

    return interfaces;
}

std::string Accessibility::getName(const Object& object) const {
    if (object.kind == Object::Kind::Root || (object.kind == Object::Kind::Window && object.output == 0)) {
        return core::Utf8::toValid(X11Desktop::getTitle());
    }

    if (object.kind == Object::Kind::Window) {
        const Frame* frame = findFrame(object.output);
        return frame != nullptr && frame->window != 0 ? core::Utf8::toValid(X11Desktop::getTitle(frame->window)) : std::string();
    }

    const std::optional<AccessibilityElement> element = findElement(object);
    return element ? core::Utf8::toValid(element->label) : std::string();
}

std::string Accessibility::getDescription(const Object& object) const {
    const std::optional<AccessibilityElement> element = findElement(object);
    return element ? getDescription(*element) : std::string();
}

// The value of an element that serves neither a value nor a text interface, such as the choice of a combo box, comes before its hint.
std::string Accessibility::getDescription(const AccessibilityElement& element) {
    if (hasValue(element) || TextOffsets::hasText(element) || element.value.empty()) {
        return core::Utf8::toValid(element.hint);
    }

    return core::Utf8::toValid(element.hint.empty() ? element.value : element.value + ". " + element.hint);
}

std::uint32_t Accessibility::getRole(const Object& object) const {
    if (object.kind == Object::Kind::Root) {
        return kRoleApplication;
    }

    const std::optional<AccessibilityElement> element = findElement(object);
    return element ? kRoles[static_cast<std::size_t>(element->role)] : kRoleFrame;
}

std::string_view Accessibility::getRoleName(const Object& object) const {
    if (object.kind == Object::Kind::Root) {
        return "application";
    }

    const std::optional<AccessibilityElement> element = findElement(object);
    return element ? RoleNames::name(element->role) : "frame";
}

// The role that the app or a plugin names for the element, which an assistive technology says in place of the name of its role.
std::string Accessibility::getLocalizedRoleName(const Object& object) const {
    if (object.kind == Object::Kind::Element) {
        const std::optional<AccessibilityElement> element = findElement(object);
        if (element && !element->roleDescription.empty()) {
            return core::Utf8::toValid(element->roleDescription);
        }
    }

    return std::string(getRoleName(object));
}

std::array<std::uint32_t, 2> Accessibility::getStates(const Object& object) const {
    if (object.kind == Object::Kind::Element) {
        const std::optional<AccessibilityElement> element = findElement(object);
        const Frame* frame = findFrame(object.output);
        return element && frame != nullptr ? getStates(*element, object.id == frame->focused) : std::array<std::uint32_t, 2>{};
    }

    std::array<std::uint32_t, 2> states{};
    if (object.kind == Object::Kind::Window) {
        for (const std::uint32_t state : {kStateEnabled, kStateSensitive, kStateShowing, kStateVisible}) {
            states[state / 32] |= 1U << (state % 32);
        }

        if (active && object.output == 0) {
            states[kStateActive / 32] |= 1U << (kStateActive % 32);
        }
    }

    return states;
}

std::array<std::uint32_t, 2> Accessibility::getStates(const AccessibilityElement& element, bool focused) {
    using Role = AccessibilityElement::Role;
    std::array<std::uint32_t, 2> states{};
    // clang-format off
    const auto set = [&states](std::uint32_t state, bool on) {
        if (on) {
            states[state / 32] |= 1U << (state % 32);
        }
    };
    // clang-format on
    const bool disabled = element.has(AccessibilityElement::Disabled);
    set(kStateEnabled, !disabled);
    set(kStateSensitive, !disabled);
    set(kStateShowing, true);
    set(kStateVisible, true);
    set(kStateFocusable, element.can(AccessibilityElement::Focus));
    set(kStateFocused, focused);
    set(kStateCheckable, element.role == Role::CheckBox || element.role == Role::Switch || element.role == Role::RadioButton);
    set(kStateChecked, element.has(AccessibilityElement::Checked));
    set(kStateSelectable, element.role == Role::Tab || element.role == Role::RadioButton || element.has(AccessibilityElement::Selected));
    set(kStateSelected, element.has(AccessibilityElement::Selected));
    set(kStateExpandable, element.role == Role::ComboBox || element.has(AccessibilityElement::Expanded));
    set(kStateExpanded, element.has(AccessibilityElement::Expanded));
    set(kStateBusy, element.has(AccessibilityElement::Busy));
    set(kStateEditable, element.role == Role::TextField || element.can(AccessibilityElement::ReplaceText));
    set(kStateSingleLine, element.role == Role::TextField);
    set(kStateSelectableText, TextOffsets::hasText(element) && element.can(AccessibilityElement::SetSelection));
    return states;
}

// The part of an element that shows is in framebuffer pixels, which the scale of its window turns into the pixels of the window. The screen takes the corner of the window on it, and a parent is the element around, or the window for the elements at the top.
math::Rect2D Accessibility::getBounds(const Object& object, std::uint32_t coordinates) const {
    const Frame* frame = findFrame(object.output);
    if (frame == nullptr) {
        return {};
    }

    const std::optional<math::Rect2D> shown = object.kind == Object::Kind::Element ? getScreenBounds(object) : std::nullopt;
    const math::Vec2 size = getFramebufferSize(*frame);
    const math::Rect2D framebuffer = shown ? *shown : math::Rect2D{0.0F, 0.0F, size.x, size.y};
    const float scale = getScale(*frame);
    math::Rect2D area{framebuffer.x / scale, framebuffer.y / scale, framebuffer.width / scale, framebuffer.height / scale};
    if (coordinates == 0) {
        const math::Vec2 origin = getOrigin(*frame);
        area.x += origin.x;
        area.y += origin.y;
    } else if (coordinates == 2 && shown) {
        const std::optional<AccessibilityElement> element = findElement(object);
        const std::optional<math::Rect2D> parent = element ? getScreenBounds({.kind = Object::Kind::Element, .id = element->parent, .output = object.output}) : std::nullopt;
        if (parent) {
            area.x -= parent->x / scale;
            area.y -= parent->y / scale;
        }
    }

    return area;
}

// The deepest element under a point in the pixels of the window, which the scale of the window turns into framebuffer pixels, where later siblings lie above earlier ones.
Accessibility::Object Accessibility::findAt(const Object& object, math::Vec2 point) const {
    if (object.kind == Object::Kind::Root) {
        return findAt({.kind = Object::Kind::Window}, point);
    }

    const Frame* frame = findFrame(object.output);
    if (frame == nullptr) {
        return object;
    }

    const std::vector<std::uint64_t> found = getChildren(object);
    const math::Vec2 pixel = point * getScale(*frame);
    for (auto child = found.rbegin(); child != found.rend(); ++child) {
        const Object element{.kind = Object::Kind::Element, .id = *child, .output = object.output};
        const std::optional<math::Rect2D> shown = getScreenBounds(element);
        if (shown && shown->contains(pixel)) {
            return findAt(element, point);
        }
    }

    return object;
}

std::vector<AccessibilityElement::Action> Accessibility::getActions(const AccessibilityElement& element) {
    std::vector<AccessibilityElement::Action> actions;
    for (const auto& [action, name] : kActions) {
        if (element.can(action)) {
            actions.push_back(action);
        }
    }

    return actions;
}

bool Accessibility::hasValue(const AccessibilityElement& element) noexcept {
    return element.role == AccessibilityElement::Role::Slider || element.role == AccessibilityElement::Role::ProgressBar;
}

double Accessibility::readNumber(std::string_view text) noexcept {
    double number = 0.0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

void Accessibility::emit(const Object& object, const char* interface, const char* signal, const char* detail, int first, int second, void* data) {
    emitSignal(bus, nullptr, getPath(object).c_str(), interface, signal, newVariant("(siiv@a{sv})", detail, first, second, data, newEmptyList("a{sv}")), nullptr);
}

void Accessibility::announceChild(const Frame& frame, const ToldElements::ChildChange& change) {
    const Object parent = change.parent == 0 ? Object{.kind = Object::Kind::Window, .output = frame.output} : Object{.kind = Object::Kind::Element, .id = change.parent, .output = frame.output};
    const Object child{.kind = Object::Kind::Element, .id = change.child, .output = frame.output};
    emit(parent, kObjectEvents, "ChildrenChanged", change.added ? "add" : "remove", static_cast<int>(change.index), 0, newReference(child));
}

// An element tells what changed in its name, description, value, text and states.
void Accessibility::announceProperties(const Frame& frame, const AccessibilityElement& before, const AccessibilityElement& after) {
    const Object object{.kind = Object::Kind::Element, .id = after.id, .output = frame.output};
    if (after.label != before.label) {
        emit(object, kObjectEvents, "PropertyChange", "accessible-name", 0, 0, newVariant("s", core::Utf8::toValid(after.label).c_str()));
    }

    if (hasValue(after) && after.value != before.value) {
        emit(object, kObjectEvents, "PropertyChange", "accessible-value", 0, 0, newVariant("d", readNumber(after.value)));
    }

    const std::string description = getDescription(after);
    if (description != getDescription(before)) {
        emit(object, kObjectEvents, "PropertyChange", "accessible-description", 0, 0, newVariant("s", description.c_str()));
    }

    if (TextOffsets::hasText(after)) {
        announceText(object, before, after);
    }

    const std::array<std::uint32_t, 2> states = getStates(after, false);
    const std::array<std::uint32_t, 2> statesBefore = getStates(before, false);
    for (const auto& [state, name] : kAnnouncedStates) {
        const bool on = (states[state / 32] & (1U << (state % 32))) != 0;
        if (on != ((statesBefore[state / 32] & (1U << (state % 32))) != 0)) {
            emit(object, kObjectEvents, "StateChanged", name, on ? 1 : 0, 0, newVariant("i", 0));
        }
    }
}

// A text tells the code points that left and joined it, as a field of the desktop does when a person types, and then where its caret went and that its selection changed.
void Accessibility::announceText(const Object& object, const AccessibilityElement& before, const AccessibilityElement& after) {
    const TextOffsets::Change change = TextOffsets::compare(before, after);
    if (change.removed) {
        emit(object, kObjectEvents, "TextChanged", "delete", change.removed->start, change.removed->length, newVariant("s", change.removed->text.c_str()));
    }

    if (change.inserted) {
        emit(object, kObjectEvents, "TextChanged", "insert", change.inserted->start, change.inserted->length, newVariant("s", change.inserted->text.c_str()));
    }

    if (change.caret) {
        emit(object, kObjectEvents, "TextCaretMoved", "", *change.caret, 0, newVariant("i", 0));
    }

    if (change.selectionChanged) {
        emit(object, kObjectEvents, "TextSelectionChanged", "", 0, 0, newVariant("s", ""));
    }
}

// The focus tells where it went.
void Accessibility::announceFocus(const Frame& frame, std::uint64_t focusedBefore) {
    if (frame.focused == focusedBefore) {
        return;
    }

    if (frame.told.contains(focusedBefore)) {
        emit({.kind = Object::Kind::Element, .id = focusedBefore, .output = frame.output}, kObjectEvents, "StateChanged", "focused", 0, 0, newVariant("i", 0));
    }

    if (frame.told.contains(frame.focused)) {
        const Object object{.kind = Object::Kind::Element, .id = frame.focused, .output = frame.output};
        emit(object, kObjectEvents, "StateChanged", "focused", 1, 0, newVariant("i", 0));
        emit(object, kFocusEvents, "Focus", "", 0, 0, newVariant("i", 0));
    }
}

} // namespace haylen::platform::linux
