#include "platform/linux/LinuxLinks.hpp"

#include <algorithm>

#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

// The call never starts the app through the bus, so it reaches only an instance that runs.
bool LinuxLinks::forward(std::string_view identifier, std::string_view url) noexcept {
    void* connection = connect();
    if (connection == nullptr) {
        return false;
    }

    const std::string link(url);
    const std::array<const char*, 1> links{link.c_str()};
    const std::array<void*, 2> arguments{gio.newStrings(links.data(), static_cast<std::ptrdiff_t>(links.size())), gio.newParsed("@a{sv} {}")};
    void* reply = gio.callSync(connection, std::string(identifier).c_str(), getPath(identifier).c_str(), kInterface, "Open", gio.newTuple(arguments.data(), arguments.size()), nullptr, kNoAutoStart, kTimeoutMilliseconds, nullptr, nullptr);
    if (reply == nullptr) {
        return false;
    }

    gio.unref(reply);
    return true;
}

// The object exists before the name, so a call that comes as soon as the app owns the name finds it. The connection stays open for the process, which keeps the object and the name.
void LinuxLinks::listen(std::string_view identifier) {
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
void* LinuxLinks::connect() {
    if (bus != nullptr) {
        return bus;
    }

    void* library = Process::getCurrent().getCapabilities().get<LinuxGlib>().open();
    if (library == nullptr || !load(library)) {
        return nullptr;
    }

    bus = gio.getBus(kSessionBus, nullptr, nullptr);
    return bus;
}

bool LinuxLinks::load(void* library) {
    return LinuxGlib::find(library, gio.getBus, "g_bus_get_sync") && LinuxGlib::find(library, gio.callSync, "g_dbus_connection_call_sync") && LinuxGlib::find(library, gio.parseNode, "g_dbus_node_info_new_for_xml") && LinuxGlib::find(library, gio.findInterface, "g_dbus_node_info_lookup_interface") && LinuxGlib::find(library, gio.registerObject, "g_dbus_connection_register_object") && LinuxGlib::find(library, gio.returnValue, "g_dbus_method_invocation_return_value") && LinuxGlib::find(library, gio.newStrings, "g_variant_new_strv") && LinuxGlib::find(library, gio.newString, "g_variant_new_string") && LinuxGlib::find(library, gio.newUint32, "g_variant_new_uint32") && LinuxGlib::find(library, gio.newParsed, "g_variant_new_parsed") && LinuxGlib::find(library, gio.newTuple, "g_variant_new_tuple") && LinuxGlib::find(library, gio.getChild, "g_variant_get_child_value") && LinuxGlib::find(library, gio.countChildren, "g_variant_n_children") && LinuxGlib::find(library, gio.getString, "g_variant_get_string") && LinuxGlib::find(library, gio.getUint32, "g_variant_get_uint32") && LinuxGlib::find(library, gio.unref, "g_variant_unref");
}

std::string LinuxLinks::getPath(std::string_view identifier) {
    std::string path = "/" + std::string(identifier);
    std::ranges::replace(path, '.', '/');
    std::ranges::replace(path, '-', '_');
    return path;
}

// The session bus calls the object of the app with the links that it registered with it.
void LinuxLinks::methodCalled(void*, const char*, const char*, const char*, const char* method, void* parameters, void* invocation, void* data) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const auto& links = *static_cast<const LinuxLinks*>(data);
        if (std::string_view(method) == "Open") {
            links.open(parameters);
        }

        links.gio.returnValue(invocation, nullptr);
    });
    // clang-format on
}

// Every link of `Open` reaches the app, while `Activate` and `ActivateAction` bring nothing the app hears.
void LinuxLinks::open(void* parameters) const {
    void* links = gio.getChild(parameters, 0);
    for (std::size_t index = 0, count = gio.countChildren(links); index < count; ++index) {
        void* link = gio.getChild(links, index);
        Process::getCurrent().getSystemState().reportLink(gio.getString(link, nullptr));
        gio.unref(link);
    }

    gio.unref(links);
}

} // namespace haylen::platform
