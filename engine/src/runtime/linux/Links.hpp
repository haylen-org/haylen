#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/platform/LinksProvider.hpp"

namespace haylen::platform::linux {

// Hands the links that the desktop opens to the instance of the app that runs, through the interface `org.freedesktop.Application` on the session bus, which GIO reaches when the engine loads it at run time. Desktops start the executable of the desktop entry for every link of a scheme that its `MimeType` names, with the link after `--link`, so the new process calls `Open` on the bus name of the app, which is its identifier, and the instance that owns the name reports the link to the system state of the process while the main context of GLib runs. The new process also hands over the activation token that the desktop started it with, which lets the instance that runs come forward in a Wayland session. Without GIO or a session bus every process keeps its own link.
class Links final : public LinksProvider {
  public:
    [[nodiscard]] bool forward(std::string_view identifier, std::string_view url) noexcept override;
    void listen(std::string_view identifier) override;

    // Takes the activation token that came with the last links, or an empty text without one, since a compositor honors a token only once.
    [[nodiscard]] std::string takeActivationToken();

  private:
    static constexpr int kSessionBus = 2;
    static constexpr int kNoAutoStart = 1;
    static constexpr int kTimeoutMilliseconds = 2000;
    static constexpr std::uint32_t kDoNotQueue = 4;
    static constexpr std::uint32_t kPrimaryOwner = 1;
    static constexpr const char* kActivationToken = "activation-token";
    static constexpr const char* kInterface = "org.freedesktop.Application";
    static constexpr const char* kIntrospection = "<node><interface name='org.freedesktop.Application'><method name='Activate'><arg type='a{sv}' direction='in'/></method><method name='Open'><arg type='as' direction='in'/><arg type='a{sv}' direction='in'/></method><method name='ActivateAction'><arg type='s' direction='in'/><arg type='av' direction='in'/><arg type='a{sv}' direction='in'/></method></interface></node>";

    using MethodCall = void (*)(void* connection, const char* sender, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void* data);

    // The table of `GDBusInterfaceVTable`, whose padding GIO keeps for later entries.
    struct VTable {
        MethodCall methodCall = nullptr;
        void* getProperty = nullptr;
        void* setProperty = nullptr;
        std::array<void*, 8> padding{};
    };

    // The functions of GIO that the links call, which the first connection loads.
    struct Gio {
        void* (*getBus)(int type, void* cancellable, void** error) = nullptr;
        void* (*callSync)(void* connection, const char* name, const char* path, const char* interface, const char* method, void* parameters, const char* replyType, int flags, int timeout, void* cancellable, void** error) = nullptr;
        void* (*parseNode)(const char* xml, void** error) = nullptr;
        void* (*findInterface)(void* node, const char* name) = nullptr;
        unsigned int (*registerObject)(void* connection, const char* path, void* interface, const VTable* table, void* data, void (*release)(void*), void** error) = nullptr;
        void (*returnValue)(void* invocation, void* value) = nullptr;
        void* (*newStrings)(const char* const* strings, std::ptrdiff_t length) = nullptr;
        void* (*newString)(const char* text) = nullptr;
        void* (*newUint32)(std::uint32_t value) = nullptr;
        void* (*newParsed)(const char* text, ...) = nullptr;
        void* (*newTuple)(void* const* children, std::size_t count) = nullptr;
        void* (*getChild)(void* variant, std::size_t index) = nullptr;
        std::size_t (*countChildren)(void* variant) = nullptr;
        const char* (*getString)(void* variant, std::size_t* length) = nullptr;
        std::uint32_t (*getUint32)(void* variant) = nullptr;
        void* (*lookUp)(void* dictionary, const char* key, const char* type) = nullptr;
        void (*unref)(void* variant) = nullptr;
    };

    // Loads GIO and returns the session bus, or null without GIO or a session bus.
    [[nodiscard]] void* connect();
    [[nodiscard]] bool load(void* library);

    // The object path of the app, its identifier with slashes for the dots and underscores for the dashes.
    [[nodiscard]] static std::string getPath(std::string_view identifier);
    static void methodCalled(void* connection, const char* sender, const char* path, const char* interface, const char* method, void* parameters, void* invocation, void* data);
    void open(void* parameters);

    // What the desktop told the process about its start, for the instance that takes its link.
    [[nodiscard]] void* describeStart() const;

    Gio gio;
    VTable table{.methodCall = &Links::methodCalled};

    // The session bus, which opens once and stays open for the process, as the links that the services hold do.
    void* bus = nullptr;
    std::string activationToken;
};

} // namespace haylen::platform::linux
