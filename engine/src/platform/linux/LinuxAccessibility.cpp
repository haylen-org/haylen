#include "platform/linux/LinuxAccessibility.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

#include "haylen/core/Utf8.hpp"
#include "haylen/core/Version.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/linux/LinuxGlib.hpp"
#include "platform/linux/X11Desktop.hpp"

namespace haylen::platform {

void (*LinuxAccessibility::busGet)(int, void*, ReadyCallback, void*) = nullptr;
void* (*LinuxAccessibility::busGetFinish)(void*, void**) = nullptr;
void (*LinuxAccessibility::call)(void*, const char*, const char*, const char*, const char*, void*, const char*, int, int, void*, ReadyCallback, void*) = nullptr;
void* (*LinuxAccessibility::callFinish)(void*, void*, void**) = nullptr;
void (*LinuxAccessibility::connect)(const char*, int, void*, void*, ReadyCallback, void*) = nullptr;
void* (*LinuxAccessibility::connectFinish)(void*, void**) = nullptr;
unsigned int (*LinuxAccessibility::registerSubtree)(void*, const char*, const SubtreeTable*, int, void*, void (*)(void*), void**) = nullptr;
unsigned int (*LinuxAccessibility::registerObject)(void*, const char*, void*, const InterfaceTable*, void*, void (*)(void*), void**) = nullptr;
int (*LinuxAccessibility::emitSignal)(void*, const char*, const char*, const char*, const char*, void*, void**) = nullptr;
unsigned int (*LinuxAccessibility::subscribe)(void*, const char*, const char*, const char*, const char*, const char*, int, SignalCallback, void*, void (*)(void*)) = nullptr;
const char* (*LinuxAccessibility::getUniqueName)(void*) = nullptr;
void (*LinuxAccessibility::returnValue)(void*, void*) = nullptr;
void (*LinuxAccessibility::returnError)(void*, const char*, const char*) = nullptr;
void* (*LinuxAccessibility::parseNode)(const char*, void**) = nullptr;
void* (*LinuxAccessibility::lookupInterface)(void*, const char*) = nullptr;
void* (*LinuxAccessibility::refInterface)(void*) = nullptr;
void* (*LinuxAccessibility::newVariant)(const char*, ...) = nullptr;
void (*LinuxAccessibility::unpack)(void*, const char*, ...) = nullptr;
void* (*LinuxAccessibility::getChild)(void*, std::size_t) = nullptr;
std::size_t (*LinuxAccessibility::countChildren)(void*) = nullptr;
const char* (*LinuxAccessibility::getString)(void*, std::size_t*) = nullptr;
int (*LinuxAccessibility::getBoolean)(void*) = nullptr;
void* (*LinuxAccessibility::getInner)(void*) = nullptr;
void (*LinuxAccessibility::unref)(void*) = nullptr;
void* (*LinuxAccessibility::newBuilder)(const char*) = nullptr;
void (*LinuxAccessibility::addToBuilder)(void*, const char*, ...) = nullptr;
void* (*LinuxAccessibility::endBuilder)(void*) = nullptr;
void (*LinuxAccessibility::unrefBuilder)(void*) = nullptr;
void* (*LinuxAccessibility::allocateZeroed)(std::size_t) = nullptr;

const LinuxAccessibility::InterfaceTable LinuxAccessibility::kInterfaceTable{.method = answer, .get = readProperty, .set = writeProperty};
const LinuxAccessibility::InterfaceTable LinuxAccessibility::kCacheTable{.method = answerCache};
const LinuxAccessibility::SubtreeTable LinuxAccessibility::kSubtreeTable{.enumerate = enumerate, .introspect = introspect, .dispatch = dispatch};

void* LinuxAccessibility::bus = nullptr;
void* LinuxAccessibility::node = nullptr;
std::string LinuxAccessibility::uniqueName;
std::string LinuxAccessibility::parentName;
std::string LinuxAccessibility::parentPath = kNullPath;
bool LinuxAccessibility::enabled = false;
bool LinuxAccessibility::screenReader = false;
bool LinuxAccessibility::asked = false;
bool LinuxAccessibility::active = false;
int LinuxAccessibility::applicationId = 0;
std::shared_ptr<const AccessibilityElements> LinuxAccessibility::elements;
LinuxToldElements LinuxAccessibility::told;
std::uint64_t LinuxAccessibility::focusedElement = 0;

// The session bus names the accessibility bus, where the app serves its objects, and tells whether assistive technologies run.
void LinuxAccessibility::start() {
    void* library = LinuxGlib::open();
    if (library == nullptr || !load(library)) {
        return;
    }

    node = parseNode(kIntrospection, nullptr);
    if (node != nullptr) {
        busGet(kSessionBus, nullptr, sessionReady, nullptr);
    }
}

bool LinuxAccessibility::load(void* library) {
    return LinuxGlib::find(library, busGet, "g_bus_get") && LinuxGlib::find(library, busGetFinish, "g_bus_get_finish") && LinuxGlib::find(library, call, "g_dbus_connection_call") && LinuxGlib::find(library, callFinish, "g_dbus_connection_call_finish") && LinuxGlib::find(library, connect, "g_dbus_connection_new_for_address") && LinuxGlib::find(library, connectFinish, "g_dbus_connection_new_for_address_finish") && LinuxGlib::find(library, registerSubtree, "g_dbus_connection_register_subtree") && LinuxGlib::find(library, registerObject, "g_dbus_connection_register_object") && LinuxGlib::find(library, emitSignal, "g_dbus_connection_emit_signal") && LinuxGlib::find(library, subscribe, "g_dbus_connection_signal_subscribe") && LinuxGlib::find(library, getUniqueName, "g_dbus_connection_get_unique_name") && LinuxGlib::find(library, returnValue, "g_dbus_method_invocation_return_value") && LinuxGlib::find(library, returnError, "g_dbus_method_invocation_return_dbus_error") && LinuxGlib::find(library, parseNode, "g_dbus_node_info_new_for_xml") && LinuxGlib::find(library, lookupInterface, "g_dbus_node_info_lookup_interface") && LinuxGlib::find(library, refInterface, "g_dbus_interface_info_ref") && LinuxGlib::find(library, newVariant, "g_variant_new") && LinuxGlib::find(library, unpack, "g_variant_get") && LinuxGlib::find(library, getChild, "g_variant_get_child_value") && LinuxGlib::find(library, countChildren, "g_variant_n_children") && LinuxGlib::find(library, getString, "g_variant_get_string") && LinuxGlib::find(library, getBoolean, "g_variant_get_boolean") && LinuxGlib::find(library, getInner, "g_variant_get_variant") && LinuxGlib::find(library, unref, "g_variant_unref") && LinuxGlib::find(library, newBuilder, "g_variant_builder_new") && LinuxGlib::find(library, addToBuilder, "g_variant_builder_add") && LinuxGlib::find(library, endBuilder, "g_variant_builder_end") && LinuxGlib::find(library, unrefBuilder, "g_variant_builder_unref") && LinuxGlib::find(library, allocateZeroed, "g_malloc0");
}

bool LinuxAccessibility::isWanted() noexcept {
    return bus != nullptr && (enabled || screenReader || asked);
}

void LinuxAccessibility::sessionReady(void*, void* result, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        void* session = busGetFinish(result, nullptr);
        if (session == nullptr) {
            return;
        }

        subscribe(session, "org.a11y.Bus", "org.freedesktop.DBus.Properties", "PropertiesChanged", "/org/a11y/bus", "org.a11y.Status", 0, statusChanged, nullptr, nullptr);
        call(session, "org.a11y.Bus", "/org/a11y/bus", "org.freedesktop.DBus.Properties", "GetAll", newVariant("(s)", "org.a11y.Status"), "(a{sv})", 0, kTimeoutMilliseconds, nullptr, statusRead, nullptr);
        call(session, "org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress", nullptr, "(s)", 0, kTimeoutMilliseconds, nullptr, addressRead, nullptr);
    });
    // clang-format on
}

