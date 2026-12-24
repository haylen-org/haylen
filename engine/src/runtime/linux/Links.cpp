#include "runtime/linux/Links.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

// The call never starts the app through the bus, so it reaches only an instance that runs.
bool Links::forward(std::string_view identifier, std::string_view url) noexcept {
    void* connection = connect();
    if (connection == nullptr) {
        return false;
    }

    const std::string link(url);
    const std::array<const char*, 1> links{link.c_str()};
    const std::array<void*, 2> arguments{gio.newStrings(links.data(), static_cast<std::ptrdiff_t>(links.size())), describeStart()};
    void* reply = gio.callSync(connection, std::string(identifier).c_str(), getPath(identifier).c_str(), kInterface, "Open", gio.newTuple(arguments.data(), arguments.size()), nullptr, kNoAutoStart, kTimeoutMilliseconds, nullptr, nullptr);
    if (reply == nullptr) {
        return false;
    }

    gio.unref(reply);
    return true;
}

void* Links::describeStart() const {
    const char* token = std::getenv("XDG_ACTIVATION_TOKEN");
    if (token == nullptr) {
        return gio.newParsed("@a{sv} {}");
    }

    return gio.newParsed("{%s: <%s>}", kActivationToken, token);
}

std::string Links::takeActivationToken() {
    return std::exchange(activationToken, {});
}

// The object exists before the name, so a call that comes as soon as the app owns the name finds it. The connection stays open for the process, which keeps the object and the name.
void Links::listen(std::string_view identifier) {
    void* connection = connect();
    if (connection == nullptr) {
        core::Log::info("The app takes no links of later processes, because the session has no bus that GIO reaches.");
        return;
    }

    void* node = gio.parseNode(kIntrospection, nullptr);
    if (gio.registerObject(connection, getPath(identifier).c_str(), gio.findInterface(node, kInterface), &table, this, nullptr, nullptr) == 0) {
        core::Log::warning("The app takes no links of later processes, because the session bus refused the object of the app.");
        return;
    }

    const std::array<void*, 2> arguments{gio.newString(std::string(identifier).c_str()), gio.newUint32(kDoNotQueue)};
    void* reply = gio.callSync(connection, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName", gio.newTuple(arguments.data(), arguments.size()), "(u)", 0, kTimeoutMilliseconds, nullptr, nullptr);
    if (reply == nullptr) {
        core::Log::warning("The app takes no links of later processes, because the session bus did not give it the name \"{}\".", identifier);
        return;
    }

    void* answer = gio.getChild(reply, 0);
    const std::uint32_t owned = gio.getUint32(answer);
    gio.unref(answer);
    gio.unref(reply);

    if (owned != kPrimaryOwner) {
        core::Log::warning("The app takes no links of later processes, because another instance of it owns the name \"{}\" on the session bus.", identifier);
    }
}

// The session bus opens once and stays open for the process.
void* Links::connect() {
    if (bus != nullptr) {
        return bus;
    }

    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !load(library)) {
        return nullptr;
    }

    bus = gio.getBus(kSessionBus, nullptr, nullptr);
    return bus;
}

bool Links::load(void* library) {
    return Glib::find(library, gio.getBus, "g_bus_get_sync") && Glib::find(library, gio.callSync, "g_dbus_connection_call_sync") && Glib::find(library, gio.parseNode, "g_dbus_node_info_new_for_xml") && Glib::find(library, gio.findInterface, "g_dbus_node_info_lookup_interface") && Glib::find(library, gio.registerObject, "g_dbus_connection_register_object") && Glib::find(library, gio.returnValue, "g_dbus_method_invocation_return_value") && Glib::find(library, gio.newStrings, "g_variant_new_strv") && Glib::find(library, gio.newString, "g_variant_new_string") && Glib::find(library, gio.newUint32, "g_variant_new_uint32") && Glib::find(library, gio.newParsed, "g_variant_new_parsed") && Glib::find(library, gio.newTuple, "g_variant_new_tuple") && Glib::find(library, gio.getChild, "g_variant_get_child_value") && Glib::find(library, gio.countChildren, "g_variant_n_children") && Glib::find(library, gio.getString, "g_variant_get_string") && Glib::find(library, gio.getUint32, "g_variant_get_uint32") && Glib::find(library, gio.lookUp, "g_variant_lookup_value") && Glib::find(library, gio.unref, "g_variant_unref");
}

std::string Links::getPath(std::string_view identifier) {
    std::string path = "/" + std::string(identifier);
    std::ranges::replace(path, '.', '/');
    std::ranges::replace(path, '-', '_');
    return path;
}

// The session bus calls the object of the app with the links that it registered with it.
void Links::methodCalled(void*, const char*, const char*, const char*, const char* method, void* parameters, void* invocation, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& links = *static_cast<Links*>(data);
        if (std::string_view(method) == "Open") {
            links.open(parameters);
        }

        links.gio.returnValue(invocation, nullptr);
    });
    // clang-format on
}

// Every link of `Open` reaches the app, while `Activate` and `ActivateAction` bring nothing the app hears.
void Links::open(void* parameters) {
    void* start = gio.getChild(parameters, 1);
    if (void* token = gio.lookUp(start, kActivationToken, "s")) {
        activationToken = gio.getString(token, nullptr);
        gio.unref(token);
    }

    gio.unref(start);
    void* links = gio.getChild(parameters, 0);
    for (std::size_t index = 0, count = gio.countChildren(links); index < count; ++index) {
        void* link = gio.getChild(links, index);
        Process::getCurrent().getSystemState().reportLink(gio.getString(link, nullptr));
        gio.unref(link);
    }

    gio.unref(links);
}

} // namespace haylen::platform::linux
