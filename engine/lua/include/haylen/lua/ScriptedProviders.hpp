// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c65f08887218717646092189620eadeb3535dd26baeee8312648f2fd4bb5ebb7`.
#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/core/ScriptedPlugins.hpp"
#include "haylen/lua/core/ScriptedStartHolds.hpp"
#include "haylen/lua/debug/ScriptedConsole.hpp"
#include "haylen/lua/debug/ScriptedInspector.hpp"
#include "haylen/lua/input/ScriptedUsers.hpp"
#include "haylen/lua/localization/ScriptedCatalogs.hpp"
#include "haylen/lua/net/ScriptedSockets.hpp"
#include "haylen/lua/platform/ScriptedBackgroundAudio.hpp"
#include "haylen/lua/platform/ScriptedCrashReports.hpp"
#include "haylen/lua/platform/ScriptedDisplays.hpp"
#include "haylen/lua/platform/ScriptedLinks.hpp"
#include "haylen/lua/platform/ScriptedNetwork.hpp"
#include "haylen/lua/platform/ScriptedOutputs.hpp"
#include "haylen/lua/platform/ScriptedSafeArea.hpp"
#include "haylen/lua/platform/ScriptedTurnScreen.hpp"
#include "haylen/lua/platform/ScriptedWindowSize.hpp"
#include "haylen/lua/storage/ScriptedPreferences.hpp"
#include "haylen/lua/storage/ScriptedResumeStore.hpp"
#include "haylen/lua/ui/ScriptedGuis.hpp"
#include "haylen/lua/ui/ScriptedNavigation.hpp"
#include "haylen/lua/ui/ScriptedThemes.hpp"
#include "haylen/lua/viewport/ScriptedViewport.hpp"

namespace haylen::lua {

// The providers that the Lua part of a plugin gives for the services of the contract that its `plugin.json` declares, by the names of the services, and the reason that Lua cannot provide each other service.
class ScriptedProviders final {
  public:
    // Makes the provider of a service, or null when Lua cannot provide it or the contract describes no service of the name.
    [[nodiscard]] static std::unique_ptr<ScriptedProvider> create(std::string_view service) {
        if (service == "haylen.core.Plugins") {
            return std::make_unique<haylen::lua::core::ScriptedPlugins>();
        }
        if (service == "haylen.core.StartHolds") {
            return std::make_unique<haylen::lua::core::ScriptedStartHolds>();
        }
        if (service == "haylen.debug.Console") {
            return std::make_unique<haylen::lua::debug::ScriptedConsole>();
        }
        if (service == "haylen.debug.Inspector") {
            return std::make_unique<haylen::lua::debug::ScriptedInspector>();
        }
        if (service == "haylen.input.Users") {
            return std::make_unique<haylen::lua::input::ScriptedUsers>();
        }
        if (service == "haylen.localization.Catalogs") {
            return std::make_unique<haylen::lua::localization::ScriptedCatalogs>();
        }
        if (service == "haylen.net.Sockets") {
            return std::make_unique<haylen::lua::net::ScriptedSockets>();
        }
        if (service == "haylen.platform.BackgroundAudio") {
            return std::make_unique<haylen::lua::platform::ScriptedBackgroundAudio>();
        }
        if (service == "haylen.platform.Network") {
            return std::make_unique<haylen::lua::platform::ScriptedNetwork>();
        }
        if (service == "haylen.platform.TurnScreen") {
            return std::make_unique<haylen::lua::platform::ScriptedTurnScreen>();
        }
        if (service == "haylen.platform.WindowSize") {
            return std::make_unique<haylen::lua::platform::ScriptedWindowSize>();
        }
        if (service == "haylen.platform.Links") {
            return std::make_unique<haylen::lua::platform::ScriptedLinks>();
        }
        if (service == "haylen.platform.CrashReports") {
            return std::make_unique<haylen::lua::platform::ScriptedCrashReports>();
        }
        if (service == "haylen.platform.Displays") {
            return std::make_unique<haylen::lua::platform::ScriptedDisplays>();
        }
        if (service == "haylen.platform.SafeArea") {
            return std::make_unique<haylen::lua::platform::ScriptedSafeArea>();
        }
        if (service == "haylen.platform.Outputs") {
            return std::make_unique<haylen::lua::platform::ScriptedOutputs>();
        }
        if (service == "haylen.storage.Preferences") {
            return std::make_unique<haylen::lua::storage::ScriptedPreferences>();
        }
        if (service == "haylen.storage.ResumeStore") {
            return std::make_unique<haylen::lua::storage::ScriptedResumeStore>();
        }
        if (service == "haylen.ui.Guis") {
            return std::make_unique<haylen::lua::ui::ScriptedGuis>();
        }
        if (service == "haylen.ui.Themes") {
            return std::make_unique<haylen::lua::ui::ScriptedThemes>();
        }
        if (service == "haylen.ui.Navigation") {
            return std::make_unique<haylen::lua::ui::ScriptedNavigation>();
        }
        if (service == "haylen.viewport.Viewport") {
            return std::make_unique<haylen::lua::viewport::ScriptedViewport>();
        }
        return nullptr;
    }

    // The sentence that says why Lua cannot provide a service of the contract, or an empty text for a service that Lua provides or that the contract does not describe.
    [[nodiscard]] static std::string_view findRefusal(std::string_view service) noexcept {
        for (const auto& [name, refusal] : kRefusals) {
            if (name == service) {
                return refusal;
            }
        }
        return {};
    }