void LinuxAccessibility::statusRead(void* source, void* result, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        void* reply = callFinish(source, result, nullptr);
        if (reply == nullptr) {
            return;
        }

        void* entries = getChild(reply, 0);
        applyStatus(entries);
        unref(entries);
        unref(reply);
    });
    // clang-format on
}

// The bus signals the properties of its status that changed, with their names and values in its second argument.
void LinuxAccessibility::statusChanged(void*, const char*, const char*, const char*, const char*, void* parameters, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        void* entries = getChild(parameters, 1);
        applyStatus(entries);
        unref(entries);
    });
    // clang-format on
}

// An assistive technology that runs turns `IsEnabled` on, and a screen reader also `ScreenReaderEnabled`.
void LinuxAccessibility::applyStatus(void* entries) {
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

void LinuxAccessibility::addressRead(void* source, void* result, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        void* reply = callFinish(source, result, nullptr);
        if (reply == nullptr) {
            return;
        }

        void* address = getChild(reply, 0);
        connect(getString(address, nullptr), kConnectionFlags, nullptr, nullptr, busReady, nullptr);
        unref(address);
        unref(reply);
    });
    // clang-format on
}

// The objects of the app answer under one path, and the registry of the bus lists the app once it embeds its root.
void LinuxAccessibility::busReady(void*, void* result, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        bus = connectFinish(result, nullptr);
        if (bus == nullptr) {
            return;
        }

        uniqueName = getUniqueName(bus);
        registerSubtree(bus, kPrefix, &kSubtreeTable, kDispatchToUnenumerated, nullptr, nullptr, nullptr);
        registerObject(bus, kCachePath, lookupInterface(node, kCache), &kCacheTable, nullptr, nullptr, nullptr);
        call(bus, "org.a11y.atspi.Registry", kRootPath, "org.a11y.atspi.Socket", "Embed", newVariant("((so))", uniqueName.c_str(), kRootPath), "((so))", 0, kTimeoutMilliseconds, nullptr, embedded, nullptr);
    });
    // clang-format on
}

