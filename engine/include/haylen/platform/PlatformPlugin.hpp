#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"

namespace haylen::platform {

class AccessibilityRelay;
class AppOutputsService;
class BridgeRelay;
class BridgeService;
class NativeLibraries;
class PluginStreams;
class Window;
class WindowRequestsService;

// Connects the replies and events of native code and the actions of screen readers to the app while it runs, hands the external textures of the engine the video streams that the app draws, and provides `haylen.platform.Bridge`, through which code of any language calls plugins, `haylen.platform.WindowRequests`, through which it adds its requests to the window of the app, and `haylen.platform.AppOutputs`, through which it opens outputs on other displays. The fullscreen of the window is the section `window` of the settings of the storage, under `window.fullscreen`.
class PlatformPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.Platform";

    // Connects the app to the relays, the native libraries and the plugin streams of the process, which outlive every engine.
    PlatformPlugin(AccessibilityRelay& accessibility, BridgeRelay& bridge, NativeLibraries& libraries, PluginStreams& streams);
    ~PlatformPlugin() override;

    PlatformPlugin(const PlatformPlugin&) = delete;
    PlatformPlugin& operator=(const PlatformPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Uploads the newest frame of the stream at the start of every frame from now on, until the app stops, which lets go of its texture and its listeners. A stream that the app draws already stays as it is.
    void watch(core::Engine& engine, const std::shared_ptr<platform::VideoStream>& stream);

    // The native libraries of the process, which the app loads and finds the symbols of.
    [[nodiscard]] NativeLibraries& getNativeLibraries() noexcept {
        return nativeLibraries;
    }

    // The video and audio streams that the native parts of plugins open, which the app finds by its plugin and a name.
    [[nodiscard]] PluginStreams& getStreams() noexcept {
        return pluginStreams;
    }

  private:
    [[nodiscard]] static core::Json captureWindow(const platform::Window& window, core::Json stored);
    static void applyWindow(platform::Window& window, const core::Json& stored);

    // A stream that the app draws and its entry among the external textures of the engine.
    struct Watched {
        std::shared_ptr<platform::VideoStream> stream;
        core::ScopedConnection entry;
    };

    AccessibilityRelay& accessibilityRelay;
    BridgeRelay& bridgeRelay;
    NativeLibraries& nativeLibraries;
    PluginStreams& pluginStreams;
    std::vector<Watched> watched;
    std::unique_ptr<WindowRequestsService> windowRequests;
    std::unique_ptr<BridgeService> bridgeService;
    std::unique_ptr<AppOutputsService> appOutputs;
    HaylenObject externalTexturesObject{};
    HaylenObject renderTargetsObject{};
    HaylenObject sectionsObject{};
    std::optional<storage::JsonSettingsSection> settings;
};

} // namespace haylen::platform
