// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `95067ba28c4e4d700647f3007884c181115f2d5f0aa36687f52a118ca004e8c9`.
#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/lua/2d/animation/ScriptedSkeletonModifiers2DProvider.hpp"
#include "haylen/lua/2d/particles/ScriptedModules2DProvider.hpp"
#include "haylen/lua/2d/procedural/ScriptedGenerators2DProvider.hpp"
#include "haylen/lua/2d/spatial/ScriptedIndexes2DProvider.hpp"
#include "haylen/lua/2d/tiled/ScriptedMaps2DProvider.hpp"
#include "haylen/lua/3d/animation/ScriptedSkeletonModifiers3DProvider.hpp"
#include "haylen/lua/3d/gltf/ScriptedExtensions3DProvider.hpp"
#include "haylen/lua/3d/graphics/ScriptedBehaviorOperations3DProvider.hpp"
#include "haylen/lua/3d/graphics/ScriptedCameraControls3DProvider.hpp"
#include "haylen/lua/3d/graphics/ScriptedGuiPanels3DProvider.hpp"
#include "haylen/lua/3d/graphics/ScriptedPickSources3DProvider.hpp"
#include "haylen/lua/3d/particles/ScriptedModules3DProvider.hpp"
#include "haylen/lua/3d/procedural/ScriptedGenerators3DProvider.hpp"
#include "haylen/lua/3d/spatial/ScriptedIndexes3DProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/ScriptedServicesProvider.hpp"
#include "haylen/lua/ai/ScriptedBehaviorNodesProvider.hpp"
#include "haylen/lua/ai/ScriptedBehaviorTreesProvider.hpp"
#include "haylen/lua/ai/ScriptedCurveShapesProvider.hpp"
#include "haylen/lua/ai/ScriptedInfluenceMapsProvider.hpp"
#include "haylen/lua/ai/ScriptedPerceptionsProvider.hpp"
#include "haylen/lua/ai/ScriptedStateMachinesProvider.hpp"
#include "haylen/lua/ai/ScriptedUtilitySelectorsProvider.hpp"
#include "haylen/lua/animation/ScriptedBlendNodesProvider.hpp"
#include "haylen/lua/animation/ScriptedTracksProvider.hpp"
#include "haylen/lua/audio/ScriptedInputProvider.hpp"
#include "haylen/lua/audio/ScriptedSessionProvider.hpp"
#include "haylen/lua/content/ScriptedDownloadsProvider.hpp"
#include "haylen/lua/conversation/ScriptedConversationsProvider.hpp"
#include "haylen/lua/conversation/ScriptedFunctionsProvider.hpp"
#include "haylen/lua/conversation/ScriptedStepTypesProvider.hpp"
#include "haylen/lua/core/ScriptedAppConfigProvider.hpp"
#include "haylen/lua/core/ScriptedEventsProvider.hpp"
#include "haylen/lua/core/ScriptedPluginsProvider.hpp"
#include "haylen/lua/core/ScriptedProfilerProvider.hpp"
#include "haylen/lua/core/ScriptedSnapshotsProvider.hpp"
#include "haylen/lua/core/ScriptedStageHooksProvider.hpp"
#include "haylen/lua/core/ScriptedTypesProvider.hpp"
#include "haylen/lua/debug/ScriptedConsoleCommandsProvider.hpp"
#include "haylen/lua/debug/ScriptedConsoleProvider.hpp"
#include "haylen/lua/debug/ScriptedDrawingsProvider.hpp"
#include "haylen/lua/debug/ScriptedInspectorProvider.hpp"
#include "haylen/lua/debug/ScriptedMonitorsProvider.hpp"
#include "haylen/lua/debug/ScriptedStatisticsProvider.hpp"
#include "haylen/lua/debug/ScriptedWindowsProvider.hpp"
#include "haylen/lua/input/ScriptedActionMapsProvider.hpp"
#include "haylen/lua/input/ScriptedFiltersProvider.hpp"
#include "haylen/lua/input/ScriptedGamepadMappingsProvider.hpp"
#include "haylen/lua/input/ScriptedGlyphSetsProvider.hpp"
#include "haylen/lua/input/ScriptedPlaybacksProvider.hpp"
#include "haylen/lua/input/ScriptedRecognizersProvider.hpp"
#include "haylen/lua/input/ScriptedRecordingsProvider.hpp"
#include "haylen/lua/input/ScriptedSettingsProvider.hpp"
#include "haylen/lua/input/ScriptedUsersProvider.hpp"
#include "haylen/lua/localization/ScriptedCatalogSourcesProvider.hpp"
#include "haylen/lua/localization/ScriptedCatalogsProvider.hpp"
#include "haylen/lua/localization/ScriptedFormatterProvider.hpp"
#include "haylen/lua/localization/ScriptedPluralRulesProvider.hpp"
#include "haylen/lua/net/ScriptedAuthenticatorsProvider.hpp"
#include "haylen/lua/net/ScriptedConnectTokensProvider.hpp"
#include "haylen/lua/net/ScriptedHttpInterceptorsProvider.hpp"
#include "haylen/lua/net/ScriptedHttpProvider.hpp"
#include "haylen/lua/net/ScriptedLobbiesProvider.hpp"
#include "haylen/lua/net/ScriptedMatchmakersProvider.hpp"
#include "haylen/lua/net/ScriptedPeersProvider.hpp"
#include "haylen/lua/net/ScriptedSessionsProvider.hpp"
#include "haylen/lua/net/ScriptedSocketsProvider.hpp"
#include "haylen/lua/net/ScriptedTransportsProvider.hpp"
#include "haylen/lua/nodes/ScriptedComponentTypesProvider.hpp"
#include "haylen/lua/platform/ScriptedAccessibilityProvider.hpp"
#include "haylen/lua/platform/ScriptedAppOutputsProvider.hpp"
#include "haylen/lua/platform/ScriptedBackgroundAudioProvider.hpp"
#include "haylen/lua/platform/ScriptedBridgeHandlersProvider.hpp"
#include "haylen/lua/platform/ScriptedBridgeProvider.hpp"
#include "haylen/lua/platform/ScriptedClipboardProvider.hpp"
#include "haylen/lua/platform/ScriptedCrashReportsProvider.hpp"
#include "haylen/lua/platform/ScriptedDesktopProvider.hpp"
#include "haylen/lua/platform/ScriptedDeviceScreenProvider.hpp"
#include "haylen/lua/platform/ScriptedDisplaysProvider.hpp"
#include "haylen/lua/platform/ScriptedGamepadsProvider.hpp"
#include "haylen/lua/platform/ScriptedNativeCallsProvider.hpp"
#include "haylen/lua/platform/ScriptedNativeViewMakersProvider.hpp"
#include "haylen/lua/platform/ScriptedNativeViewsProvider.hpp"
#include "haylen/lua/platform/ScriptedNetworkProvider.hpp"
#include "haylen/lua/platform/ScriptedOutputsProvider.hpp"
#include "haylen/lua/platform/ScriptedPeerConnectionsProvider.hpp"
#include "haylen/lua/platform/ScriptedSafeAreaProvider.hpp"
#include "haylen/lua/platform/ScriptedScreenOpenersProvider.hpp"
#include "haylen/lua/platform/ScriptedScreensProvider.hpp"
#include "haylen/lua/platform/ScriptedSocketsProvider.hpp"
#include "haylen/lua/platform/ScriptedSystemDisplaysProvider.hpp"
#include "haylen/lua/platform/ScriptedTextInputProvider.hpp"
#include "haylen/lua/platform/ScriptedWebSocketsProvider.hpp"
#include "haylen/lua/platform/ScriptedWebTransportsProvider.hpp"
#include "haylen/lua/platform/ScriptedWindowProvider.hpp"
#include "haylen/lua/platform/ScriptedWindowSizeProvider.hpp"
#include "haylen/lua/scenes/ScriptedEffectsProvider.hpp"
#include "haylen/lua/scenes/ScriptedSceneTypesProvider.hpp"
#include "haylen/lua/scenes/ScriptedScenesProvider.hpp"
#include "haylen/lua/storage/ScriptedCloudSavesProvider.hpp"
#include "haylen/lua/storage/ScriptedFilesProvider.hpp"
#include "haylen/lua/storage/ScriptedPreferencesProvider.hpp"
#include "haylen/lua/storage/ScriptedResumeStoreProvider.hpp"
#include "haylen/lua/storage/ScriptedSaveBackendsProvider.hpp"
#include "haylen/lua/storage/ScriptedSaveSlotsProvider.hpp"
#include "haylen/lua/storage/ScriptedSettingsSectionsProvider.hpp"
#include "haylen/lua/storage/ScriptedSharedContainerProvider.hpp"
#include "haylen/lua/text/ScriptedLanguageSegmentersProvider.hpp"
#include "haylen/lua/timers/ScriptedTimersProvider.hpp"
#include "haylen/lua/tweens/ScriptedEasingsProvider.hpp"
#include "haylen/lua/tweens/ScriptedInterpolatorsProvider.hpp"
#include "haylen/lua/tweens/ScriptedMotionsProvider.hpp"
#include "haylen/lua/tweens/ScriptedTweensProvider.hpp"
#include "haylen/lua/ui/ScriptedAccessibilityProvidersProvider.hpp"
#include "haylen/lua/ui/ScriptedComponentKindsProvider.hpp"
#include "haylen/lua/ui/ScriptedFilePreviewsProvider.hpp"
#include "haylen/lua/ui/ScriptedGuisProvider.hpp"
#include "haylen/lua/ui/ScriptedLanguageProvidersProvider.hpp"
#include "haylen/lua/ui/ScriptedLayersProvider.hpp"
#include "haylen/lua/ui/ScriptedMessageStylesProvider.hpp"
#include "haylen/lua/ui/ScriptedNavigationEffectsProvider.hpp"
#include "haylen/lua/ui/ScriptedNavigationProvider.hpp"
#include "haylen/lua/ui/ScriptedPresentationStylesProvider.hpp"
#include "haylen/lua/ui/ScriptedPropertyEditorsProvider.hpp"
#include "haylen/lua/ui/ScriptedRoutersProvider.hpp"
#include "haylen/lua/ui/ScriptedSurfacesProvider.hpp"
#include "haylen/lua/ui/ScriptedTextInputSessionsProvider.hpp"
#include "haylen/lua/ui/ScriptedThemesProvider.hpp"
#include "haylen/lua/viewport/ScriptedViewportProvider.hpp"
#include "haylen/lua/xr/ScriptedExtensionsProvider.hpp"
#include "haylen/lua/xr/ScriptedRuntimesProvider.hpp"
#include "haylen/lua/xr/ScriptedSystemRuntimeProvider.hpp"