  private:
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 65> kRefusals{{
        {"haylen.content.KeyProviders", "The service \"haylen.content.KeyProviders\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.conversation.Conversations", "The service \"haylen.conversation.Conversations\" has the function \"getLine\", which returns a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Log", "The service \"haylen.core.Log\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Memory", "The service \"haylen.core.Memory\" has the function \"track\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Process", "The service \"haylen.core.Process\" has the function \"exit\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Lifetimes", "The service \"haylen.core.Lifetimes\" has the function \"isEnded\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Types", "The service \"haylen.core.Types\" has the function \"add\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Events", "The service \"haylen.core.Events\" has the function \"listen\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Jobs", "The service \"haylen.core.Jobs\" has the function \"schedule\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Frames", "The service \"haylen.core.Frames\" has the function \"getMarker\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Profiler", "The service \"haylen.core.Profiler\" has the function \"addSink\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Snapshots", "The service \"haylen.core.Snapshots\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Embedding", "The service \"haylen.core.Embedding\" has the function \"create\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.BackgroundTasks", "The service \"haylen.core.BackgroundTasks\" has the function \"add\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.StageHooks", "The service \"haylen.core.StageHooks\" has the function \"add\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.debug.Drawings", "The service \"haylen.debug.Drawings\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.debug.Monitors", "The service \"haylen.debug.Monitors\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.debug.ConsoleCommands", "The service \"haylen.debug.ConsoleCommands\" has the function \"add\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.debug.Windows", "The service \"haylen.debug.Windows\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.Devices", "The service \"haylen.input.Devices\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.Filters", "The service \"haylen.input.Filters\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.Recognizers", "The service \"haylen.input.Recognizers\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.GlyphSets", "The service \"haylen.input.GlyphSets\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.VirtualGamepads", "The service \"haylen.input.VirtualGamepads\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.io.Mounts", "The service \"haylen.io.Mounts\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.io.FileSystems", "The service \"haylen.io.FileSystems\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.localization.CatalogSources", "The service \"haylen.localization.CatalogSources\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.lua.Modules", "The service \"haylen.lua.Modules\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.lua.Services", "The service \"haylen.lua.Services\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.net.Transports", "The service \"haylen.net.Transports\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.net.Matchmakers", "The service \"haylen.net.Matchmakers\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.net.Authenticators", "The service \"haylen.net.Authenticators\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Accessibility", "The service \"haylen.platform.Accessibility\" has the function \"update\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.BackgroundHolds", "The service \"haylen.platform.BackgroundHolds\" has the function \"hold\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.WebSockets", "The service \"haylen.platform.WebSockets\" has the function \"open\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.PeerConnections", "The service \"haylen.platform.PeerConnections\" has the function \"open\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.WebTransports", "The service \"haylen.platform.WebTransports\" has the function \"open\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeViews", "The service \"haylen.platform.NativeViews\" has the function \"openOverlay\", which returns an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemFonts", "The service \"haylen.platform.SystemFonts\" has the function \"find\", which runs on the threads of the workers, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.System", "The service \"haylen.platform.System\" has the function \"getName\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.UserData", "The service \"haylen.platform.UserData\" has the function \"persist\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemState", "The service \"haylen.platform.SystemState\" has the function \"setTheme\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.EventQueue", "The service \"haylen.platform.EventQueue\" has the function \"post\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.VideoDecoders", "The service \"haylen.platform.VideoDecoders\" has the function \"open\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.AudioOutput", "The service \"haylen.platform.AudioOutput\" has the function \"open\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeCalls", "The service \"haylen.platform.NativeCalls\" has the function \"getPlugins\", which returns a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Screens", "The service \"haylen.platform.Screens\" has the function \"open\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeReplies", "The service \"haylen.platform.NativeReplies\" has the function \"resolve\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemDisplays", "The service \"haylen.platform.SystemDisplays\" has the function \"getDisplays\", which returns a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.DeviceScreen", "The service \"haylen.platform.DeviceScreen\" has the function \"lockOrientation\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Desktop", "The service \"haylen.platform.Desktop\" has the function \"setMousePassthrough\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Clipboard", "The service \"haylen.platform.Clipboard\" has the function \"setText\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Gamepads", "The service \"haylen.platform.Gamepads\" has the function \"poll\", which returns a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.TextInput", "The service \"haylen.platform.TextInput\" has the function \"setVisibleFields\", which takes a list, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Window", "The service \"haylen.platform.Window\" has the function \"enterFullscreen\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.scenes.Scenes", "The service \"haylen.scenes.Scenes\" has the function \"push\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.scenes.SceneTypes", "The service \"haylen.scenes.SceneTypes\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.storage.SettingsSections", "The service \"haylen.storage.SettingsSections\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.timers.Timers", "The service \"haylen.timers.Timers\" has the function \"after\", which takes a callback, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.tweens.Tweens", "The service \"haylen.tweens.Tweens\" has the function \"animate\", which takes an instance of a registered type, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.tweens.Easings", "The service \"haylen.tweens.Easings\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.ui.ComponentKinds", "The service \"haylen.ui.ComponentKinds\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.ui.Layers", "The service \"haylen.ui.Layers\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.ui.AccessibilityProviders", "The service \"haylen.ui.AccessibilityProviders\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.ui.TextInputSessions", "The service \"haylen.ui.TextInputSessions\" has the function \"add\", which takes an object of an interface, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."},
    }};
};

} // namespace haylen::lua
