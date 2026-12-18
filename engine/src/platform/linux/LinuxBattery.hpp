#pragma once

#include <cstdint>

namespace haylen::platform {

// Follows the battery of the device through the display device of UPower, which sums up the batteries of the system, with a D-Bus proxy of GIO, which the engine loads at run time. The proxy hears every change of the properties of the device, which arrives while the main context of GLib runs, once per frame on the frame thread. Without GIO, a system bus or UPower the battery stays unknown.
class LinuxBattery final {
  public:
    // Reports the battery now and connects to its changes. The proxy stays for the process, which keeps its signal.
    static void observe();

  private:
    static constexpr int kSystemBus = 1;
    static constexpr int kNoFlags = 0;
    static constexpr const char* kService = "org.freedesktop.UPower";
    static constexpr const char* kDevicePath = "/org/freedesktop/UPower/devices/DisplayDevice";
    static constexpr const char* kDeviceInterface = "org.freedesktop.UPower.Device";

    using Callback = void (*)();

    static void* (*newProxy)(int bus, int flags, void* info, const char* name, const char* path, const char* interface, void* cancellable, void** error);
    static void* (*getCachedProperty)(void* proxy, const char* name);
    static unsigned long (*connect)(void* instance, const char* signal, Callback handler, void* data, void (*destroy)(void*, void*), int flags);
    static int (*isOfType)(void* variant, const char* type);
    static int (*getBoolean)(void* variant);
    static std::uint32_t (*getUint32)(void* variant);
    static double (*getDouble)(void* variant);
    static void (*unref)(void* variant);

    [[nodiscard]] static bool load(void* library);
    static void report(void* proxy);
    static void propertiesChanged(void* proxy, void* changed, void* invalidated, void* data);
};

} // namespace haylen::platform
