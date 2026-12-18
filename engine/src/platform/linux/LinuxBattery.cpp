#include "platform/linux/LinuxBattery.hpp"

#include <array>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/linux/LinuxGlib.hpp"
#include "platform/linux/LinuxSystemReader.hpp"

namespace haylen::platform {

void* (*LinuxBattery::newProxy)(int, int, void*, const char*, const char*, const char*, void*, void**) = nullptr;
void* (*LinuxBattery::getCachedProperty)(void*, const char*) = nullptr;
unsigned long (*LinuxBattery::connect)(void*, const char*, Callback, void*, void (*)(void*, void*), int) = nullptr;
int (*LinuxBattery::isOfType)(void*, const char*) = nullptr;
int (*LinuxBattery::getBoolean)(void*) = nullptr;
std::uint32_t (*LinuxBattery::getUint32)(void*) = nullptr;
double (*LinuxBattery::getDouble)(void*) = nullptr;
void (*LinuxBattery::unref)(void*) = nullptr;

// The proxy loads the properties of the device as it starts, so the first report already holds them.
void LinuxBattery::observe() {
    void* library = LinuxGlib::open();
    if (library == nullptr || !load(library)) {
        return;
    }

    void* proxy = newProxy(kSystemBus, kNoFlags, nullptr, kService, kDevicePath, kDeviceInterface, nullptr, nullptr);
    if (proxy == nullptr) {
        return;
    }

    connect(proxy, "g-properties-changed", reinterpret_cast<Callback>(&propertiesChanged), nullptr, nullptr, kNoFlags);
    report(proxy);
}

bool LinuxBattery::load(void* library) {
    return LinuxGlib::find(library, newProxy, "g_dbus_proxy_new_for_bus_sync") && LinuxGlib::find(library, getCachedProperty, "g_dbus_proxy_get_cached_property") && LinuxGlib::find(library, connect, "g_signal_connect_data") && LinuxGlib::find(library, isOfType, "g_variant_is_of_type") && LinuxGlib::find(library, getBoolean, "g_variant_get_boolean") && LinuxGlib::find(library, getUint32, "g_variant_get_uint32") && LinuxGlib::find(library, getDouble, "g_variant_get_double") && LinuxGlib::find(library, unref, "g_variant_unref");
}

// A system without UPower gives the proxy no properties, and the battery then stays unknown.
void LinuxBattery::report(void* proxy) {
    const std::array<void*, 4> properties{getCachedProperty(proxy, "IsPresent"), getCachedProperty(proxy, "Type"), getCachedProperty(proxy, "State"), getCachedProperty(proxy, "Percentage")};
    const auto [present, type, state, percentage] = properties;
    const bool described = present != nullptr && type != nullptr && state != nullptr && percentage != nullptr && isOfType(present, "b") != 0 && isOfType(type, "u") != 0 && isOfType(state, "u") != 0 && isOfType(percentage, "d") != 0;
    if (described) {
        const LinuxSystemReader::Device device{.present = getBoolean(present) != 0, .type = getUint32(type), .state = getUint32(state), .percentage = getDouble(percentage)};
        Process::getCurrent().getSystemState().reportBattery(LinuxSystemReader::readBattery(device));
    }

    for (void* property : properties) {
        if (property != nullptr) {
            unref(property);
        }
    }
}

void LinuxBattery::propertiesChanged(void* proxy, void*, void*, void*) {
    BoundaryGuard::run(__func__, [&] { report(proxy); });
}

} // namespace haylen::platform