namespace haylen::lua {

// The providers that the Lua part of a plugin gives for the services of the contract that its `plugin.json` declares, by the names of the services, and the reason that Lua cannot provide each other service.
class ScriptedProviders final {
  public:
    // Makes the provider of a service, or null when Lua cannot provide it or the contract describes no service of the name.
    [[nodiscard]] static std::unique_ptr<ScriptedProvider> create(std::string_view service) {
        if (service == "haylen.ai.InfluenceMaps") {
            return std::make_unique<haylen::lua::ai::ScriptedInfluenceMapsProvider>();
        }
        if (service == "haylen.ai.Perceptions") {
            return std::make_unique<haylen::lua::ai::ScriptedPerceptionsProvider>();
        }
        if (service == "haylen.ai.BehaviorNodes") {
            return std::make_unique<haylen::lua::ai::ScriptedBehaviorNodesProvider>();
        }
        if (service == "haylen.ai.CurveShapes") {
            return std::make_unique<haylen::lua::ai::ScriptedCurveShapesProvider>();
        }
        if (service == "haylen.ai.BehaviorTrees") {
            return std::make_unique<haylen::lua::ai::ScriptedBehaviorTreesProvider>();
        }
        if (service == "haylen.ai.StateMachines") {
            return std::make_unique<haylen::lua::ai::ScriptedStateMachinesProvider>();
        }
        if (service == "haylen.ai.UtilitySelectors") {
            return std::make_unique<haylen::lua::ai::ScriptedUtilitySelectorsProvider>();
        }
        if (service == "haylen.animation.Tracks") {
            return std::make_unique<haylen::lua::animation::ScriptedTracksProvider>();
        }
        if (service == "haylen.animation.BlendNodes") {
            return std::make_unique<haylen::lua::animation::ScriptedBlendNodesProvider>();
        }
        if (service == "haylen.animation2d.SkeletonModifiers2D") {
            return std::make_unique<haylen::lua::animation2d::ScriptedSkeletonModifiers2DProvider>();
        }
        if (service == "haylen.animation3d.SkeletonModifiers3D") {
            return std::make_unique<haylen::lua::animation3d::ScriptedSkeletonModifiers3DProvider>();
        }
        if (service == "haylen.audio.Session") {
            return std::make_unique<haylen::lua::audio::ScriptedSessionProvider>();
        }
        if (service == "haylen.audio.Input") {
            return std::make_unique<haylen::lua::audio::ScriptedInputProvider>();
        }
        if (service == "haylen.content.Downloads") {
            return std::make_unique<haylen::lua::content::ScriptedDownloadsProvider>();
        }
        if (service == "haylen.conversation.Conversations") {
            return std::make_unique<haylen::lua::conversation::ScriptedConversationsProvider>();
        }
        if (service == "haylen.conversation.Functions") {
            return std::make_unique<haylen::lua::conversation::ScriptedFunctionsProvider>();
        }
        if (service == "haylen.conversation.StepTypes") {
            return std::make_unique<haylen::lua::conversation::ScriptedStepTypesProvider>();
        }
        if (service == "haylen.core.Plugins") {
            return std::make_unique<haylen::lua::core::ScriptedPluginsProvider>();
        }
        if (service == "haylen.core.AppConfig") {
            return std::make_unique<haylen::lua::core::ScriptedAppConfigProvider>();
        }
        if (service == "haylen.core.Types") {
            return std::make_unique<haylen::lua::core::ScriptedTypesProvider>();
        }
        if (service == "haylen.core.Events") {
            return std::make_unique<haylen::lua::core::ScriptedEventsProvider>();
        }
        if (service == "haylen.core.Profiler") {
            return std::make_unique<haylen::lua::core::ScriptedProfilerProvider>();
        }
        if (service == "haylen.core.Snapshots") {
            return std::make_unique<haylen::lua::core::ScriptedSnapshotsProvider>();
        }
        if (service == "haylen.core.StageHooks") {
            return std::make_unique<haylen::lua::core::ScriptedStageHooksProvider>();
        }
        if (service == "haylen.debug.Drawings") {
            return std::make_unique<haylen::lua::debug::ScriptedDrawingsProvider>();
        }
        if (service == "haylen.debug.Monitors") {
            return std::make_unique<haylen::lua::debug::ScriptedMonitorsProvider>();
        }
        if (service == "haylen.debug.ConsoleCommands") {
            return std::make_unique<haylen::lua::debug::ScriptedConsoleCommandsProvider>();
        }
        if (service == "haylen.debug.Statistics") {
            return std::make_unique<haylen::lua::debug::ScriptedStatisticsProvider>();
        }
        if (service == "haylen.debug.Console") {
            return std::make_unique<haylen::lua::debug::ScriptedConsoleProvider>();
        }
        if (service == "haylen.debug.Inspector") {
            return std::make_unique<haylen::lua::debug::ScriptedInspectorProvider>();
        }
        if (service == "haylen.debug.Windows") {
            return std::make_unique<haylen::lua::debug::ScriptedWindowsProvider>();
        }
        if (service == "haylen.gltf.Extensions3D") {
            return std::make_unique<haylen::lua::gltf::ScriptedExtensions3DProvider>();
        }
        if (service == "haylen.graphics3d.BehaviorOperations3D") {
            return std::make_unique<haylen::lua::graphics3d::ScriptedBehaviorOperations3DProvider>();
        }
        if (service == "haylen.graphics3d.CameraControls3D") {
            return std::make_unique<haylen::lua::graphics3d::ScriptedCameraControls3DProvider>();
        }
        if (service == "haylen.graphics3d.GuiPanels3D") {
            return std::make_unique<haylen::lua::graphics3d::ScriptedGuiPanels3DProvider>();
        }
        if (service == "haylen.graphics3d.PickSources3D") {
            return std::make_unique<haylen::lua::graphics3d::ScriptedPickSources3DProvider>();
        }
        if (service == "haylen.input.Filters") {
            return std::make_unique<haylen::lua::input::ScriptedFiltersProvider>();
        }
        if (service == "haylen.input.ActionMaps") {
            return std::make_unique<haylen::lua::input::ScriptedActionMapsProvider>();
        }
        if (service == "haylen.input.Recordings") {
            return std::make_unique<haylen::lua::input::ScriptedRecordingsProvider>();
        }
        if (service == "haylen.input.Playbacks") {
            return std::make_unique<haylen::lua::input::ScriptedPlaybacksProvider>();
        }
        if (service == "haylen.input.Users") {
            return std::make_unique<haylen::lua::input::ScriptedUsersProvider>();
        }
        if (service == "haylen.input.Recognizers") {
            return std::make_unique<haylen::lua::input::ScriptedRecognizersProvider>();
        }
        if (service == "haylen.input.GamepadMappings") {
            return std::make_unique<haylen::lua::input::ScriptedGamepadMappingsProvider>();
        }
        if (service == "haylen.input.GlyphSets") {
            return std::make_unique<haylen::lua::input::ScriptedGlyphSetsProvider>();
        }
        if (service == "haylen.input.Settings") {
            return std::make_unique<haylen::lua::input::ScriptedSettingsProvider>();
        }
        if (service == "haylen.localization.Catalogs") {
            return std::make_unique<haylen::lua::localization::ScriptedCatalogsProvider>();
        }
        if (service == "haylen.localization.CatalogSources") {
            return std::make_unique<haylen::lua::localization::ScriptedCatalogSourcesProvider>();
        }
        if (service == "haylen.localization.PluralRules") {
            return std::make_unique<haylen::lua::localization::ScriptedPluralRulesProvider>();
        }
        if (service == "haylen.localization.Formatter") {
            return std::make_unique<haylen::lua::localization::ScriptedFormatterProvider>();
        }
        if (service == "haylen.lua.Services") {
            return std::make_unique<haylen::lua::ScriptedServicesProvider>();
        }
        if (service == "haylen.net.Sockets") {
            return std::make_unique<haylen::lua::net::ScriptedSocketsProvider>();
        }
        if (service == "haylen.net.Transports") {
            return std::make_unique<haylen::lua::net::ScriptedTransportsProvider>();
        }
        if (service == "haylen.net.Sessions") {
            return std::make_unique<haylen::lua::net::ScriptedSessionsProvider>();
        }
        if (service == "haylen.net.ConnectTokens") {
            return std::make_unique<haylen::lua::net::ScriptedConnectTokensProvider>();
        }
        if (service == "haylen.net.Lobbies") {
            return std::make_unique<haylen::lua::net::ScriptedLobbiesProvider>();
        }
        if (service == "haylen.net.Peers") {
            return std::make_unique<haylen::lua::net::ScriptedPeersProvider>();
        }
        if (service == "haylen.net.Matchmakers") {
            return std::make_unique<haylen::lua::net::ScriptedMatchmakersProvider>();
        }
        if (service == "haylen.net.Authenticators") {
            return std::make_unique<haylen::lua::net::ScriptedAuthenticatorsProvider>();
        }
        if (service == "haylen.net.Http") {
            return std::make_unique<haylen::lua::net::ScriptedHttpProvider>();
        }
        if (service == "haylen.net.HttpInterceptors") {
            return std::make_unique<haylen::lua::net::ScriptedHttpInterceptorsProvider>();
        }
        if (service == "haylen.nodes.ComponentTypes") {
            return std::make_unique<haylen::lua::nodes::ScriptedComponentTypesProvider>();
        }
        if (service == "haylen.particles2d.Modules2D") {
            return std::make_unique<haylen::lua::particles2d::ScriptedModules2DProvider>();
        }
        if (service == "haylen.particles3d.Modules3D") {
            return std::make_unique<haylen::lua::particles3d::ScriptedModules3DProvider>();
        }
        if (service == "haylen.platform.Accessibility") {
            return std::make_unique<haylen::lua::platform::ScriptedAccessibilityProvider>();
        }
        if (service == "haylen.platform.BackgroundAudio") {
            return std::make_unique<haylen::lua::platform::ScriptedBackgroundAudioProvider>();
        }
        if (service == "haylen.platform.Network") {
            return std::make_unique<haylen::lua::platform::ScriptedNetworkProvider>();
        }
        if (service == "haylen.platform.WebSockets") {
            return std::make_unique<haylen::lua::platform::ScriptedWebSocketsProvider>();
        }
        if (service == "haylen.platform.PeerConnections") {
            return std::make_unique<haylen::lua::platform::ScriptedPeerConnectionsProvider>();
        }
        if (service == "haylen.platform.WebTransports") {
            return std::make_unique<haylen::lua::platform::ScriptedWebTransportsProvider>();
        }
        if (service == "haylen.platform.NativeViews") {
            return std::make_unique<haylen::lua::platform::ScriptedNativeViewsProvider>();
        }
        if (service == "haylen.platform.WindowSize") {
            return std::make_unique<haylen::lua::platform::ScriptedWindowSizeProvider>();
        }
        if (service == "haylen.platform.CrashReports") {
            return std::make_unique<haylen::lua::platform::ScriptedCrashReportsProvider>();
        }
        if (service == "haylen.platform.Displays") {
            return std::make_unique<haylen::lua::platform::ScriptedDisplaysProvider>();
        }
        if (service == "haylen.platform.NativeViewMakers") {
            return std::make_unique<haylen::lua::platform::ScriptedNativeViewMakersProvider>();
        }
        if (service == "haylen.platform.NativeCalls") {
            return std::make_unique<haylen::lua::platform::ScriptedNativeCallsProvider>();
        }
        if (service == "haylen.platform.Screens") {
            return std::make_unique<haylen::lua::platform::ScriptedScreensProvider>();
        }
        if (service == "haylen.platform.Bridge") {
            return std::make_unique<haylen::lua::platform::ScriptedBridgeProvider>();
        }
        if (service == "haylen.platform.BridgeHandlers") {
            return std::make_unique<haylen::lua::platform::ScriptedBridgeHandlersProvider>();
        }
        if (service == "haylen.platform.ScreenOpeners") {
            return std::make_unique<haylen::lua::platform::ScriptedScreenOpenersProvider>();
        }
        if (service == "haylen.platform.SystemDisplays") {
            return std::make_unique<haylen::lua::platform::ScriptedSystemDisplaysProvider>();
        }
        if (service == "haylen.platform.DeviceScreen") {
            return std::make_unique<haylen::lua::platform::ScriptedDeviceScreenProvider>();
        }
        if (service == "haylen.platform.Desktop") {
            return std::make_unique<haylen::lua::platform::ScriptedDesktopProvider>();
        }
        if (service == "haylen.platform.Clipboard") {
            return std::make_unique<haylen::lua::platform::ScriptedClipboardProvider>();
        }
        if (service == "haylen.platform.SafeArea") {
            return std::make_unique<haylen::lua::platform::ScriptedSafeAreaProvider>();
        }
        if (service == "haylen.platform.Gamepads") {
            return std::make_unique<haylen::lua::platform::ScriptedGamepadsProvider>();
        }
        if (service == "haylen.platform.TextInput") {
            return std::make_unique<haylen::lua::platform::ScriptedTextInputProvider>();
        }
        if (service == "haylen.platform.Outputs") {
            return std::make_unique<haylen::lua::platform::ScriptedOutputsProvider>();
        }
        if (service == "haylen.platform.AppOutputs") {
            return std::make_unique<haylen::lua::platform::ScriptedAppOutputsProvider>();
        }
        if (service == "haylen.platform.Window") {
            return std::make_unique<haylen::lua::platform::ScriptedWindowProvider>();
        }
        if (service == "haylen.platform.Sockets") {
            return std::make_unique<haylen::lua::platform::ScriptedSocketsProvider>();
        }
        if (service == "haylen.procedural2d.Generators2D") {
            return std::make_unique<haylen::lua::procedural2d::ScriptedGenerators2DProvider>();
        }
        if (service == "haylen.procedural3d.Generators3D") {
            return std::make_unique<haylen::lua::procedural3d::ScriptedGenerators3DProvider>();
        }
        if (service == "haylen.scenes.Scenes") {
            return std::make_unique<haylen::lua::scenes::ScriptedScenesProvider>();
        }
        if (service == "haylen.scenes.SceneTypes") {
            return std::make_unique<haylen::lua::scenes::ScriptedSceneTypesProvider>();
        }
        if (service == "haylen.scenes.Effects") {
            return std::make_unique<haylen::lua::scenes::ScriptedEffectsProvider>();
        }
        if (service == "haylen.spatial2d.Indexes2D") {
            return std::make_unique<haylen::lua::spatial2d::ScriptedIndexes2DProvider>();
        }
        if (service == "haylen.spatial3d.Indexes3D") {
            return std::make_unique<haylen::lua::spatial3d::ScriptedIndexes3DProvider>();
        }
        if (service == "haylen.storage.Files") {
            return std::make_unique<haylen::lua::storage::ScriptedFilesProvider>();
        }
        if (service == "haylen.storage.SaveSlots") {
            return std::make_unique<haylen::lua::storage::ScriptedSaveSlotsProvider>();
        }
        if (service == "haylen.storage.Preferences") {
            return std::make_unique<haylen::lua::storage::ScriptedPreferencesProvider>();
        }
        if (service == "haylen.storage.SettingsSections") {
            return std::make_unique<haylen::lua::storage::ScriptedSettingsSectionsProvider>();
        }
        if (service == "haylen.storage.ResumeStore") {
            return std::make_unique<haylen::lua::storage::ScriptedResumeStoreProvider>();
        }
        if (service == "haylen.storage.SharedContainer") {
            return std::make_unique<haylen::lua::storage::ScriptedSharedContainerProvider>();
        }
        if (service == "haylen.storage.SaveBackends") {
            return std::make_unique<haylen::lua::storage::ScriptedSaveBackendsProvider>();
        }
        if (service == "haylen.storage.CloudSaves") {
            return std::make_unique<haylen::lua::storage::ScriptedCloudSavesProvider>();
        }
        if (service == "haylen.text.LanguageSegmenters") {
            return std::make_unique<haylen::lua::text::ScriptedLanguageSegmentersProvider>();
        }
        if (service == "haylen.tiled.Maps2D") {
            return std::make_unique<haylen::lua::tiled::ScriptedMaps2DProvider>();
        }
        if (service == "haylen.timers.Timers") {
            return std::make_unique<haylen::lua::timers::ScriptedTimersProvider>();
        }
        if (service == "haylen.tweens.Tweens") {
            return std::make_unique<haylen::lua::tweens::ScriptedTweensProvider>();
        }
        if (service == "haylen.tweens.Easings") {
            return std::make_unique<haylen::lua::tweens::ScriptedEasingsProvider>();
        }
        if (service == "haylen.tweens.Interpolators") {
            return std::make_unique<haylen::lua::tweens::ScriptedInterpolatorsProvider>();
        }
        if (service == "haylen.tweens.Motions") {
            return std::make_unique<haylen::lua::tweens::ScriptedMotionsProvider>();
        }
        if (service == "haylen.ui.Guis") {
            return std::make_unique<haylen::lua::ui::ScriptedGuisProvider>();
        }
        if (service == "haylen.ui.Surfaces") {
            return std::make_unique<haylen::lua::ui::ScriptedSurfacesProvider>();
        }
        if (service == "haylen.ui.Themes") {
            return std::make_unique<haylen::lua::ui::ScriptedThemesProvider>();
        }
        if (service == "haylen.ui.Navigation") {
            return std::make_unique<haylen::lua::ui::ScriptedNavigationProvider>();
        }
        if (service == "haylen.ui.Routers") {
            return std::make_unique<haylen::lua::ui::ScriptedRoutersProvider>();
        }
        if (service == "haylen.ui.NavigationEffects") {
            return std::make_unique<haylen::lua::ui::ScriptedNavigationEffectsProvider>();
        }
        if (service == "haylen.ui.PresentationStyles") {
            return std::make_unique<haylen::lua::ui::ScriptedPresentationStylesProvider>();
        }
        if (service == "haylen.ui.MessageStyles") {
            return std::make_unique<haylen::lua::ui::ScriptedMessageStylesProvider>();
        }
        if (service == "haylen.ui.ComponentKinds") {
            return std::make_unique<haylen::lua::ui::ScriptedComponentKindsProvider>();
        }
        if (service == "haylen.ui.FilePreviews") {
            return std::make_unique<haylen::lua::ui::ScriptedFilePreviewsProvider>();
        }
        if (service == "haylen.ui.Layers") {
            return std::make_unique<haylen::lua::ui::ScriptedLayersProvider>();
        }
        if (service == "haylen.ui.AccessibilityProviders") {
            return std::make_unique<haylen::lua::ui::ScriptedAccessibilityProvidersProvider>();
        }
        if (service == "haylen.ui.PropertyEditors") {
            return std::make_unique<haylen::lua::ui::ScriptedPropertyEditorsProvider>();
        }
        if (service == "haylen.ui.TextInputSessions") {
            return std::make_unique<haylen::lua::ui::ScriptedTextInputSessionsProvider>();
        }
        if (service == "haylen.ui.LanguageProviders") {
            return std::make_unique<haylen::lua::ui::ScriptedLanguageProvidersProvider>();
        }
        if (service == "haylen.viewport.Viewport") {
            return std::make_unique<haylen::lua::viewport::ScriptedViewportProvider>();
        }
        if (service == "haylen.xr.Runtimes") {
            return std::make_unique<haylen::lua::xr::ScriptedRuntimesProvider>();
        }
        if (service == "haylen.xr.Extensions") {
            return std::make_unique<haylen::lua::xr::ScriptedExtensionsProvider>();
        }
        if (service == "haylen.xr.SystemRuntime") {
            return std::make_unique<haylen::lua::xr::ScriptedSystemRuntimeProvider>();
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
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 160> kRefusals{{
        {"haylen.animation.StateGraphs", "The service \"haylen.animation.StateGraphs\" stays out of Lua. Scripts make graphs with `animation.newStateGraph` of `haylen.animation`. Provide it from the engine part of the plugin."}, {"haylen.animation.StateGraphPlayers", "The service \"haylen.animation.StateGraphPlayers\" stays out of Lua. Scripts make players with `graph:newPlayer` of a `StateGraph` of `haylen.animation`, which offer the same functions. Provide it from the engine part of the plugin."}, {"haylen.animation2d.Animators2D", "The service \"haylen.animation2d.Animators2D\" stays out of Lua. A script holds the animator itself, the `Animator2D` that `animation2d.animator` of `haylen.animation2d` returns, which offers the same functions. Provide it from the engine part of the plugin."}, {"haylen.animation2d.Skeletons2D", "The service \"haylen.animation2d.Skeletons2D\" stays out of Lua. Scripts make skeletons with `animation2d.newSkeleton` of `haylen.animation2d` and load those of files with `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.animation2d.SpriteAtlases2D", "The service \"haylen.animation2d.SpriteAtlases2D\" stays out of Lua. Scripts pack atlases with `animation2d.newAtlasBuilder` of `haylen.animation2d` and load those of files with `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.animation2d.SpriteAnimators2D", "The service \"haylen.animation2d.SpriteAnimators2D\" stays out of Lua. Scripts make sprite animators with `animation2d.newSpriteAnimator` of `haylen.animation2d`. Provide it from the engine part of the plugin."}, {"haylen.animation3d.Animators3D", "The service \"haylen.animation3d.Animators3D\" stays out of Lua. A script holds the animator itself, the `Animator3D` that `animation3d.animator` of `haylen.animation3d` returns, which offers the same functions. Provide it from the engine part of the plugin."}, {"haylen.animation3d.Skeletons3D", "The service \"haylen.animation3d.Skeletons3D\" stays out of Lua. Scripts make skeletons with `animation3d.newSkeleton` of `haylen.animation3d` and take those of models. Provide it from the engine part of the plugin."}, {"haylen.animation3d.Clips3D", "The service \"haylen.animation3d.Clips3D\" stays out of Lua. Scripts make clips with `animation3d.newClip` of `haylen.animation3d` and take those of models. Provide it from the engine part of the plugin."}, {"haylen.animation3d.Timelines3D", "The service \"haylen.animation3d.Timelines3D\" stays out of Lua. Scripts make timelines with `animation3d.newTimeline` of `haylen.animation3d`. Provide it from the engine part of the plugin."}, {"haylen.animation3d.TimelinePlayers3D", "The service \"haylen.animation3d.TimelinePlayers3D\" stays out of Lua. Scripts make players with `animation3d.newTimelinePlayer` of `haylen.animation3d`, which offer the same functions. Provide it from the engine part of the plugin."}, {"haylen.assets.Types", "The service \"haylen.assets.Types\" stays out of Lua. Asset types decode their files on the threads of the workers, where Lua never runs, and scripts add asset types of their own with `assets.addType`. Provide it from the engine part of the plugin."}, {"haylen.assets.Assets", "The service \"haylen.assets.Assets\" stays out of Lua. Scripts load, preload, decode and release assets through `haylen.assets`, whose values hold each asset while a Lua value holds it. Provide it from the engine part of the plugin."}, {"haylen.audio.Mixer", "The service \"haylen.audio.Mixer\" has the function \"getFormat\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.audio.Decoders", "The service \"haylen.audio.Decoders\" stays out of Lua. Decoders read files on the threads of the workers, where Lua never runs, and scripts load the sounds of the formats of plugins as `sound` assets through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.audio.Effects", "The service \"haylen.audio.Effects\" stays out of Lua. A script makes the same effects with `audio.newEffect` of `haylen.audio`, whose objects hold the properties themselves. Provide it from the engine part of the plugin."}, {"haylen.audio.Sounds", "The service \"haylen.audio.Sounds\" stays out of Lua. A script loads the same sounds as assets of the type `sound` through `haylen.assets` and makes others with `audio.newSound` of `haylen.audio`. Provide it from the engine part of the plugin."}, {"haylen.audio.Output", "The service \"haylen.audio.Output\" has the function \"open\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.content.KeyProviders", "The service \"haylen.content.KeyProviders\" stays out of Lua. Content keys never reach Lua, so only plugins of C and C++ add their providers. Provide it from the engine part of the plugin."}, {"haylen.content.PackSources", "The service \"haylen.content.PackSources\" stays out of Lua. Scripts add the sources of packs with `content.addPackSource`. Provide it from the engine part of the plugin."}, {"haylen.content.Stores", "The service \"haylen.content.Stores\" stays out of Lua. The process opens the content store of an app before any engine or Lua runs. Provide it from the engine part of the plugin."}, {"haylen.content.UpdateScreens", "The service \"haylen.content.UpdateScreens\" stays out of Lua. The screen shows before the app starts, so no script of the app runs yet. Provide it from the engine part of the plugin."}, {"haylen.content.Transport", "The service \"haylen.content.Transport\" stays out of Lua. The transport downloads the content while the start of the app holds, before any script runs, and every byte of every shard would pass through the Lua state. Provide it from the engine part of the plugin."}, {"haylen.core.App", "The service \"haylen.core.App\" stays out of Lua. Scripts do the same through `haylen.quit`, `haylen.launch`, `haylen.requestRestart`, `haylen.setPaused`, `haylen.setTimeScale` and `haylen.launchArguments`. Provide it from the engine part of the plugin."}, {"haylen.core.Log", "The service \"haylen.core.Log\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Memory", "The service \"haylen.core.Memory\" stays out of Lua. Plugins of C and C++ track the memory that they allocate themselves from any thread, where Lua never runs, and scripts read the memory of every category in `memory.tracked` of `debug.stats`. Provide it from the engine part of the plugin."}, {"haylen.core.Process", "The service \"haylen.core.Process\" stays out of Lua. The process outlives every Lua state that its engines run, and a script ends its own app with `haylen.quit`. Provide it from the engine part of the plugin."}, {"haylen.core.PluginParameters", "The service \"haylen.core.PluginParameters\" stays out of Lua. The Lua of a plugin reads its parameters through the handle that `bridge.plugin` returns. Provide it from the engine part of the plugin."}, {"haylen.core.Lifetimes", "The service \"haylen.core.Lifetimes\" stays out of Lua. Scripts name owners, such as a scene or a node, each of which holds a lifetime of the kernel, so no script handles a lifetime itself. Provide it from the engine part of the plugin."}, {"haylen.core.Jobs", "The service \"haylen.core.Jobs\" stays out of Lua. Lua never runs on the pools of the job system, so scripts spread long work over frames with the coroutines of `haylen.jobs`. Provide it from the engine part of the plugin."}, {"haylen.core.Executor", "The service \"haylen.core.Executor\" stays out of Lua. Lua never runs on the threads of the pools, and the executor serves the process before any script runs. Provide it from the engine part of the plugin."}, {"haylen.core.ErrorScreens", "The service \"haylen.core.ErrorScreens\" stays out of Lua. The screen shows once an error stopped the scripts of the app, so no script draws it. Provide it from the engine part of the plugin."}, {"haylen.core.Frames", "The service \"haylen.core.Frames\" has the function \"getMarker\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.StartHolds", "The service \"haylen.core.StartHolds\" stays out of Lua. The holds of the start of an app end before its Lua runs. Provide it from the engine part of the plugin."}, {"haylen.core.SnapshotStores", "The service \"haylen.core.SnapshotStores\" stays out of Lua. Scripts make snapshots of their own with `snapshots.newSnapshots` of `haylen.snapshots`. Provide it from the engine part of the plugin."}, {"haylen.core.Embedding", "The service \"haylen.core.Embedding\" stays out of Lua. The runtime of a platform drives the player, which makes and replaces the engines that run Lua, and a script launches another app with `haylen.launch`. Provide it from the engine part of the plugin."}, {"haylen.core.BackgroundTasks", "The service \"haylen.core.BackgroundTasks\" has the function \"add\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.core.Applications", "The service \"haylen.core.Applications\" stays out of Lua. A language runtime is a plugin of the process that adds its kind before any app starts, so scripts, which run inside an app of a kind, never add one. Provide it from the engine part of the plugin."}, {"haylen.debug.InspectorRoots", "The service \"haylen.debug.InspectorRoots\" stays out of Lua. Scripts show their values through `debug.watch` under the root `watched`, and a root of a plugin serves the runtimes and plugins of other languages. Provide it from the engine part of the plugin."}, {"haylen.gpu.Device", "The service \"haylen.gpu.Device\" stays out of Lua. Scripts read the graphics API, the capabilities and the capture tool of the device through `graphics.api`, `graphics.capabilities` and `graphics.captureGpuAsync` of `haylen.graphics` and `haylen.debug`, which read the device itself. Provide it from the engine part of the plugin."}, {"haylen.gpu.NativeInterop", "The service \"haylen.gpu.NativeInterop\" stays out of Lua. The objects and the commands of a graphics API are reached only by native code, which no script runs. Provide it from the engine part of the plugin."}, {"haylen.gpu.DeviceRequests", "The service \"haylen.gpu.DeviceRequests\" stays out of Lua. A device starts before any script of the app runs, so only plugins of C and C++ ask for what it needs. Provide it from the engine part of the plugin."}, {"haylen.gpu.Devices", "The service \"haylen.gpu.Devices\" stays out of Lua. A device starts before any script of the app runs and draws every frame, so only plugins of C and C++ make devices, and scripts draw through `haylen.graphics` and the modules of 2D and 3D. Provide it from the engine part of the plugin."}, {"haylen.graphics.FrameSources", "The service \"haylen.graphics.FrameSources\" stays out of Lua. A frame source renders inside the passes of the GPU device, which no script reaches, and scripts draw through the canvases of `haylen.graphics2d` and the views of `haylen.graphics3d`. Provide it from the engine part of the plugin."}, {"haylen.graphics.ImageDecoders", "The service \"haylen.graphics.ImageDecoders\" stays out of Lua. Decoders read files on the threads of the workers, where Lua never runs, and scripts decode the images of every format through `graphics.decodeImage` and load them as `texture` and `image` assets through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.graphics.OutputTaps", "The service \"haylen.graphics.OutputTaps\" stays out of Lua. A tap reads the images of the outputs on the GPU through `haylen.gpu.NativeInterop`, which no script reaches. Provide it from the engine part of the plugin."}, {"haylen.graphics.Presenter", "The service \"haylen.graphics.Presenter\" stays out of Lua. A presenter works on the swapchains and the images of the GPU device, which no script reaches. Provide it from the engine part of the plugin."}, {"haylen.graphics.VectorFormats", "The service \"haylen.graphics.VectorFormats\" stays out of Lua. Formats read files on the threads of the workers, where Lua never runs, and scripts load the vector images of every format as `vectorImage` assets through `haylen.assets` and read them with `graphics.newVectorImage`. Provide it from the engine part of the plugin."}, {"haylen.graphics.Textures", "The service \"haylen.graphics.Textures\" stays out of Lua. Scripts make, change and read textures with `graphics.newTexture`, `texture:update` and `graphics.readTextureAsync`, which reach the device itself. Provide it from the engine part of the plugin."}, {"haylen.graphics.Readbacks", "The service \"haylen.graphics.Readbacks\" stays out of Lua. Scripts read pixels with `graphics.readTextureAsync` and `graphics.readTargetAsync`, whose promises resolve with an image. Provide it from the engine part of the plugin."}, {"haylen.graphics.RenderTargets", "The service \"haylen.graphics.RenderTargets\" stays out of Lua. Scripts make render targets with `graphics.newRenderTarget` and read them with `graphics.readTargetAsync`, which reach the device itself. Provide it from the engine part of the plugin."}, {"haylen.graphics.Videos", "The service \"haylen.graphics.Videos\" stays out of Lua. Scripts do the same through `haylen.video`. Provide it from the engine part of the plugin."}, {"haylen.graphics.VideoDecoders", "The service \"haylen.graphics.VideoDecoders\" stays out of Lua. Decoders of video files open files and decode frames on the threads of the workers, where Lua never runs, and scripts play the videos of every format through `haylen.video`. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.Canvases2D", "The service \"haylen.graphics2d.Canvases2D\" stays out of Lua. Scripts draw through the canvases and the draw functions of `haylen.graphics2d`, which reach the 2D renderer itself and keep their lists in it. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.Drawables2D", "The service \"haylen.graphics2d.Drawables2D\" stays out of Lua. Scripts have no draw lists, and a component type of a script shows the sprites, texts and frames of the nodes that it adds. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.TileMaps2D", "The service \"haylen.graphics2d.TileMaps2D\" stays out of Lua. Scripts draw the maps of `haylen.tiled` with `newTileMapRenderer` of `haylen.graphics2d`. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.PolygonShapes2D", "The service \"haylen.graphics2d.PolygonShapes2D\" stays out of Lua. Scripts make the same shapes with `newPolygon` and `newMorph` of `haylen.graphics2d`, which tweens animate. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.Paths2D", "The service \"haylen.graphics2d.Paths2D\" stays out of Lua. Scripts make paths with `newPath` of `haylen.graphics2d`, which fill and stroke themselves. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.DrawLists2D", "The service \"haylen.graphics2d.DrawLists2D\" stays out of Lua. Scripts draw through the canvases and the draw functions of `haylen.graphics2d`, which reach the 2D renderer itself and keep their lists in it. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.Materials2D", "The service \"haylen.graphics2d.Materials2D\" stays out of Lua. Scripts make materials with `graphics2d.newMaterial` and give them to the draws of `haylen.graphics2d`, which reach the 2D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics2d.AnimatedBatches2D", "The service \"haylen.graphics2d.AnimatedBatches2D\" stays out of Lua. Scripts make animated batches with `animation2d.newAnimatedBatch` of `haylen.animation2d`. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Antialiasings3D", "The service \"haylen.graphics3d.Antialiasings3D\" stays out of Lua. An antialiasing of a plugin records the commands of the graphics API through `haylen.gpu.NativeInterop`, which no script reaches, and scripts pick a method by its name in the `antialiasing` of a camera. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Cameras3D", "The service \"haylen.graphics3d.Cameras3D\" stays out of Lua. Scripts make cameras with `graphics3d.newCamera`, whose properties they set. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Materials3D", "The service \"haylen.graphics3d.Materials3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Meshes3D", "The service \"haylen.graphics3d.Meshes3D\" stays out of Lua. Scripts make meshes with `graphics3d.newMesh`, whose data they fill or make with `graphics3d.newMeshData`, change them with `mesh:updateVertices` and join them with `graphics3d.meshTools`. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Models3D", "The service \"haylen.graphics3d.Models3D\" stays out of Lua. Scripts make models with `graphics3d.newModel` and `graphics3d.newModelAsync` and place them with `model:instantiate`. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Parameters3D", "The service \"haylen.graphics3d.Parameters3D\" stays out of Lua. Scripts set the parameters of the scene with `graphics3d.setParameters` and those of the views with `camera:updateParameters`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Passes3D", "The service \"haylen.graphics3d.Passes3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.PostEffects3D", "The service \"haylen.graphics3d.PostEffects3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.RenderWorlds3D", "The service \"haylen.graphics3d.RenderWorlds3D\" stays out of Lua. Scripts take the render world of a world of nodes with `graphics3d.renderWorld` and fill it with `world:add` and `world:addLight`, or place nodes with components. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.ToneMappings3D", "The service \"haylen.graphics3d.ToneMappings3D\" stays out of Lua. Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.ViewEffects3D", "The service \"haylen.graphics3d.ViewEffects3D\" stays out of Lua. An effect of a plugin records its work on the GPU through `haylen.gpu`, which no script reaches, and scripts make effects of a shader with `graphics3d.newEffectMaterial` and pick an effect by its name in the `effects` of a camera. Provide it from the engine part of the plugin."}, {"haylen.graphics3d.Views3D", "The service \"haylen.graphics3d.Views3D\" stays out of Lua. Scripts draw views with `graphics3d.render`, inside a capture for a render target. Provide it from the engine part of the plugin."}, {"haylen.input.Devices", "The service \"haylen.input.Devices\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.input.Triggers", "The service \"haylen.input.Triggers\" stays out of Lua. A trigger runs for each action that names it in every update of every action map, so it stays native, and scripts read the presses of their actions. Provide it from the engine part of the plugin."}, {"haylen.input.ActionSources", "The service \"haylen.input.ActionSources\" stays out of Lua. Scripts set the values of their actions through the virtual input of `haylen.input`, and a source serves the bindings of a system before any script reads them. Provide it from the engine part of the plugin."}, {"haylen.input.VirtualGamepads", "The service \"haylen.input.VirtualGamepads\" has the function \"write\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.io.Files", "The service \"haylen.io.Files\" stays out of Lua. A file reads from any thread, where Lua never runs, and scripts read the same files through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.io.Mounts", "The service \"haylen.io.Mounts\" stays out of Lua. A mounted package lists and opens its files from any thread, where Lua never runs, and scripts mount a folder or a zip file with `assets.addPackage` and read the files of every mount through `haylen.assets` as files of the package. Provide it from the engine part of the plugin."}, {"haylen.io.FileSystems", "The service \"haylen.io.FileSystems\" stays out of Lua. A file system reads the files of its scheme from any thread, where Lua never runs, and scripts load those files by their addresses through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.lighting2d.Lighting2D", "The service \"haylen.lighting2d.Lighting2D\" stays out of Lua. Scripts hold the tree itself, which `illuminateNodes` of `haylen.lighting2d` takes, and never the keys that the contract names it by. Provide it from the engine part of the plugin."}, {"haylen.lighting3d.LightProbes3D", "The service \"haylen.lighting3d.LightProbes3D\" stays out of Lua. Scripts make probes with `lighting3d.newLightProbes` and give them to a component with `graphics3d.setLightProbeGrid`. Provide it from the engine part of the plugin."}, {"haylen.lighting3d.LightProfiles3D", "The service \"haylen.lighting3d.LightProfiles3D\" stays out of Lua. Scripts make profiles with `lighting3d.newLightProfile` and `lighting3d.newLightProfileFromSamples` or load them as the asset `lightProfile3d`. Provide it from the engine part of the plugin."}, {"haylen.lua.Modules", "The service \"haylen.lua.Modules\" stays out of Lua. Scripts load each module of the registry by its name with `require`, so no module of the engine binds the registry itself. Provide it from the engine part of the plugin."}, {"haylen.lua.Searchers", "The service \"haylen.lua.Searchers\" stays out of Lua. Scripts load the modules that the searchers find with `require`, so no module of the engine binds the registry itself. Provide it from the engine part of the plugin."}, {"haylen.lua.Autoloads", "The service \"haylen.lua.Autoloads\" stays out of Lua. Scripts add autoloads with `haylen.autoload`, which the module `haylen` binds. Provide it from the engine part of the plugin."}, {"haylen.navigation2d.Backends2D", "The service \"haylen.navigation2d.Backends2D\" stays out of Lua. Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation2d.buildNavMesh` and `navigation2d.buildNavMeshAsync`, which take the backend that the key `navigation2d.backend` of `haylen.json` chooses. Provide it from the engine part of the plugin."}, {"haylen.navigation2d.NavMeshes2D", "The service \"haylen.navigation2d.NavMeshes2D\" stays out of Lua. Scripts hold the `NavMesh2D` and the `Crowd2D` themselves, which `haylen.navigation2d` makes, loads and returns. Provide it from the engine part of the plugin."}, {"haylen.navigation2d.Agents2D", "The service \"haylen.navigation2d.Agents2D\" stays out of Lua. A script holds the agent itself, the `Agent2D` that `navigation2d.agent` of `haylen.navigation2d` returns, which offers the same functions. Provide it from the engine part of the plugin."}, {"haylen.navigation3d.Backends3D", "The service \"haylen.navigation3d.Backends3D\" stays out of Lua. Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation3d.buildNavMesh` and `navigation3d.buildNavMeshAsync`, which take the backend that the key `navigation3d.backend` of `haylen.json` chooses. Provide it from the engine part of the plugin."}, {"haylen.navigation3d.NavMeshes3D", "The service \"haylen.navigation3d.NavMeshes3D\" stays out of Lua. Scripts hold the `NavMesh3D` and the `Crowd3D` themselves, which `haylen.navigation3d` makes, loads and finds in the worlds of nodes. Provide it from the engine part of the plugin."}, {"haylen.navigation3d.Agents3D", "The service \"haylen.navigation3d.Agents3D\" stays out of Lua. A script holds the agent itself, the `Agent3D` that `navigation3d.agent` of `haylen.navigation3d` returns, which offers the same functions. Provide it from the engine part of the plugin."}, {"haylen.nodes.Origins3D", "The service \"haylen.nodes.Origins3D\" stays out of Lua. A script reaches the origin of a tree through the tree itself, with `tree.origin`, `tree:shiftOrigin`, `tree:followOrigin`, `tree:toGlobal` and `tree:toLocal` of `haylen.nodes3d`, and hears its moves as the event `originShifted` of `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.nodes.Trees", "The service \"haylen.nodes.Trees\" stays out of Lua. A script holds the tree and its nodes themselves, with `tree:add`, `tree:find`, `node:destroy` and the other members of `haylen.nodes2d` and `haylen.nodes3d`. Provide it from the engine part of the plugin."}, {"haylen.nodes.Worlds", "The service \"haylen.nodes.Worlds\" stays out of Lua. A script makes a world with `nodes.newWorld` of `haylen.nodes` and holds the world itself. Provide it from the engine part of the plugin."}, {"haylen.nodes.Prefabs", "The service \"haylen.nodes.Prefabs\" stays out of Lua. A script builds prefabs with `tree:instantiate` and `tree:instantiateAsync` of `haylen.nodes2d` and `haylen.nodes3d`, which take the prefab itself and answer with the node. Provide it from the engine part of the plugin."}, {"haylen.nodes.PrefabKinds", "The service \"haylen.nodes.PrefabKinds\" stays out of Lua. A kind is an object of `haylen.nodes.PrefabKind`, which stays out of Lua. Provide it from the engine part of the plugin."}, {"haylen.particles2d.Emitters2D", "The service \"haylen.particles2d.Emitters2D\" stays out of Lua. Scripts play an effect with `particles2d.setEffect` and take the emitter or the system that plays with `particles2d.emitter` and `particles2d.system` of `haylen.particles2d`, which offer the same functions. Provide it from the engine part of the plugin."}, {"haylen.particles3d.Cloths3D", "The service \"haylen.particles3d.Cloths3D\" stays out of Lua. Scripts make cloths with `particles3d.newCloth`, whose methods and properties do what these functions do. Provide it from the engine part of the plugin."}, {"haylen.particles3d.Fluids3D", "The service \"haylen.particles3d.Fluids3D\" stays out of Lua. Scripts make liquids with `particles3d.newFluid`, whose methods and properties do what these functions do. Provide it from the engine part of the plugin."}, {"haylen.particles3d.Emitters3D", "The service \"haylen.particles3d.Emitters3D\" stays out of Lua. Scripts play an effect with `particles3d.setEffect` and take the emitter or the system that plays with `particles3d.emitter` and `particles3d.system` of `haylen.particles3d`, which offer the same functions. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Backends2D", "The service \"haylen.physics2d.Backends2D\" stays out of Lua. Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics2d.backends` and choose one with the `backend` option of `physics2d.world`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Bodies2D", "The service \"haylen.physics2d.Bodies2D\" stays out of Lua. Scripts reach the bodies through the `Body2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Characters2D", "The service \"haylen.physics2d.Characters2D\" stays out of Lua. Scripts make their characters with `world:addCharacter` and `world:addRigidCharacter` and reach them through the `Character2D` and `RigidCharacter2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.ForceFields2D", "The service \"haylen.physics2d.ForceFields2D\" stays out of Lua. Scripts add fields with `world:addForceField` and reach them through the `ForceField2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Joints2D", "The service \"haylen.physics2d.Joints2D\" stays out of Lua. Scripts add joints with `world:addJoint` and reach them through the `Joint2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Ragdolls2D", "The service \"haylen.physics2d.Ragdolls2D\" stays out of Lua. Scripts add ragdolls with `world:addRagdoll` and reach them through the `Ragdoll2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Shapes2D", "The service \"haylen.physics2d.Shapes2D\" stays out of Lua. Backends read shapes on the threads of the steps and queries of their worlds, where Lua never runs, and scripts make shapes with the shape options of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.SoundOcclusions2D", "The service \"haylen.physics2d.SoundOcclusions2D\" stays out of Lua. Scripts add occlusions with `world:addSoundOcclusion` and reach them through the `SoundOcclusion2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Vehicles2D", "The service \"haylen.physics2d.Vehicles2D\" stays out of Lua. Scripts add vehicles with `world:addVehicle` and `world:addTopDownVehicle` and reach them through the `Vehicle2D` and `TopDownVehicle2D` objects of `haylen.physics2d`. Provide it from the engine part of the plugin."}, {"haylen.physics2d.Worlds2D", "The service \"haylen.physics2d.Worlds2D\" stays out of Lua. Scripts reach the worlds through `physics2d.world`, add their hooks with `world:addStepHook` and keep their states through `haylen.snapshots`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Backends3D", "The service \"haylen.physics3d.Backends3D\" stays out of Lua. Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics3d.backends` and choose one with the `backend` option of `physics3d.world`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Bodies3D", "The service \"haylen.physics3d.Bodies3D\" stays out of Lua. Scripts reach the bodies through the `Body3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Characters3D", "The service \"haylen.physics3d.Characters3D\" stays out of Lua. Scripts make their characters with `world:addCharacter` and `world:addRigidCharacter` and reach them through the `Character3D` and `RigidCharacter3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.ForceFields3D", "The service \"haylen.physics3d.ForceFields3D\" stays out of Lua. Scripts add fields with `world:addForceField` and reach them through the `ForceField3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Joints3D", "The service \"haylen.physics3d.Joints3D\" stays out of Lua. Scripts add joints with `world:addJoint` and reach them through the `Joint3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Ragdolls3D", "The service \"haylen.physics3d.Ragdolls3D\" stays out of Lua. Scripts add ragdolls with `world:addRagdoll` and reach them through the `Ragdoll3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Shapes3D", "The service \"haylen.physics3d.Shapes3D\" stays out of Lua. Scripts make shapes with the makers of `haylen.physics3d`, such as `physics3d.newSphere`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.SoundOcclusions3D", "The service \"haylen.physics3d.SoundOcclusions3D\" stays out of Lua. Scripts add occlusions with `world:addSoundOcclusion` and reach them through the `SoundOcclusion3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Vehicles3D", "The service \"haylen.physics3d.Vehicles3D\" stays out of Lua. Scripts add vehicles with `world:addWheeledVehicle` and `world:addTrackedVehicle` and reach them through the `WheeledVehicle3D`, `TrackedVehicle3D` and `Vehicle3D` objects of `haylen.physics3d`. Provide it from the engine part of the plugin."}, {"haylen.physics3d.Worlds3D", "The service \"haylen.physics3d.Worlds3D\" stays out of Lua. Scripts reach the worlds through `physics3d.world` and add their hooks with `world:addStepHook`. Provide it from the engine part of the plugin."}, {"haylen.platform.BackgroundHolds", "The service \"haylen.platform.BackgroundHolds\" stays out of Lua. The storage of the engine holds the time in the background for the writes that scripts start through `haylen.storage` and `haylen.preferences`, and Lua runs no frame while the platform suspends the app. Provide it from the engine part of the plugin."}, {"haylen.platform.TurnScreen", "The service \"haylen.platform.TurnScreen\" stays out of Lua. The engine shows the turn screen of the platform by itself while the window of an app of one orientation takes the other shape, and scripts read the orientation and the shape of the window through `haylen.window`. Provide it from the engine part of the plugin."}, {"haylen.platform.StartScreen", "The service \"haylen.platform.StartScreen\" stays out of Lua. The screen shows before the app starts, so no script runs yet, and scripts read their own downloads through `haylen.content`. Provide it from the engine part of the plugin."}, {"haylen.platform.WindowRequests", "The service \"haylen.platform.WindowRequests\" stays out of Lua. Scripts add their requests through the functions `addFullscreen`, `addMouseMode`, `addCursor`, `addOrientationLock`, `addStatusBar`, `addNavigationBar`, `addKeepScreenOn` and `addFrameRate` of `haylen.window`, which reach the same requests of the window with the owners of Lua. Provide it from the engine part of the plugin."}, {"haylen.platform.Links", "The service \"haylen.platform.Links\" stays out of Lua. The runtime of the platform hands the link of a new process to the instance that runs before any script hears it, and scripts hear every link as the event `linkOpened` of `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemFonts", "The service \"haylen.platform.SystemFonts\" stays out of Lua. The fonts of the system are read on the threads of the workers, where Lua never runs, and scripts reach them through the font families of `haylen.text`. Provide it from the engine part of the plugin."}, {"haylen.platform.System", "The service \"haylen.platform.System\" has the function \"getName\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.UserData", "The service \"haylen.platform.UserData\" has the function \"persist\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemState", "The service \"haylen.platform.SystemState\" has the function \"setTheme\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.EventQueue", "The service \"haylen.platform.EventQueue\" stays out of Lua. The runtime of the platform posts the events of the window and of the player from any thread, where Lua never runs, and scripts hear them through `haylen.input`, `haylen.window` and `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.platform.SystemVideoDecoders", "The service \"haylen.platform.SystemVideoDecoders\" has the function \"open\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.AudioRoute", "The service \"haylen.platform.AudioRoute\" has the function \"getChannels\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.AudioSession", "The service \"haylen.platform.AudioSession\" stays out of Lua. The audio plugin applies the session that the requests of `haylen.audio` combine, so no script applies a session to the system itself. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeReplies", "The service \"haylen.platform.NativeReplies\" has the function \"resolve\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.EmbeddedApps", "The service \"haylen.platform.EmbeddedApps\" stays out of Lua. Scripts do the same through `haylen.embedded`. Provide it from the engine part of the plugin."}, {"haylen.platform.HostApp", "The service \"haylen.platform.HostApp\" stays out of Lua. Scripts do the same through `embedded.send` and `embedded.on` of `haylen.embedded`. Provide it from the engine part of the plugin."}, {"haylen.platform.ReloadHandlers", "The service \"haylen.platform.ReloadHandlers\" stays out of Lua. Scripts add their handlers with `hotReload.addHandler`, which reaches hot reload through its C++ API. Provide it from the engine part of the plugin."}, {"haylen.platform.DebugChannel", "The service \"haylen.platform.DebugChannel\" stays out of Lua. The debugger of Lua belongs to the Lua layer, which reaches the development session through its C++ API. Provide it from the engine part of the plugin."}, {"haylen.platform.Streams", "The service \"haylen.platform.Streams\" has the function \"openVideo\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.Covers", "The service \"haylen.platform.Covers\" stays out of Lua. Native UI of plugins covers the app, and scripts hear the cover as the app turns inactive through `haylen.events`. Provide it from the engine part of the plugin."}, {"haylen.platform.DataViews", "The service \"haylen.platform.DataViews\" stays out of Lua. Scripts share the same views through the module `dataview`. Provide it from the engine part of the plugin."}, {"haylen.platform.NativeHandles", "The service \"haylen.platform.NativeHandles\" stays out of Lua. The handles are addresses of objects of the system, which only native code reads, and scripts reach the window through `haylen.window`. Provide it from the engine part of the plugin."}, {"haylen.platform.MainThread", "The service \"haylen.platform.MainThread\" stays out of Lua. Lua runs only on the frame thread, and scripts reach the user interface of the system through the engine and the plugins. Provide it from the engine part of the plugin."}, {"haylen.platform.WindowsMessages", "The service \"haylen.platform.WindowsMessages\" stays out of Lua. A hook answers each message as it arrives on the frame thread, and scripts hear the window through `haylen.window` and the events of the engine. Provide it from the engine part of the plugin."}, {"haylen.platform.Notices", "The service \"haylen.platform.Notices\" has the function \"read\", which any thread may call, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin."}, {"haylen.platform.FrameDriver", "The service \"haylen.platform.FrameDriver\" stays out of Lua. The frames start before any script of the frame runs, and scripts pick their frame rate with `window.frameRate`. Provide it from the engine part of the plugin."}, {"haylen.procedural3d.Booleans3D", "The service \"haylen.procedural3d.Booleans3D\" stays out of Lua. Booleans run on the workers of the task pool, where Lua never runs, and scripts combine meshes with `procedural3d.combine` and `procedural3d.combineAsync`. Provide it from the engine part of the plugin."}, {"haylen.scenes.Views", "The service \"haylen.scenes.Views\" stays out of Lua. The frame of the engine reads the views before the hooks of scripts render them, so no script provides or reads them. Provide it from the engine part of the plugin."}, {"haylen.storage.FileCodec", "The service \"haylen.storage.FileCodec\" stays out of Lua. The storage encodes and decodes its files on the threads of the I/O pool, where Lua never runs. Provide it from the engine part of the plugin."}, {"haylen.terrain3d.Terrains3D", "The service \"haylen.terrain3d.Terrains3D\" stays out of Lua. Scripts make terrains with `terrain3d.newTerrain` and give them to a component with `terrain3d.setTerrain`. Provide it from the engine part of the plugin."}, {"haylen.terrain3d.TileSources3D", "The service \"haylen.terrain3d.TileSources3D\" stays out of Lua. Sources fill tiles on the workers of the task pool, where Lua never runs. Scripts load the tiles of a source with `terrain3d.newStream`, and fill tiles that they read themselves with `tiles:newTile` and `tiles:place`. Provide it from the engine part of the plugin."}, {"haylen.terrain3d.Tilesets3D", "The service \"haylen.terrain3d.Tilesets3D\" stays out of Lua. Scripts make tilesets with `terrain3d.newTileset` and take the one of a map from its property `tileset`. Provide it from the engine part of the plugin."}, {"haylen.terrain3d.TileMaps3D", "The service \"haylen.terrain3d.TileMaps3D\" stays out of Lua. Scripts take the map of a component with `terrain3d.tileMap` and make one with `terrain3d.newTileMap`. Provide it from the engine part of the plugin."}, {"haylen.text.Effects", "The service \"haylen.text.Effects\" stays out of Lua. Scripts add effects with `text.addEffect`, whose functions change the fields of the glyphs in float buffers. Provide it from the engine part of the plugin."}, {"haylen.text.FontFamilies", "The service \"haylen.text.FontFamilies\" stays out of Lua. Scripts add families with `text.addFontFamily`, whose families hold fonts of Lua. Provide it from the engine part of the plugin."}, {"haylen.text.FontFormats", "The service \"haylen.text.FontFormats\" stays out of Lua. Formats read files on the threads of the workers, where Lua never runs, and scripts load the fonts of every format through `haylen.assets`. Provide it from the engine part of the plugin."}, {"haylen.text.Icons", "The service \"haylen.text.Icons\" stays out of Lua. Scripts add icons with `text.addIcon`, whose icons hold textures of Lua. Provide it from the engine part of the plugin."}, {"haylen.text.Shapers", "The service \"haylen.text.Shapers\" stays out of Lua. A shaper reads the tables of a font file for every run of text, which is the work of native code, and scripts change how text splits through `text.addLanguageSegmenter`. Provide it from the engine part of the plugin."}, {"haylen.xr.Sessions", "The service \"haylen.xr.Sessions\" stays out of Lua. A script opens its sessions with `xr.requestSessionAsync` of `haylen.xr` and holds the `XrSession` itself, which offers more than this service. Provide it from the engine part of the plugin."},
    }};
};

} // namespace haylen::lua