// The registry answers with the desktop, the parent of the root of the app.
void LinuxAccessibility::embedded(void* source, void* result, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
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
    });
    // clang-format on
}

// The elements given again tell what changed since the assistive technologies last heard of them, before the children that left and joined their parents, and the focus comes last.
void LinuxAccessibility::update(const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes) {
    elements = source;
    const std::uint64_t focusedBefore = focusedElement;
    focusedElement = changes.focused;
    const LinuxToldElements::Report& report = told.apply(*source, changes);
    if (bus == nullptr) {
        return;
    }

    for (const LinuxToldElements::PropertyChange& change : report.properties) {
        announceProperties(change.before, change.after);
    }

    for (const LinuxToldElements::ChildChange& change : report.children) {
        announceChild(change);
    }

    announceFocus(focusedBefore);
}

// The window announces the text with the politeness of a live region, as screen readers that read the announcements of AT-SPI expect.
void LinuxAccessibility::announce(std::string_view text, bool interrupt) {
    if (bus != nullptr) {
        emit({.kind = Object::Kind::Window}, kObjectEvents, "Announcement", "", interrupt ? kAssertive : kPolite, 0, newVariant("s", core::Utf8::toValid(text).c_str()));
    }
}

void LinuxAccessibility::setActive(bool value) {
    active = value;

    if (bus == nullptr) {
        return;
    }

    const Object window{.kind = Object::Kind::Window};
    emit(window, kObjectEvents, "StateChanged", "active", value ? 1 : 0, 0, newVariant("i", 0));
    emit(window, kWindowEvents, value ? "Activate" : "Deactivate", "", 0, 0, newVariant("s", getName(window).c_str()));
}

// The subtree has no fixed children to list, since its elements come and go with the frames.
char** LinuxAccessibility::enumerate(void*, const char*, const char*, void*) {
    return BoundaryGuard::run(__func__, nullptr, [&]() -> char** { return static_cast<char**>(allocateZeroed(sizeof(char*))); });
}

void** LinuxAccessibility::introspect(void*, const char*, const char*, const char* name, void*) {
    // clang-format off
    return BoundaryGuard::run(__func__, nullptr, [&]() -> void** {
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
    });
    // clang-format on
}

