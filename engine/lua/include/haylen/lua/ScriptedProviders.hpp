// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `95e18ff438b443946d10034a4a76e7f59e72f5af92129e84c076bf8a7f7bb540`.
#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/lua/2d/particles/ScriptedModules.hpp"
#include "haylen/lua/2d/procedural/ScriptedGenerators2D.hpp"
#include "haylen/lua/2d/spatial/ScriptedIndexes2D.hpp"
#include "haylen/lua/2d/tiled/ScriptedMaps2D.hpp"
#include "haylen/lua/3d/spatial/ScriptedIndexes3D.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/ScriptedServices.hpp"
#include "haylen/lua/ai/ScriptedInfluenceMaps.hpp"
#include "haylen/lua/ai/ScriptedPerceptions.hpp"
#include "haylen/lua/animation/ScriptedBlendNodes.hpp"
#include "haylen/lua/animation/ScriptedTracks.hpp"
#include "haylen/lua/audio/ScriptedInput.hpp"
#include "haylen/lua/audio/ScriptedSession.hpp"
#include "haylen/lua/conversation/ScriptedConversations.hpp"
#include "haylen/lua/core/ScriptedAppConfig.hpp"
#include "haylen/lua/core/ScriptedEvents.hpp"
#include "haylen/lua/core/ScriptedPlugins.hpp"
#include "haylen/lua/core/ScriptedProfiler.hpp"
#include "haylen/lua/core/ScriptedSnapshots.hpp"
#include "haylen/lua/core/ScriptedStageHooks.hpp"
#include "haylen/lua/core/ScriptedTypes.hpp"
#include "haylen/lua/debug/ScriptedConsole.hpp"
#include "haylen/lua/debug/ScriptedConsoleCommands.hpp"
#include "haylen/lua/debug/ScriptedDrawings.hpp"
#include "haylen/lua/debug/ScriptedInspector.hpp"
#include "haylen/lua/debug/ScriptedMonitors.hpp"
#include "haylen/lua/debug/ScriptedWindows.hpp"
#include "haylen/lua/input/ScriptedFilters.hpp"
#include "haylen/lua/input/ScriptedGamepadMappings.hpp"
#include "haylen/lua/input/ScriptedGlyphSets.hpp"
#include "haylen/lua/input/ScriptedRecognizers.hpp"
#include "haylen/lua/input/ScriptedUsers.hpp"
#include "haylen/lua/localization/ScriptedCatalogSources.hpp"
#include "haylen/lua/localization/ScriptedCatalogs.hpp"
#include "haylen/lua/localization/ScriptedFormatter.hpp"
#include "haylen/lua/net/ScriptedAuthenticators.hpp"
#include "haylen/lua/net/ScriptedMatchmakers.hpp"
#include "haylen/lua/net/ScriptedSockets.hpp"
#include "haylen/lua/net/ScriptedTransports.hpp"
#include "haylen/lua/nodes/ScriptedComponentTypes.hpp"
#include "haylen/lua/platform/ScriptedAccessibility.hpp"
#include "haylen/lua/platform/ScriptedBackgroundAudio.hpp"
#include "haylen/lua/platform/ScriptedBridgeHandlers.hpp"
#include "haylen/lua/platform/ScriptedClipboard.hpp"
#include "haylen/lua/platform/ScriptedCrashReports.hpp"
#include "haylen/lua/platform/ScriptedDesktop.hpp"
#include "haylen/lua/platform/ScriptedDeviceScreen.hpp"
#include "haylen/lua/platform/ScriptedDisplays.hpp"
#include "haylen/lua/platform/ScriptedGamepads.hpp"
#include "haylen/lua/platform/ScriptedNativeCalls.hpp"
#include "haylen/lua/platform/ScriptedNativeViewMakers.hpp"
#include "haylen/lua/platform/ScriptedNativeViews.hpp"
#include "haylen/lua/platform/ScriptedNetwork.hpp"
#include "haylen/lua/platform/ScriptedOutputs.hpp"
#include "haylen/lua/platform/ScriptedPeerConnections.hpp"
#include "haylen/lua/platform/ScriptedSafeArea.hpp"
#include "haylen/lua/platform/ScriptedScreenOpeners.hpp"
#include "haylen/lua/platform/ScriptedScreens.hpp"
#include "haylen/lua/platform/ScriptedSystemDisplays.hpp"
#include "haylen/lua/platform/ScriptedTextInput.hpp"
#include "haylen/lua/platform/ScriptedWebSockets.hpp"
#include "haylen/lua/platform/ScriptedWebTransports.hpp"
#include "haylen/lua/platform/ScriptedWindow.hpp"
#include "haylen/lua/platform/ScriptedWindowSize.hpp"
#include "haylen/lua/scenes/ScriptedEffects.hpp"
#include "haylen/lua/scenes/ScriptedSceneTypes.hpp"
#include "haylen/lua/scenes/ScriptedScenes.hpp"
#include "haylen/lua/storage/ScriptedPreferences.hpp"
#include "haylen/lua/storage/ScriptedResumeStore.hpp"
#include "haylen/lua/storage/ScriptedSettingsSections.hpp"
#include "haylen/lua/storage/ScriptedSharedContainer.hpp"
#include "haylen/lua/timers/ScriptedTimers.hpp"
#include "haylen/lua/tweens/ScriptedEasings.hpp"
#include "haylen/lua/tweens/ScriptedTweens.hpp"
#include "haylen/lua/ui/ScriptedAccessibilityProviders.hpp"
#include "haylen/lua/ui/ScriptedComponentKinds.hpp"
#include "haylen/lua/ui/ScriptedGuis.hpp"
#include "haylen/lua/ui/ScriptedLanguageProviders.hpp"
#include "haylen/lua/ui/ScriptedLayers.hpp"
#include "haylen/lua/ui/ScriptedNavigation.hpp"
#include "haylen/lua/ui/ScriptedTextInputSessions.hpp"
#include "haylen/lua/ui/ScriptedThemes.hpp"
#include "haylen/lua/viewport/ScriptedViewport.hpp"
#include "haylen/lua/xr/ScriptedExtensions.hpp"
#include "haylen/lua/xr/ScriptedRuntimes.hpp"
#include "haylen/lua/xr/ScriptedSystemRuntime.hpp"

