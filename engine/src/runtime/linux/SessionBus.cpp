#include "runtime/linux/SessionBus.hpp"

#include <string>
#include <utility>

#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

bool SessionBus::open() {
    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !load(library)) {
        return false;
    }

    connection = functions.busGetSync(kSessionBus, nullptr, nullptr);
    return connection != nullptr;
}

void SessionBus::close() {
    void* connected = std::exchange(connection, nullptr);
    if (connected == nullptr) {
        return;
    }

    for (const unsigned int subscription : subscriptions) {
        functions.unsubscribe(connected, subscription);
    }

    subscriptions.clear();
    functions.unrefObject(connected);
}

void SessionBus::subscribeSettings(const char* space, SignalCallback callback, void* data) {
    subscriptions.push_back(functions.subscribe(connection, kPortal, kSettings, "SettingChanged", kPortalPath, space, 0, callback, data, nullptr));
}

void SessionBus::subscribeProperties(const char* name, const char* path, const char* interface, SignalCallback callback, void* data) {
    subscriptions.push_back(functions.subscribe(connection, name, kProperties, "PropertiesChanged", path, interface, 0, callback, data, nullptr));
}

void* SessionBus::readSetting(std::string_view space, std::string_view key) {
    void* reply = call(kPortal, kPortalPath, kSettings, "Read", {functions.newString(std::string(space).c_str()), functions.newString(std::string(key).c_str())});
    if (reply == nullptr) {
        return nullptr;
    }

    void* boxed = functions.getChild(reply, 0);
    void* value = unwrap(boxed);
    functions.unref(boxed);
    functions.unref(reply);
    return value;
}

void* SessionBus::readProperty(const char* name, const char* path, const char* interface, const char* property) {
    void* reply = call(name, path, kProperties, "Get", {functions.newString(interface), functions.newString(property)});
    if (reply == nullptr) {
        return nullptr;
    }

    void* boxed = functions.getChild(reply, 0);
    void* value = unwrap(boxed);
    functions.unref(boxed);
    functions.unref(reply);
    return value;
}

// The portal signals every setting with its namespace, its key and its new value.
SessionBus::SettingChange SessionBus::readSettingChange(void* parameters) {
    void* space = functions.getChild(parameters, 0);
    void* key = functions.getChild(parameters, 1);
    void* boxed = functions.getChild(parameters, 2);
    SettingChange change{.space = functions.getString(space, nullptr), .key = functions.getString(key, nullptr), .value = unwrap(boxed)};
    functions.unref(boxed);
    functions.unref(key);
    functions.unref(space);
    return change;
}

std::vector<std::pair<std::string, void*>> SessionBus::readChangedProperties(void* parameters) {
    std::vector<std::pair<std::string, void*>> properties;
    void* entries = functions.getChild(parameters, 1);
    for (std::size_t index = 0, count = functions.countChildren(entries); index < count; ++index) {
        void* entry = functions.getChild(entries, index);
        void* name = functions.getChild(entry, 0);
        void* boxed = functions.getChild(entry, 1);
        properties.emplace_back(functions.getString(name, nullptr), unwrap(boxed));
        functions.unref(boxed);
        functions.unref(name);
        functions.unref(entry);
    }

    functions.unref(entries);
    return properties;
}

bool SessionBus::isOfType(void* variant, const char* type) {
    return functions.isOfType(variant, type) != 0;
}

std::uint32_t SessionBus::getUint32(void* variant) {
    return functions.getUint32(variant);
}

double SessionBus::getDouble(void* variant) {
    return functions.getDouble(variant);
}

bool SessionBus::getBoolean(void* variant) {
    return functions.getBoolean(variant) != 0;
}

void SessionBus::unref(void* variant) {
    functions.unref(variant);
}

bool SessionBus::load(void* library) {
    return Glib::find(library, functions.busGetSync, "g_bus_get_sync") && Glib::find(library, functions.callSync, "g_dbus_connection_call_sync") && Glib::find(library, functions.subscribe, "g_dbus_connection_signal_subscribe") && Glib::find(library, functions.unsubscribe, "g_dbus_connection_signal_unsubscribe") && Glib::find(library, functions.unrefObject, "g_object_unref") && Glib::find(library, functions.newString, "g_variant_new_string") && Glib::find(library, functions.newTuple, "g_variant_new_tuple") && Glib::find(library, functions.getChild, "g_variant_get_child_value") && Glib::find(library, functions.countChildren, "g_variant_n_children") && Glib::find(library, functions.isOfType, "g_variant_is_of_type") && Glib::find(library, functions.getVariant, "g_variant_get_variant") && Glib::find(library, functions.getUint32, "g_variant_get_uint32") && Glib::find(library, functions.getDouble, "g_variant_get_double") && Glib::find(library, functions.getBoolean, "g_variant_get_boolean") && Glib::find(library, functions.getString, "g_variant_get_string") && Glib::find(library, functions.unref, "g_variant_unref");
}

// The tuple takes the arguments, which are floating, and the call takes the tuple.
void* SessionBus::call(const char* name, const char* path, const char* interface, const char* method, const std::array<void*, 2>& arguments) {
    void* parameters = functions.newTuple(arguments.data(), arguments.size());
    return functions.callSync(connection, name, path, interface, method, parameters, "(v)", 0, kTimeoutMilliseconds, nullptr, nullptr);
}

// Takes the variant that holds a value and returns a new reference to the value, which the first version of the portal wraps in one more variant.
void* SessionBus::unwrap(void* variant) {
    void* value = functions.getVariant(variant);
    while (isOfType(value, "v")) {
        void* inner = functions.getVariant(value);
        functions.unref(value);
        value = inner;
    }

    return value;
}

} // namespace haylen::platform::linux