const void* LinuxAccessibility::dispatch(void*, const char*, const char*, const char* interface, const char* name, void** out, void*) {
    const Object object = name == nullptr ? Object{} : findObject((std::string(kPrefix) + "/" + name).c_str());
    const std::vector<const char*> interfaces = object.kind == Object::Kind::None ? std::vector<const char*>{} : getInterfaces(object);
    if (std::ranges::none_of(interfaces, [interface](const char* offered) { return std::strcmp(offered, interface) == 0; })) {
        return nullptr;
    }

    *out = nullptr;
    return &kInterfaceTable;
}

// Screen readers ask the cache for every object of an app at once, and an empty cache makes them ask each object, whose elements change with the frames.
void LinuxAccessibility::answerCache(void*, const char*, const char*, const char*, const char*, void*, void* invocation, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        returnValue(invocation, newVariant("(@a((so)(so)(so)iiassusau))", newEmptyList("a((so)(so)(so)iiassusau)")));
    });
    // clang-format on
}

void LinuxAccessibility::answer(void*, const char*, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void*) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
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
    });
    // clang-format on
}

// A screen reader that asks for the children of the app reads it, so the UI builds the tree from then on.
void LinuxAccessibility::answerAccessible(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    if (name == "GetChildren" || name == "GetChildAtIndex") {
        asked = true;
    }

    if (name == "GetChildAtIndex") {
        int index = 0;
        unpack(parameters, "(i)", &index);
        if (object.kind == Object::Kind::Root) {
            returnValue(invocation, newVariant("(@(so))", index == 0 ? newReference({.kind = Object::Kind::Window}) : newVariant("(so)", "", kNullPath)));
            return;
        }

        const std::vector<std::uint64_t> found = getChildren(object);
        const bool inside = index >= 0 && static_cast<std::size_t>(index) < found.size();
        returnValue(invocation, newVariant("(@(so))", inside ? newReference({.kind = Object::Kind::Element, .id = found[static_cast<std::size_t>(index)]}) : newVariant("(so)", "", kNullPath)));
    } else if (name == "GetChildren") {
        void* builder = newBuilder("a(so)");
        if (object.kind == Object::Kind::Root) {
            addToBuilder(builder, "@(so)", newReference({.kind = Object::Kind::Window}));
        } else {
            for (const std::uint64_t child : getChildren(object)) {
                addToBuilder(builder, "@(so)", newReference({.kind = Object::Kind::Element, .id = child}));
            }
        }

        void* list = endBuilder(builder);
        unrefBuilder(builder);
        returnValue(invocation, newVariant("(@a(so))", list));
    } else if (name == "GetIndexInParent") {
        int index = 0;
        if (object.kind == Object::Kind::Element) {
            const std::vector<std::uint64_t> siblings = getChildren(getParent(object));
            index = static_cast<int>(std::ranges::find(siblings, object.id) - siblings.begin());
        }

        returnValue(invocation, newVariant("(i)", object.kind == Object::Kind::Root ? -1 : index));
    } else if (name == "GetRelationSet") {
        returnValue(invocation, newVariant("(@a(ua(so)))", newEmptyList("a(ua(so))")));
    } else if (name == "GetRole") {
        returnValue(invocation, newVariant("(u)", getRole(object)));
    } else if (name == "GetRoleName" || name == "GetLocalizedRoleName") {
        returnValue(invocation, newVariant("(s)", std::string(getRoleName(object)).c_str()));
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

void LinuxAccessibility::answerComponent(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    if (name == "Contains" || name == "GetAccessibleAtPoint") {
        int x = 0;
        int y = 0;
        std::uint32_t coordinates = 0;
        unpack(parameters, "(iiu)", &x, &y, &coordinates);
        const math::Rect area = getBounds(object, coordinates);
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
        const math::Rect area = getBounds(object, coordinates);
        const auto x = static_cast<int>(std::lround(area.x));
        const auto y = static_cast<int>(std::lround(area.y));
        if (name == "GetPosition") {
            returnValue(invocation, newVariant("(ii)", x, y));
            return;
        }

        returnValue(invocation, newVariant("(@(iiii))", newRectangle(area)));
    } else if (name == "GetSize") {
        const math::Rect area = getBounds(object, 1);
        returnValue(invocation, newVariant("(ii)", static_cast<int>(std::lround(area.width)), static_cast<int>(std::lround(area.height))));
    } else if (name == "GetLayer") {
        returnValue(invocation, newVariant("(u)", object.kind == Object::Kind::Element ? kLayerWidget : kLayerWindow));
    } else if (name == "GetMDIZOrder") {
        returnValue(invocation, newVariant("(n)", 0));
    } else if (name == "GrabFocus") {
        const std::optional<AccessibilityElement> element = object.kind == Object::Kind::Element ? findElement(object.id) : std::nullopt;
        const bool focusable = element && element->can(AccessibilityElement::Focus);
        if (focusable) {
            perform(object, AccessibilityElement::Focus);
        }

        returnValue(invocation, newVariant("(b)", focusable ? 1 : 0));
    } else if (name == "GetAlpha") {
        returnValue(invocation, newVariant("(d)", 1.0));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

void LinuxAccessibility::answerAction(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    const std::optional<AccessibilityElement> element = findElement(object.id);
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

void* LinuxAccessibility::readProperty(void*, const char*, const char* path, const char* interface, const char* property, void**, void*) {
    // clang-format off
    return BoundaryGuard::run(__func__, nullptr, [&]() -> void* {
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
                return newVariant("i", object.kind == Object::Kind::Root ? 1 : static_cast<int>(getChildren(object).size()));
            }

            if (name == "AccessibleId") {
                return newVariant("s", object.kind == Object::Kind::Element ? std::to_string(object.id).c_str() : "");
            }

            if (name == "HelpText") {
                const std::optional<AccessibilityElement> element = findElement(object.id);
                return newVariant("s", object.kind == Object::Kind::Element && element ? core::Utf8::toValid(element->hint).c_str() : "");
            }

            return newVariant("s", "");
        }

        if (std::strcmp(interface, kAction) == 0) {
            const std::optional<AccessibilityElement> element = findElement(object.id);
            return newVariant("i", element ? static_cast<int>(getActions(*element).size()) : 0);
        }

        if (std::strcmp(interface, kValue) == 0) {
            // The engine knows the number of a value and not its range, so the range is the value itself and the text says the rest.
            const std::optional<AccessibilityElement> element = findElement(object.id);
            const std::string text = element ? core::Utf8::toValid(element->value) : std::string();
            if (name == "Text") {
                return newVariant("s", text.c_str());
            }

            return newVariant("d", name == "MinimumIncrement" ? 0.0 : readNumber(text));
        }

        if (std::strcmp(interface, kText) == 0) {
            const std::optional<AccessibilityElement> element = findElement(object.id);
            if (!element) {
                return newVariant("i", 0);
            }

            const LinuxTextOffsets content(*element);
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
    });
    // clang-format on
}

// The registry numbers the app, and a screen reader that sets the value of a slider moves it a step toward the new value.
int LinuxAccessibility::writeProperty(void*, const char*, const char* path, const char* interface, const char* property, void* value, void**, void*) {
    // clang-format off
    return BoundaryGuard::run(__func__, 0, [&]() -> int {
        const Object object = findObject(path);

        if (std::strcmp(interface, kApplication) == 0 && std::strcmp(property, "Id") == 0) {
            unpack(value, "i", &applicationId);
            return 1;
        }

        const std::optional<AccessibilityElement> element = findElement(object.id);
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
    });
    // clang-format on
}

// The places of AT-SPI count the code points of the text, which the element turns into its characters.
void LinuxAccessibility::answerText(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    const AccessibilityElement element = findElement(object.id).value();
    const LinuxTextOffsets content(element);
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
        const LinuxTextOffsets::Range selection = content.getSelection();
        returnValue(invocation, newVariant("(i)", selection.start != selection.end ? 1 : 0));
    } else if (name == "GetSelection") {
        int index = 0;
        unpack(parameters, "(i)", &index);
        const LinuxTextOffsets::Range selection = content.getSelection();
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
        returnValue(invocation, newVariant("(b)", 0));
    } else {
        returnError(invocation, "org.freedesktop.DBus.Error.UnknownMethod", "The element has no such method.");
    }
}

// The text of the unit that holds a place, or of the unit before or after it, with its range.
void LinuxAccessibility::answerTextUnit(const LinuxTextOffsets& content, std::string_view method, void* parameters, void* invocation) {
    int place = 0;
    std::uint32_t kind = 0;
    unpack(parameters, "(iu)", &place, &kind);
    const std::optional<LinuxTextOffsets::Unit> unit = method == "GetStringAtOffset" ? LinuxTextOffsets::fromGranularity(kind) : LinuxTextOffsets::fromBoundary(kind);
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

    const LinuxTextOffsets::Range range = content.getRange(*unit, place, shift);
    returnValue(invocation, newVariant("(sii)", content.getText(range).c_str(), range.start, range.end));
}

// The text of an element has one selection, which is its caret when it selects nothing, and an element that takes a selection takes the one that a reader sets.
void LinuxAccessibility::answerSelection(const Object& object, const AccessibilityElement& element, std::string_view method, void* parameters, void* invocation) {
    const LinuxTextOffsets content(element);
    const LinuxTextOffsets::Range selection = content.getSelection();
    const bool selected = selection.start != selection.end;
    LinuxTextOffsets::Range wanted = selection;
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
void LinuxAccessibility::answerEditableText(const Object& object, const char* method, void* parameters, void* invocation) {
    const std::string_view name = method;
    const AccessibilityElement element = findElement(object.id).value();
    const LinuxTextOffsets content(element);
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

void LinuxAccessibility::perform(const Object& object, AccessibilityElement::Action action) {
    if (object.kind == Object::Kind::Element) {
        SystemStateService::reportAccessibilityAction({.element = object.id, .action = action});
    }
}

void LinuxAccessibility::performText(const Object& object, AccessibilityElement::Action action, std::uint32_t first, std::uint32_t last, std::string replacement) {
    SystemStateService::reportAccessibilityAction({.element = object.id, .action = action, .selectionStart = first, .selectionEnd = last, .text = std::move(replacement)});
}

void* LinuxAccessibility::newRectangle(const math::Rect& area) {
    return newVariant("(iiii)", static_cast<int>(std::lround(area.x)), static_cast<int>(std::lround(area.y)), static_cast<int>(std::lround(area.width)), static_cast<int>(std::lround(area.height)));
}

void* LinuxAccessibility::newEmptyList(const char* type) {
    void* builder = newBuilder(type);
    void* list = endBuilder(builder);
    unrefBuilder(builder);
    return list;
}

LinuxAccessibility::Object LinuxAccessibility::findObject(const char* path) {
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

    std::uint64_t id = 0;
    const std::string_view digits = text.substr(prefix.size() + 1);
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), id);
    if (error != std::errc{} || end != digits.data() + digits.size() || !findElement(id)) {
        return {};
    }

    return {.kind = Object::Kind::Element, .id = id};
}

// The element as the update gave it, with its bounds in the content of its parent.
std::optional<AccessibilityElement> LinuxAccessibility::findElement(std::uint64_t id) {
    if (elements == nullptr) {
        return std::nullopt;
    }

    std::optional<AccessibilityElements::Entry> entry = elements->find(id);
    if (!entry) {
        return std::nullopt;
    }

    return std::move(entry->element);
}

// The part of an element that shows, in framebuffer pixels.
std::optional<math::Rect> LinuxAccessibility::getScreenBounds(std::uint64_t id) {
    return elements != nullptr ? elements->getScreenBounds(id) : std::nullopt;
}

std::string LinuxAccessibility::getPath(const Object& object) {
    switch (object.kind) {
    case Object::Kind::Root:
        return kRootPath;
    case Object::Kind::Window:
        return kWindowPath;
    case Object::Kind::Element:
        return std::string(kPrefix) + "/" + std::to_string(object.id);
    case Object::Kind::None:
        break;
    }

    return kNullPath;
}

void* LinuxAccessibility::newReference(const Object& object) {
    return newVariant("(so)", object.kind == Object::Kind::None ? "" : uniqueName.c_str(), getPath(object).c_str());
}

LinuxAccessibility::Object LinuxAccessibility::getParent(const Object& object) {
    if (object.kind == Object::Kind::Window) {
        return {.kind = Object::Kind::Root};
    }

    const std::optional<AccessibilityElement> element = object.kind == Object::Kind::Element ? findElement(object.id) : std::nullopt;
    if (!element) {
        return {};
    }

    if (element->parent == 0 || !findElement(element->parent)) {
        return {.kind = Object::Kind::Window};
    }

    return {.kind = Object::Kind::Element, .id = element->parent};
}

std::vector<std::uint64_t> LinuxAccessibility::getChildren(const Object& object) {
    if (elements == nullptr || (object.kind != Object::Kind::Window && object.kind != Object::Kind::Element)) {
        return {};
    }

    return elements->getChildren(object.kind == Object::Kind::Window ? 0 : object.id);
}

std::vector<const char*> LinuxAccessibility::getInterfaces(const Object& object) {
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
    const AccessibilityElement element = findElement(object.id).value();
    if (!getActions(element).empty()) {
        interfaces.push_back(kAction);
    }

    if (hasValue(element)) {
        interfaces.push_back(kValue);
    }

    if (LinuxTextOffsets::hasText(element)) {
        interfaces.push_back(kText);
    }

    if (element.can(AccessibilityElement::ReplaceText)) {
        interfaces.push_back(kEditableText);
    }

    return interfaces;
}

std::string LinuxAccessibility::getName(const Object& object) {
    if (object.kind == Object::Kind::Root || object.kind == Object::Kind::Window) {
        return core::Utf8::toValid(X11Desktop::getTitle());
    }

    const std::optional<AccessibilityElement> element = findElement(object.id);
    return element ? core::Utf8::toValid(element->label) : std::string();
}

std::string LinuxAccessibility::getDescription(const Object& object) {
    const std::optional<AccessibilityElement> element = object.kind == Object::Kind::Element ? findElement(object.id) : std::nullopt;
    return element ? getDescription(*element) : std::string();
}

// The value of an element that serves neither a value nor a text interface, such as the choice of a combo box, comes before its hint.
std::string LinuxAccessibility::getDescription(const AccessibilityElement& element) {
    if (hasValue(element) || LinuxTextOffsets::hasText(element) || element.value.empty()) {
        return core::Utf8::toValid(element.hint);
    }

    return core::Utf8::toValid(element.hint.empty() ? element.value : element.value + ". " + element.hint);
}

std::uint32_t LinuxAccessibility::getRole(const Object& object) {
    if (object.kind == Object::Kind::Root) {
        return kRoleApplication;
    }

    const std::optional<AccessibilityElement> element = object.kind == Object::Kind::Element ? findElement(object.id) : std::nullopt;
    return element ? kRoles[static_cast<std::size_t>(element->role)] : kRoleFrame;
}

std::string_view LinuxAccessibility::getRoleName(const Object& object) {
    if (object.kind == Object::Kind::Root) {
        return "application";
    }

    const std::optional<AccessibilityElement> element = object.kind == Object::Kind::Element ? findElement(object.id) : std::nullopt;
    return element ? RoleNames::name(element->role) : "frame";
}

std::array<std::uint32_t, 2> LinuxAccessibility::getStates(const Object& object) {
    if (object.kind == Object::Kind::Element) {
        const std::optional<AccessibilityElement> element = findElement(object.id);
        return element ? getStates(*element, object.id == focusedElement) : std::array<std::uint32_t, 2>{};
    }

    std::array<std::uint32_t, 2> states{};
    if (object.kind == Object::Kind::Window) {
        for (const std::uint32_t state : {kStateEnabled, kStateSensitive, kStateShowing, kStateVisible}) {
            states[state / 32] |= 1U << (state % 32);
        }

        if (active) {
            states[kStateActive / 32] |= 1U << (kStateActive % 32);
        }
    }

    return states;
}

std::array<std::uint32_t, 2> LinuxAccessibility::getStates(const AccessibilityElement& element, bool focused) {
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
    set(kStateSelectableText, LinuxTextOffsets::hasText(element) && element.can(AccessibilityElement::SetSelection));
    return states;
}

// The part of an element that shows is in framebuffer pixels, which the scale of the window turns into its pixels. The screen takes the corner of the window on it, and a parent is the element around, or the window for the elements at the top.
math::Rect LinuxAccessibility::getBounds(const Object& object, std::uint32_t coordinates) {
    const std::optional<math::Rect> shown = object.kind == Object::Kind::Element ? getScreenBounds(object.id) : std::nullopt;
    const math::Rect framebuffer = shown ? *shown : math::Rect{0.0F, 0.0F, NativeWindow::getFramebufferSize().x, NativeWindow::getFramebufferSize().y};
    const float scale = NativeWindow::getScale();
    math::Rect area{framebuffer.x / scale, framebuffer.y / scale, framebuffer.width / scale, framebuffer.height / scale};
    if (coordinates == 0) {
        const math::Vec2 origin = X11Desktop::getOrigin();
        area.x += origin.x;
        area.y += origin.y;
    } else if (coordinates == 2 && shown) {
        const std::optional<AccessibilityElement> element = findElement(object.id);
        const std::optional<math::Rect> parent = element ? getScreenBounds(element->parent) : std::nullopt;
        if (parent) {
            area.x -= parent->x / scale;
            area.y -= parent->y / scale;
        }
    }

    return area;
}

// The deepest element under a point in the pixels of the window, which the scale of the window turns into framebuffer pixels, where later siblings lie above earlier ones.
LinuxAccessibility::Object LinuxAccessibility::findAt(const Object& object, math::Vec2 point) {
    if (object.kind == Object::Kind::Root) {
        return findAt({.kind = Object::Kind::Window}, point);
    }

    const std::vector<std::uint64_t> found = getChildren(object);
    const math::Vec2 pixel = point * NativeWindow::getScale();
    for (auto child = found.rbegin(); child != found.rend(); ++child) {
        const std::optional<math::Rect> shown = getScreenBounds(*child);
        if (shown && shown->contains(pixel)) {
            return findAt({.kind = Object::Kind::Element, .id = *child}, point);
        }
    }

    return object;
}

std::vector<AccessibilityElement::Action> LinuxAccessibility::getActions(const AccessibilityElement& element) {
    std::vector<AccessibilityElement::Action> actions;
    for (const auto& [action, name] : kActions) {
        if (element.can(action)) {
            actions.push_back(action);
        }
    }

    return actions;
}

bool LinuxAccessibility::hasValue(const AccessibilityElement& element) noexcept {
    return element.role == AccessibilityElement::Role::Slider || element.role == AccessibilityElement::Role::ProgressBar;
}

double LinuxAccessibility::readNumber(std::string_view text) noexcept {
    double number = 0.0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

void LinuxAccessibility::emit(const Object& object, const char* interface, const char* signal, const char* detail, int first, int second, void* data) {
    emitSignal(bus, nullptr, getPath(object).c_str(), interface, signal, newVariant("(siiv@a{sv})", detail, first, second, data, newEmptyList("a{sv}")), nullptr);
}

void LinuxAccessibility::announceChild(const LinuxToldElements::ChildChange& change) {
    const Object parent = change.parent == 0 ? Object{.kind = Object::Kind::Window} : Object{.kind = Object::Kind::Element, .id = change.parent};
    const Object child{.kind = Object::Kind::Element, .id = change.child};
    emit(parent, kObjectEvents, "ChildrenChanged", change.added ? "add" : "remove", static_cast<int>(change.index), 0, newReference(child));
}

// An element tells what changed in its name, description, value, text and states.
void LinuxAccessibility::announceProperties(const AccessibilityElement& before, const AccessibilityElement& after) {
    const Object object{.kind = Object::Kind::Element, .id = after.id};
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

    if (LinuxTextOffsets::hasText(after)) {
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
void LinuxAccessibility::announceText(const Object& object, const AccessibilityElement& before, const AccessibilityElement& after) {
    const LinuxTextOffsets::Change change = LinuxTextOffsets::compare(before, after);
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
void LinuxAccessibility::announceFocus(std::uint64_t focusedBefore) {
    if (focusedElement == focusedBefore) {
        return;
    }

    if (told.contains(focusedBefore)) {
        emit({.kind = Object::Kind::Element, .id = focusedBefore}, kObjectEvents, "StateChanged", "focused", 0, 0, newVariant("i", 0));
    }

    if (told.contains(focusedElement)) {
        const Object object{.kind = Object::Kind::Element, .id = focusedElement};
        emit(object, kObjectEvents, "StateChanged", "focused", 1, 0, newVariant("i", 0));
        emit(object, kFocusEvents, "Focus", "", 0, 0, newVariant("i", 0));
    }
}

} // namespace haylen::platform
