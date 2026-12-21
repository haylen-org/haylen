#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "haylen/platform/native/NativeCallback.hpp"

namespace haylen::platform {

// The `HaylenNativeApi` that native libraries receive, the handlers, screens, plugins, error handlers and covers they add with it, and the callbacks of the app that they may call. They belong to the process, like the libraries, so the process keeps the one instance and its handlers answer every app the process runs. Every method is thread-safe.
class NativeApi final {
  public:
    // Keeps the table of entries that the libraries receive, whose functions reach this instance through the process.
    explicit NativeApi(const HaylenNativeApi& entries) noexcept;

    NativeApi(const NativeApi&) = delete;
    NativeApi& operator=(const NativeApi&) = delete;

    [[nodiscard]] const HaylenNativeApi& getTable() const noexcept {
        return table;
    }

    // Runs the handler a native library added for the method with the parameters and their buffers and returns `true`, or returns `false` when none did. Runs on the frame thread.
    bool dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers);

    // Tells the handler of the method that the app gave up the call, and returns `false` when no native library handles the method.
    bool cancel(std::uint64_t call, std::string_view method);

    // Answers the method for every app the process runs from now on, replacing an earlier handler of the method, or removes it for a null handler. Logs why and changes nothing for an empty method.
    void addHandler(std::string_view method, HaylenNativeHandler handler, HaylenNativeCancel canceller, void* user);

    // Opens the screen of the plugin with the opener from now on, replacing an earlier one, or removes it for a null opener. Logs why and changes nothing without a plugin or a name.
    void addScreen(std::string_view plugin, std::string_view name, HaylenNativeScreenOpener open, HaylenNativeScreenCancel canceller, void* user);

    // Declares the native part of the plugin present. Logs why and changes nothing for an empty id.
    void addPlugin(std::string_view id);

    // Hands the handler the report of every error that stops an app from now on, once however often it is added. Logs why and changes nothing for a null handler.
    void addErrorHandler(HaylenNativeErrorHandler handler, void* user);

    // The ids of the plugins whose native part a library declared, in the order of their ids.
    [[nodiscard]] std::vector<std::string> getPlugins();

    // Hands the report of an error that stopped the app to the error handlers of the libraries, in the order they were added. Runs on the frame thread.
    void reportError(const core::Json& report);

    // Opens the screen with the opener that a library added for its plugin and name and returns `true`, or returns `false` when none did. Runs on the frame thread.
    bool openScreen(const ScreenRequest& request);

    // Tells the library of the screen that the app gave it up, and returns `false` when no library opens that screen.
    bool cancelScreen(std::string_view plugin, std::string_view name, std::uint64_t screen);

    // Covers the app while native UI of a library covers it, until the matching `uncover`. Covers nest and outlive the apps that restart under them. Logs why for an `uncover` without a cover.
    void cover();
    void uncover();

    // Whether native UI of a library covers the app.
    [[nodiscard]] bool isAppCovered();

    // The window of the app that the libraries receive, which the runtime sets once the window opened. A window without a handle, of a platform whose apps have no desktop window, leaves the libraries without one.
    void setWindow(const HaylenNativeWindow& value);
    [[nodiscard]] std::optional<HaylenNativeWindow> findWindow();

    // Keeps a callback that native code may call until `releaseCallback`, even after the app that made it stopped, when its calls do nothing. Native code must not call a released callback, which ends with its last reference.
    void retainCallback(std::shared_ptr<NativeCallback> callback);
    void releaseCallback(const NativeCallback& callback);

  private:
    struct Handler {
        HaylenNativeHandler handler = nullptr;
        HaylenNativeCancel cancel = nullptr;
        void* user = nullptr;
    };

    struct ScreenHandler {
        HaylenNativeScreenOpener open = nullptr;
        HaylenNativeScreenCancel cancel = nullptr;
        void* user = nullptr;
    };

    struct ErrorHandler {
        HaylenNativeErrorHandler handler = nullptr;
        void* user = nullptr;

        friend bool operator==(const ErrorHandler&, const ErrorHandler&) = default;
    };

    [[nodiscard]] std::optional<Handler> find(std::string_view method);
    [[nodiscard]] std::optional<ScreenHandler> findScreen(std::string_view plugin, std::string_view name);

    // Screens are added under their plugin and their name, which a dot joins like the methods of plugins.
    [[nodiscard]] static std::string getScreenKey(std::string_view plugin, std::string_view name);

    const HaylenNativeApi& table;
    std::mutex mutex;
    std::unordered_map<std::string, Handler> handlers;
    std::unordered_map<std::string, ScreenHandler> screens;
    std::set<std::string, std::less<>> plugins;
    std::vector<ErrorHandler> errorHandlers;
    std::optional<HaylenNativeWindow> window;
    int covers = 0;
    std::unordered_map<const NativeCallback*, std::shared_ptr<NativeCallback>> callbacks;
};

} // namespace haylen::platform
