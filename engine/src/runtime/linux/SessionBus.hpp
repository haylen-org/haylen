#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace haylen::platform::linux {

// The session bus of D-Bus, which the engine reaches with GIO loaded at run time, as the observers of the settings of the desktop read it: the settings portal, which tells the appearance and the accessibility settings, and the status of the accessibility bus, which tells whether a screen reader runs. Each observer holds its own connection, whose signals arrive while the main context of GLib runs, once per frame on the frame thread, until it closes it.
class SessionBus final {
  public:
    using SignalCallback = void (*)(void* connection, const char* sender, const char* path, const char* interface, const char* signal, void* parameters, void* data);

    // A setting that the portal reports as changed, with its value without the variants around it, which the receiver lets go of with `unref`.
    struct SettingChange {
        std::string space;
        std::string key;
        void* value = nullptr;
    };

    // Loads GIO and connects to the session bus, and returns whether both worked.
    [[nodiscard]] bool open();

    // Ends the subscriptions and lets go of the connection.
    void close();

    // Subscribes to the changes of the settings of the portal in one namespace, or in every namespace without one.
    void subscribeSettings(const char* space, SignalCallback callback, void* data);

    // Subscribes to the changes of the properties of an interface of an object, which arrive with the names and values of the properties that changed in the second argument.
    void subscribeProperties(const char* name, const char* path, const char* interface, SignalCallback callback, void* data);

    // Reads a setting of the portal, waiting a second at most, and returns its value without the variants around it, or null when the portal does not know it.
    [[nodiscard]] void* readSetting(std::string_view space, std::string_view key);

    // Reads a property of an interface of an object, waiting a second at most, and returns its value, or null.
    [[nodiscard]] void* readProperty(const char* name, const char* path, const char* interface, const char* property);

    // The setting of a signal of the portal.
    [[nodiscard]] SettingChange readSettingChange(void* parameters);

    // The values of the properties that a signal of a change of properties carries, by name, which the receiver lets go of with `unref`.
    [[nodiscard]] std::vector<std::pair<std::string, void*>> readChangedProperties(void* parameters);

    [[nodiscard]] bool isOfType(void* variant, const char* type);
    [[nodiscard]] std::uint32_t getUint32(void* variant);
    [[nodiscard]] double getDouble(void* variant);
    [[nodiscard]] bool getBoolean(void* variant);
    void unref(void* variant);

  private:
    static constexpr int kSessionBus = 2;
    static constexpr int kTimeoutMilliseconds = 1000;
    static constexpr const char* kPortal = "org.freedesktop.portal.Desktop";
    static constexpr const char* kPortalPath = "/org/freedesktop/portal/desktop";
    static constexpr const char* kSettings = "org.freedesktop.portal.Settings";
    static constexpr const char* kProperties = "org.freedesktop.DBus.Properties";

    struct Functions {
        void* (*busGetSync)(int type, void* cancellable, void** error) = nullptr;
        void* (*callSync)(void* connection, const char* name, const char* path, const char* interface, const char* method, void* parameters, const char* replyType, int flags, int timeout, void* cancellable, void** error) = nullptr;
        unsigned int (*subscribe)(void* connection, const char* sender, const char* interface, const char* member, const char* path, const char* argument, int flags, SignalCallback callback, void* data, void (*release)(void*)) = nullptr;
        void (*unsubscribe)(void* connection, unsigned int subscription) = nullptr;
        void (*unrefObject)(void* object) = nullptr;
        void* (*newString)(const char* text) = nullptr;
        void* (*newTuple)(void* const* children, std::size_t count) = nullptr;
        void* (*getChild)(void* variant, std::size_t index) = nullptr;
        std::size_t (*countChildren)(void* variant) = nullptr;
        int (*isOfType)(void* variant, const char* type) = nullptr;
        void* (*getVariant)(void* variant) = nullptr;
        std::uint32_t (*getUint32)(void* variant) = nullptr;
        double (*getDouble)(void* variant) = nullptr;
        int (*getBoolean)(void* variant) = nullptr;
        const char* (*getString)(void* variant, std::size_t* length) = nullptr;
        void (*unref)(void* variant) = nullptr;
    };

    [[nodiscard]] bool load(void* library);
    [[nodiscard]] void* call(const char* name, const char* path, const char* interface, const char* method, const std::array<void*, 2>& arguments);
    [[nodiscard]] void* unwrap(void* variant);

    Functions functions;
    void* connection = nullptr;
    std::vector<unsigned int> subscriptions;
};

} // namespace haylen::platform::linux
