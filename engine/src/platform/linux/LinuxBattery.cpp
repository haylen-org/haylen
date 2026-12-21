#include "platform/linux/LinuxBattery.hpp"

#include <array>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/linux/LinuxBatteryReader.hpp"
#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

// The proxy loads the properties of the device as it starts, so the first report already holds them.
void LinuxBattery::observe() {
    void* library = Process::getCurrent().getCapabilities().get<LinuxGlib>().open();
    if (library == nullptr || !load(library) || !signal.load(library)) {
        return;
    }

    void* proxy = functions.newProxy(kSystemBus, kNoFlags, nullptr, kService, kDevicePath, kDeviceInterface, nullptr, nullptr);
    if (proxy == nullptr) {
        return;
    }

    signal.connect(proxy, LinuxSignal::Reference::Owned, "g-properties-changed", reinterpret_cast<LinuxSignal::Callback>(&propertiesChanged), this);
    report(proxy);
}

void LinuxBattery::stop() {
    signal.disconnect();
}

bool LinuxBattery::load(void* library) {
    return LinuxGlib::find(library, functions.newProxy, "g_dbus_proxy_new_for_bus_sync") && LinuxGlib::find(library, functions.getCachedProperty, "g_dbus_proxy_get_cached_property") && LinuxGlib::find(library, functions.isOfType, "g_variant_is_of_type") && LinuxGlib::find(library, functions.getBoolean, "g_variant_get_boolean") && LinuxGlib::find(library, functions.getUint32, "g_variant_get_uint32") && LinuxGlib::find(library, functions.getDouble, "g_variant_get_double") && LinuxGlib::find(library, functions.unref, "g_variant_unref");
}

// A system without UPower gives the proxy no properties, and the battery then stays unknown.
void LinuxBattery::report(void* proxy) {
    const std::array<void*, 4> properties{functions.getCachedProperty(proxy, "IsPresent"), functions.getCachedProperty(proxy, "Type"), functions.getCachedProperty(proxy, "State"), functions.getCachedProperty(proxy, "Percentage")};
    const auto [present, type, state, percentage] = properties;
    const bool described = present != nullptr && type != nullptr && state != nullptr && percentage != nullptr && functions.isOfType(present, "b") != 0 && functions.isOfType(type, "u") != 0 && functions.isOfType(state, "u") != 0 && functions.isOfType(percentage, "d") != 0;
    if (described) {
        const LinuxBatteryReader::Device device{.present = functions.getBoolean(present) != 0, .type = functions.getUint32(type), .state = functions.getUint32(state), .percentage = functions.getDouble(percentage)};
        Process::getCurrent().getSystemState().reportBattery(LinuxBatteryReader::read(device));
    }

    for (void* property : properties) {
        if (property != nullptr) {
            functions.unref(property);
        }
    }
}

void LinuxBattery::propertiesChanged(void* proxy, void*, void*, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<LinuxBattery*>(data)->report(proxy); });
}

} // namespace haylen::platform