namespace haylen::lua {

// The providers that the Lua part of a plugin gives for the services of the contract that its `plugin.json` declares, by the names of the services, and the reason that Lua cannot provide each other service.
class ScriptedProviders final {
  public:
    // Makes the provider of a service, or null when Lua cannot provide it or the contract describes no service of the name.
    [[nodiscard]] static std::unique_ptr<ScriptedProvider> create(std::string_view service) {
        if (service == "haylen.ai.InfluenceMaps") {
            return std::make_unique<haylen::lua::ai::ScriptedInfluenceMaps>();
        }
        if (service == "haylen.ai.Perceptions") {
            return std::make_unique<haylen::lua::ai::ScriptedPerceptions>();
        }
        if (service == "haylen.animation.Tracks") {
            return std::make_unique<haylen::lua::animation::ScriptedTracks>();
        }
        if (service == "haylen.animation.BlendNodes") {
            return std::make_unique<haylen::lua::animation::ScriptedBlendNodes>();
        }
        if (service == "haylen.audio.Session") {
            return std::make_unique<haylen::lua::audio::ScriptedSession>();
        }
        if (service == "haylen.audio.Input") {
            return std::make_unique<haylen::lua::audio::ScriptedInput>();
        }
        if (service == "haylen.conversation.Conversations") {
            return std::make_unique<haylen::lua::conversation::ScriptedConversations>();
        }
        if (service == "haylen.core.Plugins") {
            return std::make_unique<haylen::lua::core::ScriptedPlugins>();
        }
        if (service == "haylen.core.AppConfig") {
            return std::make_unique<haylen::lua::core::ScriptedAppConfig>();
        }
        if (service == "haylen.core.Types") {
            return std::make_unique<haylen::lua::core::ScriptedTypes>();
        }
        if (service == "haylen.core.Events") {
            return std::make_unique<haylen::lua::core::ScriptedEvents>();
        }
        if (service == "haylen.core.Profiler") {
            return std::make_unique<haylen::lua::core::ScriptedProfiler>();
        }
        if (service == "haylen.core.Snapshots") {
            return std::make_unique<haylen::lua::core::ScriptedSnapshots>();
        }
        if (service == "haylen.core.StageHooks") {
            return std::make_unique<haylen::lua::core::ScriptedStageHooks>();
        }
        if (service == "haylen.debug.Drawings") {
            return std::make_unique<haylen::lua::debug::ScriptedDrawings>();
        }
        if (service == "haylen.debug.Monitors") {
            return std::make_unique<haylen::lua::debug::ScriptedMonitors>();
        }
        if (service == "haylen.debug.ConsoleCommands") {
            return std::make_unique<haylen::lua::debug::ScriptedConsoleCommands>();
        }
        if (service == "haylen.debug.Console") {
            return std::make_unique<haylen::lua::debug::ScriptedConsole>();
        }
        if (service == "haylen.debug.Inspector") {
            return std::make_unique<haylen::lua::debug::ScriptedInspector>();
        }
        if (service == "haylen.debug.Windows") {
            return std::make_unique<haylen::lua::debug::ScriptedWindows>();
        }
        if (service == "haylen.input.Filters") {
            return std::make_unique<haylen::lua::input::ScriptedFilters>();
        }
        if (service == "haylen.input.Users") {
            return std::make_unique<haylen::lua::input::ScriptedUsers>();
        }
        if (service == "haylen.input.Recognizers") {
            return std::make_unique<haylen::lua::input::ScriptedRecognizers>();
        }
        if (service == "haylen.input.GamepadMappings") {
            return std::make_unique<haylen::lua::input::ScriptedGamepadMappings>();
        }
        if (service == "haylen.input.GlyphSets") {
            return std::make_unique<haylen::lua::input::ScriptedGlyphSets>();
        }
        if (service == "haylen.localization.Catalogs") {
            return std::make_unique<haylen::lua::localization::ScriptedCatalogs>();
        }
        if (service == "haylen.localization.CatalogSources") {
            return std::make_unique<haylen::lua::localization::ScriptedCatalogSources>();
        }
        if (service == "haylen.localization.Formatter") {
            return std::make_unique<haylen::lua::localization::ScriptedFormatter>();
        }
        if (service == "haylen.lua.Services") {
            return std::make_unique<haylen::lua::ScriptedServices>();
        }
        if (service == "haylen.net.Sockets") {
            return std::make_unique<haylen::lua::net::ScriptedSockets>();
        }
        if (service == "haylen.net.Transports") {
            return std::make_unique<haylen::lua::net::ScriptedTransports>();
        }
        if (service == "haylen.net.Matchmakers") {
            return std::make_unique<haylen::lua::net::ScriptedMatchmakers>();
        }
        if (service == "haylen.net.Authenticators") {
            return std::make_unique<haylen::lua::net::ScriptedAuthenticators>();
        }
        if (service == "haylen.nodes.ComponentTypes") {
            return std::make_unique<haylen::lua::nodes::ScriptedComponentTypes>();
        }
        if (service == "haylen.particles2d.Modules") {
            return std::make_unique<haylen::lua::particles2d::ScriptedModules>();
        }
        if (service == "haylen.platform.Accessibility") {
            return std::make_unique<haylen::lua::platform::ScriptedAccessibility>();
        }
        if (service == "haylen.platform.BackgroundAudio") {
            return std::make_unique<haylen::lua::platform::ScriptedBackgroundAudio>();
        }
        if (service == "haylen.platform.Network") {
            return std::make_unique<haylen::lua::platform::ScriptedNetwork>();
        }
        if (service == "haylen.platform.WebSockets") {
            return std::make_unique<haylen::lua::platform::ScriptedWebSockets>();
        }
        if (service == "haylen.platform.PeerConnections") {
            return std::make_unique<haylen::lua::platform::ScriptedPeerConnections>();
        }
        if (service == "haylen.platform.WebTransports") {
            return std::make_unique<haylen::lua::platform::ScriptedWebTransports>();
        }
        if (service == "haylen.platform.NativeViews") {
            return std::make_unique<haylen::lua::platform::ScriptedNativeViews>();
        }
        if (service == "haylen.platform.WindowSize") {
            return std::make_unique<haylen::lua::platform::ScriptedWindowSize>();
        }
        if (service == "haylen.platform.CrashReports") {
            return std::make_unique<haylen::lua::platform::ScriptedCrashReports>();
        }
        if (service == "haylen.platform.Displays") {
            return std::make_unique<haylen::lua::platform::ScriptedDisplays>();
        }
        if (service == "haylen.platform.NativeViewMakers") {
            return std::make_unique<haylen::lua::platform::ScriptedNativeViewMakers>();
        }
        if (service == "haylen.platform.NativeCalls") {
            return std::make_unique<haylen::lua::platform::ScriptedNativeCalls>();
        }
        if (service == "haylen.platform.Screens") {
            return std::make_unique<haylen::lua::platform::ScriptedScreens>();
        }
        if (service == "haylen.platform.BridgeHandlers") {
            return std::make_unique<haylen::lua::platform::ScriptedBridgeHandlers>();
        }
        if (service == "haylen.platform.ScreenOpeners") {
            return std::make_unique<haylen::lua::platform::ScriptedScreenOpeners>();
        }
        if (service == "haylen.platform.SystemDisplays") {
            return std::make_unique<haylen::lua::platform::ScriptedSystemDisplays>();
        }
        if (service == "haylen.platform.DeviceScreen") {
            return std::make_unique<haylen::lua::platform::ScriptedDeviceScreen>();
        }
        if (service == "haylen.platform.Desktop") {
            return std::make_unique<haylen::lua::platform::ScriptedDesktop>();
        }
        if (service == "haylen.platform.Clipboard") {
            return std::make_unique<haylen::lua::platform::ScriptedClipboard>();
        }
        if (service == "haylen.platform.SafeArea") {
            return std::make_unique<haylen::lua::platform::ScriptedSafeArea>();
        }
        if (service == "haylen.platform.Gamepads") {
            return std::make_unique<haylen::lua::platform::ScriptedGamepads>();
        }
        if (service == "haylen.platform.TextInput") {
            return std::make_unique<haylen::lua::platform::ScriptedTextInput>();
        }
        if (service == "haylen.platform.Outputs") {
            return std::make_unique<haylen::lua::platform::ScriptedOutputs>();
        }
        if (service == "haylen.platform.Window") {
            return std::make_unique<haylen::lua::platform::ScriptedWindow>();
        }
        if (service == "haylen.procedural2d.Generators2D") {
            return std::make_unique<haylen::lua::procedural2d::ScriptedGenerators2D>();
        }
        if (service == "haylen.scenes.Scenes") {
            return std::make_unique<haylen::lua::scenes::ScriptedScenes>();
        }
        if (service == "haylen.scenes.SceneTypes") {
            return std::make_unique<haylen::lua::scenes::ScriptedSceneTypes>();
        }
        if (service == "haylen.scenes.Effects") {
            return std::make_unique<haylen::lua::scenes::ScriptedEffects>();
        }
        if (service == "haylen.spatial2d.Indexes2D") {
            return std::make_unique<haylen::lua::spatial2d::ScriptedIndexes2D>();
        }
        if (service == "haylen.spatial3d.Indexes3D") {
            return std::make_unique<haylen::lua::spatial3d::ScriptedIndexes3D>();
        }
        if (service == "haylen.storage.Preferences") {
            return std::make_unique<haylen::lua::storage::ScriptedPreferences>();
        }
        if (service == "haylen.storage.SettingsSections") {
            return std::make_unique<haylen::lua::storage::ScriptedSettingsSections>();
        }
        if (service == "haylen.storage.ResumeStore") {
            return std::make_unique<haylen::lua::storage::ScriptedResumeStore>();
        }
        if (service == "haylen.storage.SharedContainer") {
            return std::make_unique<haylen::lua::storage::ScriptedSharedContainer>();
        }
        if (service == "haylen.tiled.Maps2D") {
            return std::make_unique<haylen::lua::tiled::ScriptedMaps2D>();
        }
        if (service == "haylen.timers.Timers") {
            return std::make_unique<haylen::lua::timers::ScriptedTimers>();
        }
        if (service == "haylen.tweens.Tweens") {
            return std::make_unique<haylen::lua::tweens::ScriptedTweens>();
        }
        if (service == "haylen.tweens.Easings") {
            return std::make_unique<haylen::lua::tweens::ScriptedEasings>();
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
        if (service == "haylen.ui.ComponentKinds") {
            return std::make_unique<haylen::lua::ui::ScriptedComponentKinds>();
        }
        if (service == "haylen.ui.Layers") {
            return std::make_unique<haylen::lua::ui::ScriptedLayers>();
        }
        if (service == "haylen.ui.AccessibilityProviders") {
            return std::make_unique<haylen::lua::ui::ScriptedAccessibilityProviders>();
        }
        if (service == "haylen.ui.TextInputSessions") {
            return std::make_unique<haylen::lua::ui::ScriptedTextInputSessions>();
        }
        if (service == "haylen.ui.LanguageProviders") {
            return std::make_unique<haylen::lua::ui::ScriptedLanguageProviders>();
        }
        if (service == "haylen.viewport.Viewport") {
            return std::make_unique<haylen::lua::viewport::ScriptedViewport>();
        }
        if (service == "haylen.xr.Runtimes") {
            return std::make_unique<haylen::lua::xr::ScriptedRuntimes>();
        }
        if (service == "haylen.xr.Extensions") {
            return std::make_unique<haylen::lua::xr::ScriptedExtensions>();
        }
        if (service == "haylen.xr.SystemRuntime") {
            return std::make_unique<haylen::lua::xr::ScriptedSystemRuntime>();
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
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 68> kRefusals{{
        {"haylen.assets.Types", "The service \"haylen.assets.Types\" stays out of Lua. Asset types decode their files on the threads of the workers, where Lua never runs, and scripts add asset types of their own with `assets.addType`. Provide it from the engine part of the plugin."}, {"haylen.assets.Assets", "The service \"haylen.assets.Assets\" stays out of Lua. Scripts load, preload and release assets through `haylen.assets`, whose values hold each asset while a Lua value holds it. Provide it from the engine part of the plugin."}, {"haylen.audio.Mixer", "The service \"haylen.audio.Mixer\" has the function \"getFormat\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.audio.Decoders", "The service \"haylen.audio.Decoders\" stays out of Lua. Decoders read files on the threads of the workers, where Lua never runs, and scripts load the sounds of the formats of plugins as `sound` assets through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.audio.Output", "The service \"haylen.audio.Output\" has the function \"open\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.content.KeyProviders", "The service \"haylen.content.KeyProviders\" stays out of Lua. Content keys never reach Lua, so only plugins of C and C++ add their providers. Provide it from the engine part of the plugin."}, {"haylen.content.PackSources", "The service \"haylen.content.PackSources\" stays out of Lua. Scripts add the sources of packs with `content.addPackSource`. Provide it from the engine part of the plugin."}, {"haylen.content.Stores", "The service \"haylen.content.Stores\" stays out of Lua. The process opens the content store of an app before any engine or Lua runs. Provide it from the engine part of the plugin."}, {"haylen.content.UpdateScreens", "The service \"haylen.content.UpdateScreens\" stays out of Lua. The screen shows before the app starts, so no script of the app runs yet. Provide it from the engine part of the plugin."}, {"haylen.content.Transport", "The service \"haylen.content.Transport\" stays out of Lua. The transport downloads the content while the start of the app holds, before any script runs, and every byte of every shard would pass through the Lua state. Provide it from the engine part of the plugin."}, {"haylen.core.Log", "The service \"haylen.core.Log\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Memory", "The service \"haylen.core.Memory\" stays out of Lua. Plugins of C and C++ track the memory that they allocate themselves from any thread, where Lua never runs, and scripts read the memory of every category in `memory.tracked` of `debug.stats`. Provide it from the engine part of the plugin."}, {"haylen.core.Process", "The service \"haylen.core.Process\" stays out of Lua. The process outlives every Lua state that its engines run, and a script ends its own app with `haylen.quit`. Provide it from the engine part of the plugin."}, {"haylen.core.Lifetimes", "The service \"haylen.core.Lifetimes\" stays out of Lua. Scripts name owners, such as a scene or a node, each of which holds a lifetime of the kernel, so no script handles a lifetime itself. Provide it from the engine part of the plugin."}, {"haylen.core.Jobs", "The service \"haylen.core.Jobs\" stays out of Lua. Lua never runs on the pools of the job system, so scripts spread long work over frames with the coroutines of `haylen.jobs`. Provide it from the engine part of the plugin."}, {"haylen.core.Executor", "The service \"haylen.core.Executor\" stays out of Lua. Lua never runs on the threads of the pools, and the executor serves the process before any script runs. Provide it from the engine part of the plugin."}, {"haylen.core.ErrorScreens", "The service \"haylen.core.ErrorScreens\" stays out of Lua. The screen shows once an error stopped the scripts of the app, so no script draws it. Provide it from the engine part of the plugin."}, {"haylen.core.Frames", "The service \"haylen.core.Frames\" has the function \"getMarker\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.StartHolds", "The service \"haylen.core.StartHolds\" stays out of Lua. The holds of the start of an app end before its Lua runs. Provide it from the engine part of the plugin."}, {"haylen.core.Embedding", "The service \"haylen.core.Embedding\" stays out of Lua. The runtime of a platform drives the player, which makes and replaces the engines that run Lua, and a script launches another app with `haylen.launch`. Provide it from the engine part of the plugin."}, {"haylen.core.BackgroundTasks", "The service \"haylen.core.BackgroundTasks\" has the function \"add\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Applications", "The service \"haylen.core.Applications\" stays out of Lua. A language runtime is a plugin of the process that adds its kind before any app starts, so scripts, which run inside an app of a kind, never add one. Provide it from the engine part of the plugin."}, {"haylen.debug.InspectorRoots", "The service \"haylen.debug.InspectorRoots\" stays out of Lua. Scripts show their values through `debug.watch` under the root `watched`, and a root of a plugin serves the runtimes and plugins of other languages. Provide it from the engine part of the plugin."}, {"haylen.gpu.Device", "The service \"haylen.gpu.Device\" stays out of Lua. Scripts read the graphics API, the capabilities and the capture tool of the device through `graphics.api`, `graphics.capabilities` and `graphics.captureGpuAsync` of `haylen.graphics` and `haylen.debug`, which read the device itself. Provide it from the engine part of the plugin."}, {"haylen.graphics.FrameSources", "The service \"haylen.graphics.FrameSources\" stays out of Lua. A frame source renders inside the passes of the GPU device, which no script reaches, and scripts draw through the canvases of `haylen.graphics2d` and the views of `haylen.graphics3d`. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.Canvases2D", "The service \"haylen.graphics2d.Canvases2D\" stays out of Lua. Scripts draw through the canvases and the draw functions of `haylen.graphics2d`, which reach the 2D renderer itself and keep their lists in it. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.DrawLists2D", "The service \"haylen.graphics2d.DrawLists2D\" stays out of Lua. Scripts draw through the canvases and the draw functions of `haylen.graphics2d`, which reach the 2D renderer itself and keep their lists in it. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Materials3D", "The service \"haylen.graphics3d.Materials3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Passes3D", "The service \"haylen.graphics3d.Passes3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.PostEffects3D", "The service \"haylen.graphics3d.PostEffects3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.ToneMappings3D", "The service \"haylen.graphics3d.ToneMappings3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.input.Devices", "The service \"haylen.input.Devices\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.Triggers", "The service \"haylen.input.Triggers\" stays out of Lua. A trigger runs for each action that names it in every update of every action map, so it stays native, and scripts read the presses of their actions. Provide it from the engine part of the plugin."}, {"haylen.input.ActionSources", "The service \"haylen.input.ActionSources\" stays out of Lua. Scripts set the values of their actions through the virtual input of `haylen.input`, and a source serves the bindings of a system before any script reads them. Provide it from the engine part of the plugin."}, {"haylen.input.VirtualGamepads", "The service \"haylen.input.VirtualGamepads\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.io.Mounts", "The service \"haylen.io.Mounts\" stays out of Lua. A mounted package lists and opens its files from any thread, where Lua never runs, and scripts read the files of every mount through `haylen.assets` as files of the package. Provide it from the engine part of the plugin."}, {"haylen.io.FileSystems", "The service \"haylen.io.FileSystems\" stays out of Lua. A file system reads the files of its scheme from any thread, where Lua never runs, and scripts load those files by their addresses through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.lua.Modules", "The service \"haylen.lua.Modules\" stays out of Lua. Scripts load each module of the registry by its name with `require`, so no module of the engine binds the registry itself. Provide it from the engine part of the plugin."}, {"haylen.lua.Searchers", "The service \"haylen.lua.Searchers\" stays out of Lua. Scripts load the modules that the searchers find with `require`, so no module of the engine binds the registry itself. Provide it from the engine part of the plugin."}, {"haylen.lua.Autoloads", "The service \"haylen.lua.Autoloads\" stays out of Lua. Scripts add autoloads with `haylen.autoload`, which the module `haylen` binds. Provide it from the engine part of the plugin."}, {"haylen.navigation2d.Backends2D", "The service \"haylen.navigation2d.Backends2D\" stays out of Lua. Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation2d.buildNavMesh` and `navigation2d.buildNavMeshAsync`, which take the backend that the key `navigation2d.backend` of `haylen.json` chooses. Provide it from the engine part of the plugin."}, {"haylen.navigation3d.Backends3D", "The service \"haylen.navigation3d.Backends3D\" stays out of Lua. Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation3d.buildNavMesh` and `navigation3d.buildNavMeshAsync`, which take the backend that the key `navigation3d.backend` of `haylen.json` chooses. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Backends2D", "The service \"haylen.physics2d.Backends2D\" stays out of Lua. Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics2d.backends` and choose one with the `backend` option of `physics2d.world`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Shapes2D", "The service \"haylen.physics2d.Shapes2D\" stays out of Lua. Backends read shapes on the threads of the steps and queries of their worlds, where Lua never runs, and scripts make shapes with the shape options of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Worlds2D", "The service \"haylen.physics2d.Worlds2D\" stays out of Lua. Scripts reach the worlds through `physics2d.world`, add their hooks with `world:addStepHook` and keep their states through `haylen.snapshots`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Backends3D", "The service \"haylen.physics3d.Backends3D\" stays out of Lua. Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics3d.backends` and choose one with the `backend` option of `physics3d.world`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Worlds3D", "The service \"haylen.physics3d.Worlds3D\" stays out of Lua. Scripts reach the worlds through `physics3d.world` and add their hooks with `world:addStepHook`. Provide it from the engine part of the plugin."}, {"haylen.platform.BackgroundHolds", "The service \"haylen.platform.BackgroundHolds\" stays out of Lua. The storage of the engine holds the time in the background for the writes that scripts start through `haylen.storage` and `haylen.preferences`, and Lua runs no frame while the platform suspends the app. Provide it from the engine part of the plugin."}, {"haylen.platform.TurnScreen", "The service \"haylen.platform.TurnScreen\" stays out of Lua. The engine shows the turn screen of the platform by itself while the window of an app of one orientation takes the other shape, and scripts read the orientation and the shape of the window through `haylen.window`. Provide it from the engine part of the plugin."}, {"haylen.platform.WindowRequests", "The service \"haylen.platform.WindowRequests\" stays out of Lua. Scripts add their requests through the functions `addFullscreen`, `addMouseMode`, `addCursor`, `addOrientationLock`, `addStatusBar`, `addKeepScreenOn` and `addFrameRate` of `haylen.window`, which reach the same requests of the window with the owners of Lua. Provide it from the engine part of the plugin."}, {"haylen.platform.Links", "The service \"haylen.platform.Links\" stays out of Lua. The runtime of the platform hands the link of a new process to the instance that runs before any script hears it, and scripts hear every link as the event `linkOpened` of `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemFonts", "The service \"haylen.platform.SystemFonts\" stays out of Lua. The fonts of the system are read on the threads of the workers, where Lua never runs, and scripts reach them through the font families of `haylen.text`. Provide it from the engine part of the plugin."}, {"haylen.platform.System", "The service \"haylen.platform.System\" has the function \"getName\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.UserData", "The service \"haylen.platform.UserData\" has the function \"persist\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemState", "The service \"haylen.platform.SystemState\" has the function \"setTheme\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.EventQueue", "The service \"haylen.platform.EventQueue\" stays out of Lua. The runtime of the platform posts the events of the window and of the player from any thread, where Lua never runs, and scripts hear them through `haylen.input`, `haylen.window` and `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.platform.VideoDecoders", "The service \"haylen.platform.VideoDecoders\" has the function \"open\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.AudioRoute", "The service \"haylen.platform.AudioRoute\" has the function \"getChannels\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.AudioSession", "The service \"haylen.platform.AudioSession\" stays out of Lua. The audio plugin applies the session that the requests of `haylen.audio` combine, so no script applies a session to the system itself. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeReplies", "The service \"haylen.platform.NativeReplies\" has the function \"resolve\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.ReloadHandlers", "The service \"haylen.platform.ReloadHandlers\" stays out of Lua. Scripts add their handlers with `hotReload.addHandler`, which reaches hot reload through its C++ API. Provide it from the engine part of the plugin."}, {"haylen.platform.DebugChannel", "The service \"haylen.platform.DebugChannel\" stays out of Lua. The debugger of Lua belongs to the Lua layer, which reaches the development session through its C++ API. Provide it from the engine part of the plugin."}, {"haylen.platform.Streams", "The service \"haylen.platform.Streams\" has the function \"openVideo\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Covers", "The service \"haylen.platform.Covers\" stays out of Lua. Native UI of plugins covers the app, and scripts hear the cover as the app turns inactive through `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.platform.DataViews", "The service \"haylen.platform.DataViews\" stays out of Lua. Scripts share the same views through the module `dataview`. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeHandles", "The service \"haylen.platform.NativeHandles\" stays out of Lua. The handles are addresses of objects of the system, which only native code reads, and scripts reach the window through `haylen.window`. Provide it from the engine part of the plugin."}, {"haylen.platform.MainThread", "The service \"haylen.platform.MainThread\" stays out of Lua. Lua runs only on the frame thread, and scripts reach the user interface of the system through the engine and the plugins. Provide it from the engine part of the plugin."}, {"haylen.platform.WindowsMessages", "The service \"haylen.platform.WindowsMessages\" stays out of Lua. A hook answers each message as it arrives on the frame thread, and scripts hear the window through `haylen.window` and the events of the engine. Provide it from the engine part of the plugin."},
    }};
};

} // namespace haylen::lua
