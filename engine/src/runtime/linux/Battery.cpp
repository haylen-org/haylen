#include "runtime/linux/Battery.hpp"

#include <array>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/BatteryReader.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

// The proxy loads the properties of the device as it starts, so the first report already holds them.
void Battery::observe() {
    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !load(library) || !signal.load(library)) {
        return;
    }

    void* proxy = functions.newProxy(kSystemBus, kNoFlags, nullptr, kService, kDevicePath, kDeviceInterface, nullptr, nullptr);
    if (proxy == nullptr) {
        return;
    }

    signal.connect(proxy, Signal::Reference::Owned, "g-properties-changed", reinterpret_cast<Signal::Callback>(&propertiesChanged), this);
    report(proxy);
}

void Battery::stop() {
    signal.disconnect();
}

bool Battery::load(void* library) {
    return Glib::find(library, functions.newProxy, "g_dbus_proxy_new_for_bus_sync") && Glib::find(library, functions.getCachedProperty, "g_dbus_proxy_get_cached_property") && Glib::find(library, functions.isOfType, "g_variant_is_of_type") && Glib::find(library, functions.getBoolean, "g_variant_get_boolean") && Glib::find(library, functions.getUint32, "g_variant_get_uint32") && Glib::find(library, functions.getDouble, "g_variant_get_double") && Glib::find(library, functions.unref, "g_variant_unref");
}

// A system without UPower gives the proxy no properties, and the battery then stays unknown.
void Battery::report(void* proxy) {
    const std::array<void*, 4> properties{functions.getCachedProperty(proxy, "IsPresent"), functions.getCachedProperty(proxy, "Type"), functions.getCachedProperty(proxy, "State"), functions.getCachedProperty(proxy, "Percentage")};
    const auto [present, type, state, percentage] = properties;
    const bool described = present != nullptr && type != nullptr && state != nullptr && percentage != nullptr && functions.isOfType(present, "b") != 0 && functions.isOfType(type, "u") != 0 && functions.isOfType(state, "u") != 0 && functions.isOfType(percentage, "d") != 0;
    if (described) {
        const BatteryReader::Device device{.present = functions.getBoolean(present) != 0, .type = functions.getUint32(type), .state = functions.getUint32(state), .percentage = functions.getDouble(percentage)};
        Process::getCurrent().getSystemState().reportBattery(BatteryReader::read(device));
    }

    for (void* property : properties) {
        if (property != nullptr) {
            functions.unref(property);
        }
    }
}

void Battery::propertiesChanged(void* proxy, void*, void*, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<Battery*>(data)->report(proxy); });
}

} // namespace haylen::platform::linux
