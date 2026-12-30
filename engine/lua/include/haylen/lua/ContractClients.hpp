// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `76b1ad2eb84e76ad3597b24312754e6dd98a3ab546c85b152636b3f8ed8c1531`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/lua/2d/animation/SkeletonModifiers2DClientBinding.hpp"
#include "haylen/lua/2d/particles/Modules2DClientBinding.hpp"
#include "haylen/lua/2d/procedural/Generators2DClientBinding.hpp"
#include "haylen/lua/2d/spatial/Indexes2DClientBinding.hpp"
#include "haylen/lua/2d/tiled/Maps2DClientBinding.hpp"
#include "haylen/lua/3d/animation/SkeletonModifiers3DClientBinding.hpp"
#include "haylen/lua/3d/gltf/Extensions3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/BehaviorCall3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/BehaviorOperation3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/BehaviorOperations3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/CameraControls3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/GuiPanels3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/PickSource3DClientBinding.hpp"
#include "haylen/lua/3d/graphics/PickSources3DClientBinding.hpp"
#include "haylen/lua/3d/particles/Modules3DClientBinding.hpp"
#include "haylen/lua/3d/procedural/Generators3DClientBinding.hpp"
#include "haylen/lua/3d/spatial/Indexes3DClientBinding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ServiceClientBinding.hpp"
#include "haylen/lua/ServicesClientBinding.hpp"
#include "haylen/lua/ai/BehaviorNodesClientBinding.hpp"
#include "haylen/lua/ai/BehaviorTreesClientBinding.hpp"
#include "haylen/lua/ai/CurveShapeClientBinding.hpp"
#include "haylen/lua/ai/CurveShapesClientBinding.hpp"
#include "haylen/lua/ai/InfluenceMapsClientBinding.hpp"
#include "haylen/lua/ai/PerceptionsClientBinding.hpp"
#include "haylen/lua/ai/StateMachinesClientBinding.hpp"
#include "haylen/lua/ai/UtilitySelectorsClientBinding.hpp"
#include "haylen/lua/animation/BlendNodesClientBinding.hpp"
#include "haylen/lua/animation/TracksClientBinding.hpp"
#include "haylen/lua/audio/EffectClientBinding.hpp"
#include "haylen/lua/audio/InputClientBinding.hpp"
#include "haylen/lua/audio/MixClientBinding.hpp"
#include "haylen/lua/audio/MixerClientBinding.hpp"
#include "haylen/lua/audio/OutputClientBinding.hpp"
#include "haylen/lua/audio/PlaybackClientBinding.hpp"
#include "haylen/lua/audio/RecordingClientBinding.hpp"
#include "haylen/lua/audio/SessionClientBinding.hpp"
#include "haylen/lua/audio/SinkClientBinding.hpp"
#include "haylen/lua/audio/SoundClientBinding.hpp"
#include "haylen/lua/audio/SoundStreamClientBinding.hpp"
#include "haylen/lua/audio/TapClientBinding.hpp"
#include "haylen/lua/content/DownloadsClientBinding.hpp"
#include "haylen/lua/conversation/ConversationsClientBinding.hpp"
#include "haylen/lua/conversation/FunctionClientBinding.hpp"
#include "haylen/lua/conversation/FunctionsClientBinding.hpp"
#include "haylen/lua/conversation/StepTypeClientBinding.hpp"
#include "haylen/lua/conversation/StepTypesClientBinding.hpp"
#include "haylen/lua/core/AppConfigClientBinding.hpp"
#include "haylen/lua/core/BackgroundTaskClientBinding.hpp"
#include "haylen/lua/core/BackgroundTasksClientBinding.hpp"
#include "haylen/lua/core/EventsClientBinding.hpp"
#include "haylen/lua/core/FramesClientBinding.hpp"
#include "haylen/lua/core/LogClientBinding.hpp"
#include "haylen/lua/core/PluginsClientBinding.hpp"
#include "haylen/lua/core/ProcessModeSourceClientBinding.hpp"
#include "haylen/lua/core/ProfilerClientBinding.hpp"
#include "haylen/lua/core/SnapshotPartClientBinding.hpp"
#include "haylen/lua/core/SnapshotsClientBinding.hpp"
#include "haylen/lua/core/StageHookClientBinding.hpp"
#include "haylen/lua/core/StageHooksClientBinding.hpp"
#include "haylen/lua/core/TypeAccessorsClientBinding.hpp"
#include "haylen/lua/core/TypesClientBinding.hpp"
#include "haylen/lua/debug/ConsoleClientBinding.hpp"
#include "haylen/lua/debug/ConsoleCommandClientBinding.hpp"
#include "haylen/lua/debug/ConsoleCommandsClientBinding.hpp"
#include "haylen/lua/debug/DebugDrawClientBinding.hpp"
#include "haylen/lua/debug/DrawerClientBinding.hpp"
#include "haylen/lua/debug/DrawingsClientBinding.hpp"
#include "haylen/lua/debug/InspectorClientBinding.hpp"
#include "haylen/lua/debug/MonitorClientBinding.hpp"
#include "haylen/lua/debug/MonitorsClientBinding.hpp"
#include "haylen/lua/debug/StatisticsClientBinding.hpp"
#include "haylen/lua/debug/WindowClientBinding.hpp"
#include "haylen/lua/debug/WindowsClientBinding.hpp"
#include "haylen/lua/input/ActionMapsClientBinding.hpp"
#include "haylen/lua/input/DeviceClientBinding.hpp"
#include "haylen/lua/input/DevicesClientBinding.hpp"
#include "haylen/lua/input/FilterClientBinding.hpp"
#include "haylen/lua/input/FiltersClientBinding.hpp"
#include "haylen/lua/input/GamepadMappingsClientBinding.hpp"
#include "haylen/lua/input/GlyphSetClientBinding.hpp"
#include "haylen/lua/input/GlyphSetsClientBinding.hpp"
#include "haylen/lua/input/PlaybacksClientBinding.hpp"
#include "haylen/lua/input/RecognizerClientBinding.hpp"
#include "haylen/lua/input/RecognizersClientBinding.hpp"
#include "haylen/lua/input/RecordingsClientBinding.hpp"
#include "haylen/lua/input/SettingsClientBinding.hpp"
#include "haylen/lua/input/UsersClientBinding.hpp"
#include "haylen/lua/input/VirtualGamepadClientBinding.hpp"
#include "haylen/lua/input/VirtualGamepadsClientBinding.hpp"
#include "haylen/lua/localization/CatalogSourceClientBinding.hpp"
#include "haylen/lua/localization/CatalogSourcesClientBinding.hpp"
#include "haylen/lua/localization/CatalogsClientBinding.hpp"
#include "haylen/lua/localization/FormatterClientBinding.hpp"
#include "haylen/lua/localization/PluralRuleClientBinding.hpp"
#include "haylen/lua/localization/PluralRulesClientBinding.hpp"
#include "haylen/lua/net/AuthenticatorClientBinding.hpp"
#include "haylen/lua/net/AuthenticatorsClientBinding.hpp"
#include "haylen/lua/net/ConnectTokensClientBinding.hpp"
#include "haylen/lua/net/HttpClientBinding.hpp"
#include "haylen/lua/net/HttpInterceptorClientBinding.hpp"
#include "haylen/lua/net/HttpInterceptorsClientBinding.hpp"
#include "haylen/lua/net/LobbiesClientBinding.hpp"
#include "haylen/lua/net/LobbyClientBinding.hpp"
#include "haylen/lua/net/LobbyConnectionClientBinding.hpp"
#include "haylen/lua/net/LobbyServerClientBinding.hpp"
#include "haylen/lua/net/MatchmakerClientBinding.hpp"
#include "haylen/lua/net/MatchmakersClientBinding.hpp"
#include "haylen/lua/net/PeerClientBinding.hpp"
#include "haylen/lua/net/PeersClientBinding.hpp"
#include "haylen/lua/net/SessionClientBinding.hpp"
#include "haylen/lua/net/SessionsClientBinding.hpp"
#include "haylen/lua/net/SocketClientBinding.hpp"
#include "haylen/lua/net/SocketsClientBinding.hpp"
#include "haylen/lua/net/TransportClientBinding.hpp"
#include "haylen/lua/net/TransportsClientBinding.hpp"
#include "haylen/lua/net/UdpSocketClientBinding.hpp"
#include "haylen/lua/net/WebSocketClientBinding.hpp"
#include "haylen/lua/nodes/ComponentTypesClientBinding.hpp"
#include "haylen/lua/platform/AccessibilityClientBinding.hpp"
#include "haylen/lua/platform/AppOutputsClientBinding.hpp"
#include "haylen/lua/platform/AudioRouteClientBinding.hpp"
#include "haylen/lua/platform/AudioStreamClientBinding.hpp"
#include "haylen/lua/platform/BackgroundAudioClientBinding.hpp"
#include "haylen/lua/platform/BridgeClientBinding.hpp"
#include "haylen/lua/platform/BridgeHandlerClientBinding.hpp"
#include "haylen/lua/platform/BridgeHandlersClientBinding.hpp"
#include "haylen/lua/platform/ClipboardClientBinding.hpp"
#include "haylen/lua/platform/CrashReportsClientBinding.hpp"
#include "haylen/lua/platform/DesktopClientBinding.hpp"
#include "haylen/lua/platform/DeviceScreenClientBinding.hpp"
#include "haylen/lua/platform/DisplaysClientBinding.hpp"
#include "haylen/lua/platform/GamepadsClientBinding.hpp"
#include "haylen/lua/platform/NativeCallsClientBinding.hpp"
#include "haylen/lua/platform/NativeOverlayClientBinding.hpp"
#include "haylen/lua/platform/NativeRepliesClientBinding.hpp"
#include "haylen/lua/platform/NativeViewClientBinding.hpp"
#include "haylen/lua/platform/NativeViewContentClientBinding.hpp"
#include "haylen/lua/platform/NativeViewMakerClientBinding.hpp"
#include "haylen/lua/platform/NativeViewMakersClientBinding.hpp"
#include "haylen/lua/platform/NativeViewsClientBinding.hpp"
#include "haylen/lua/platform/NetworkClientBinding.hpp"
#include "haylen/lua/platform/NoticesClientBinding.hpp"
#include "haylen/lua/platform/OutputsClientBinding.hpp"
#include "haylen/lua/platform/PeerConnectionClientBinding.hpp"
#include "haylen/lua/platform/PeerConnectionsClientBinding.hpp"
#include "haylen/lua/platform/SafeAreaClientBinding.hpp"
#include "haylen/lua/platform/ScreenOpenerClientBinding.hpp"
#include "haylen/lua/platform/ScreenOpenersClientBinding.hpp"
#include "haylen/lua/platform/ScreensClientBinding.hpp"
#include "haylen/lua/platform/SocketConnectionClientBinding.hpp"
#include "haylen/lua/platform/SocketsClientBinding.hpp"
#include "haylen/lua/platform/StreamsClientBinding.hpp"
#include "haylen/lua/platform/SystemClientBinding.hpp"
#include "haylen/lua/platform/SystemDisplaysClientBinding.hpp"
#include "haylen/lua/platform/SystemStateClientBinding.hpp"
#include "haylen/lua/platform/SystemVideoDecodersClientBinding.hpp"
#include "haylen/lua/platform/TextInputClientBinding.hpp"
#include "haylen/lua/platform/UserDataClientBinding.hpp"
#include "haylen/lua/platform/VideoReaderClientBinding.hpp"
#include "haylen/lua/platform/VideoStreamClientBinding.hpp"
#include "haylen/lua/platform/WebSocketConnectionClientBinding.hpp"
#include "haylen/lua/platform/WebSocketsClientBinding.hpp"
#include "haylen/lua/platform/WebTransportConnectionClientBinding.hpp"
#include "haylen/lua/platform/WebTransportsClientBinding.hpp"
#include "haylen/lua/platform/WindowClientBinding.hpp"
#include "haylen/lua/platform/WindowSizeClientBinding.hpp"
#include "haylen/lua/scenes/EffectsClientBinding.hpp"
#include "haylen/lua/scenes/SceneClientBinding.hpp"
#include "haylen/lua/scenes/SceneTypeClientBinding.hpp"
#include "haylen/lua/scenes/SceneTypesClientBinding.hpp"
#include "haylen/lua/scenes/ScenesClientBinding.hpp"
#include "haylen/lua/scenes/TransitionClientBinding.hpp"
#include "haylen/lua/storage/CloudSavesClientBinding.hpp"
#include "haylen/lua/storage/FilesClientBinding.hpp"
#include "haylen/lua/storage/PreferencesClientBinding.hpp"
#include "haylen/lua/storage/ResumeStoreClientBinding.hpp"
#include "haylen/lua/storage/SaveBackendClientBinding.hpp"
#include "haylen/lua/storage/SaveBackendsClientBinding.hpp"
#include "haylen/lua/storage/SaveSlotsClientBinding.hpp"
#include "haylen/lua/storage/SettingsSectionClientBinding.hpp"
#include "haylen/lua/storage/SettingsSectionsClientBinding.hpp"
#include "haylen/lua/storage/SharedContainerClientBinding.hpp"
#include "haylen/lua/text/LanguageSegmenterClientBinding.hpp"
#include "haylen/lua/text/LanguageSegmentersClientBinding.hpp"
#include "haylen/lua/timers/TimersClientBinding.hpp"
#include "haylen/lua/tweens/EasingClientBinding.hpp"
#include "haylen/lua/tweens/EasingsClientBinding.hpp"
#include "haylen/lua/tweens/InterpolatorClientBinding.hpp"
#include "haylen/lua/tweens/InterpolatorsClientBinding.hpp"
#include "haylen/lua/tweens/MotionClientBinding.hpp"
#include "haylen/lua/tweens/MotionFactoryClientBinding.hpp"
#include "haylen/lua/tweens/MotionsClientBinding.hpp"
#include "haylen/lua/tweens/TweenClientBinding.hpp"
#include "haylen/lua/tweens/TweenTrackClientBinding.hpp"
#include "haylen/lua/tweens/TweensClientBinding.hpp"
#include "haylen/lua/ui/AccessibilityElementsClientBinding.hpp"
#include "haylen/lua/ui/AccessibilityProviderClientBinding.hpp"
#include "haylen/lua/ui/AccessibilityProvidersClientBinding.hpp"
#include "haylen/lua/ui/ComponentChildrenClientBinding.hpp"
#include "haylen/lua/ui/ComponentControlClientBinding.hpp"
#include "haylen/lua/ui/ComponentKindClientBinding.hpp"
#include "haylen/lua/ui/ComponentKindsClientBinding.hpp"
#include "haylen/lua/ui/FilePreviewsClientBinding.hpp"
#include "haylen/lua/ui/GuiAnchorClientBinding.hpp"
#include "haylen/lua/ui/GuisClientBinding.hpp"
#include "haylen/lua/ui/LanguageProviderClientBinding.hpp"
#include "haylen/lua/ui/LanguageProvidersClientBinding.hpp"
#include "haylen/lua/ui/LayerClientBinding.hpp"
#include "haylen/lua/ui/LayersClientBinding.hpp"
#include "haylen/lua/ui/MessageStyleClientBinding.hpp"
#include "haylen/lua/ui/MessageStylesClientBinding.hpp"
#include "haylen/lua/ui/NavigationClientBinding.hpp"
#include "haylen/lua/ui/NavigationEffectClientBinding.hpp"
#include "haylen/lua/ui/NavigationEffectsClientBinding.hpp"
#include "haylen/lua/ui/PainterClientBinding.hpp"
#include "haylen/lua/ui/PresentationStyleClientBinding.hpp"
#include "haylen/lua/ui/PresentationStylesClientBinding.hpp"
#include "haylen/lua/ui/PropertyEditorClientBinding.hpp"
#include "haylen/lua/ui/PropertyEditorsClientBinding.hpp"
#include "haylen/lua/ui/RouteScreensClientBinding.hpp"
#include "haylen/lua/ui/RoutersClientBinding.hpp"
#include "haylen/lua/ui/ScreenClientBinding.hpp"
#include "haylen/lua/ui/SurfacesClientBinding.hpp"
#include "haylen/lua/ui/TextInputSessionClientBinding.hpp"
#include "haylen/lua/ui/TextInputSessionsClientBinding.hpp"
#include "haylen/lua/ui/ThemesClientBinding.hpp"
#include "haylen/lua/viewport/ViewportClientBinding.hpp"
#include "haylen/lua/xr/ExtensionClientBinding.hpp"
#include "haylen/lua/xr/ExtensionsClientBinding.hpp"
#include "haylen/lua/xr/RuntimeClientBinding.hpp"
#include "haylen/lua/xr/RuntimesClientBinding.hpp"
#include "haylen/lua/xr/SessionClientBinding.hpp"
#include "haylen/lua/xr/SystemRuntimeClientBinding.hpp"
#include "haylen/lua/xr/TrackingClientBinding.hpp"

namespace haylen::lua {

// The clients of the services and interfaces of the contract for scripts, and what a plugin file gives to contribute to each registry of the contract.
class ContractClients final {
  public:
    // The parameters of the `add` of a registry by their names, which each contribution of a plugin file names as its fields, and the place of the owner, which the plugin fills.
    struct Contribution {
        std::span<const std::string_view> parameters;
        std::size_t owner = 0;
    };

    // Makes the metatable of every client in the Lua state.
    static void install(lua_State* L) {
        ContractValues::installObject(L, haylen::lua::ai::InfluenceMapsClientBinding::kMetatable, haylen::lua::ai::InfluenceMapsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::PerceptionsClientBinding::kMetatable, haylen::lua::ai::PerceptionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::BehaviorNodesClientBinding::kMetatable, haylen::lua::ai::BehaviorNodesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::CurveShapesClientBinding::kMetatable, haylen::lua::ai::CurveShapesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::BehaviorTreesClientBinding::kMetatable, haylen::lua::ai::BehaviorTreesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::StateMachinesClientBinding::kMetatable, haylen::lua::ai::StateMachinesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::UtilitySelectorsClientBinding::kMetatable, haylen::lua::ai::UtilitySelectorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ai::CurveShapeClientBinding::kMetatable, haylen::lua::ai::CurveShapeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::animation::TracksClientBinding::kMetatable, haylen::lua::animation::TracksClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::animation::BlendNodesClientBinding::kMetatable, haylen::lua::animation::BlendNodesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::animation2d::SkeletonModifiers2DClientBinding::kMetatable, haylen::lua::animation2d::SkeletonModifiers2DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::animation3d::SkeletonModifiers3DClientBinding::kMetatable, haylen::lua::animation3d::SkeletonModifiers3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::MixerClientBinding::kMetatable, haylen::lua::audio::MixerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::SessionClientBinding::kMetatable, haylen::lua::audio::SessionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::OutputClientBinding::kMetatable, haylen::lua::audio::OutputClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::InputClientBinding::kMetatable, haylen::lua::audio::InputClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::SoundClientBinding::kMetatable, haylen::lua::audio::SoundClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::SoundStreamClientBinding::kMetatable, haylen::lua::audio::SoundStreamClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::EffectClientBinding::kMetatable, haylen::lua::audio::EffectClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::TapClientBinding::kMetatable, haylen::lua::audio::TapClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::PlaybackClientBinding::kMetatable, haylen::lua::audio::PlaybackClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::MixClientBinding::kMetatable, haylen::lua::audio::MixClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::RecordingClientBinding::kMetatable, haylen::lua::audio::RecordingClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::audio::SinkClientBinding::kMetatable, haylen::lua::audio::SinkClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::content::DownloadsClientBinding::kMetatable, haylen::lua::content::DownloadsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::conversation::ConversationsClientBinding::kMetatable, haylen::lua::conversation::ConversationsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::conversation::FunctionsClientBinding::kMetatable, haylen::lua::conversation::FunctionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::conversation::StepTypesClientBinding::kMetatable, haylen::lua::conversation::StepTypesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::conversation::FunctionClientBinding::kMetatable, haylen::lua::conversation::FunctionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::conversation::StepTypeClientBinding::kMetatable, haylen::lua::conversation::StepTypeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::PluginsClientBinding::kMetatable, haylen::lua::core::PluginsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::AppConfigClientBinding::kMetatable, haylen::lua::core::AppConfigClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::LogClientBinding::kMetatable, haylen::lua::core::LogClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::TypesClientBinding::kMetatable, haylen::lua::core::TypesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::EventsClientBinding::kMetatable, haylen::lua::core::EventsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::FramesClientBinding::kMetatable, haylen::lua::core::FramesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::ProfilerClientBinding::kMetatable, haylen::lua::core::ProfilerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::SnapshotsClientBinding::kMetatable, haylen::lua::core::SnapshotsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::BackgroundTasksClientBinding::kMetatable, haylen::lua::core::BackgroundTasksClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::StageHooksClientBinding::kMetatable, haylen::lua::core::StageHooksClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::TypeAccessorsClientBinding::kMetatable, haylen::lua::core::TypeAccessorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::SnapshotPartClientBinding::kMetatable, haylen::lua::core::SnapshotPartClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::BackgroundTaskClientBinding::kMetatable, haylen::lua::core::BackgroundTaskClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::StageHookClientBinding::kMetatable, haylen::lua::core::StageHookClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::core::ProcessModeSourceClientBinding::kMetatable, haylen::lua::core::ProcessModeSourceClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::DrawingsClientBinding::kMetatable, haylen::lua::debug::DrawingsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::MonitorsClientBinding::kMetatable, haylen::lua::debug::MonitorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::ConsoleCommandsClientBinding::kMetatable, haylen::lua::debug::ConsoleCommandsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::StatisticsClientBinding::kMetatable, haylen::lua::debug::StatisticsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::ConsoleClientBinding::kMetatable, haylen::lua::debug::ConsoleClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::InspectorClientBinding::kMetatable, haylen::lua::debug::InspectorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::WindowsClientBinding::kMetatable, haylen::lua::debug::WindowsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::DebugDrawClientBinding::kMetatable, haylen::lua::debug::DebugDrawClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::DrawerClientBinding::kMetatable, haylen::lua::debug::DrawerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::MonitorClientBinding::kMetatable, haylen::lua::debug::MonitorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::ConsoleCommandClientBinding::kMetatable, haylen::lua::debug::ConsoleCommandClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::debug::WindowClientBinding::kMetatable, haylen::lua::debug::WindowClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::gltf::Extensions3DClientBinding::kMetatable, haylen::lua::gltf::Extensions3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::BehaviorOperations3DClientBinding::kMetatable, haylen::lua::graphics3d::BehaviorOperations3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::CameraControls3DClientBinding::kMetatable, haylen::lua::graphics3d::CameraControls3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::GuiPanels3DClientBinding::kMetatable, haylen::lua::graphics3d::GuiPanels3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::PickSources3DClientBinding::kMetatable, haylen::lua::graphics3d::PickSources3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::BehaviorCall3DClientBinding::kMetatable, haylen::lua::graphics3d::BehaviorCall3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::BehaviorOperation3DClientBinding::kMetatable, haylen::lua::graphics3d::BehaviorOperation3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::graphics3d::PickSource3DClientBinding::kMetatable, haylen::lua::graphics3d::PickSource3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::DevicesClientBinding::kMetatable, haylen::lua::input::DevicesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::FiltersClientBinding::kMetatable, haylen::lua::input::FiltersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::ActionMapsClientBinding::kMetatable, haylen::lua::input::ActionMapsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::RecordingsClientBinding::kMetatable, haylen::lua::input::RecordingsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::PlaybacksClientBinding::kMetatable, haylen::lua::input::PlaybacksClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::UsersClientBinding::kMetatable, haylen::lua::input::UsersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::RecognizersClientBinding::kMetatable, haylen::lua::input::RecognizersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::GamepadMappingsClientBinding::kMetatable, haylen::lua::input::GamepadMappingsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::GlyphSetsClientBinding::kMetatable, haylen::lua::input::GlyphSetsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::VirtualGamepadsClientBinding::kMetatable, haylen::lua::input::VirtualGamepadsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::SettingsClientBinding::kMetatable, haylen::lua::input::SettingsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::DeviceClientBinding::kMetatable, haylen::lua::input::DeviceClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::FilterClientBinding::kMetatable, haylen::lua::input::FilterClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::RecognizerClientBinding::kMetatable, haylen::lua::input::RecognizerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::GlyphSetClientBinding::kMetatable, haylen::lua::input::GlyphSetClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::input::VirtualGamepadClientBinding::kMetatable, haylen::lua::input::VirtualGamepadClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::localization::CatalogsClientBinding::kMetatable, haylen::lua::localization::CatalogsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::localization::CatalogSourcesClientBinding::kMetatable, haylen::lua::localization::CatalogSourcesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::localization::PluralRulesClientBinding::kMetatable, haylen::lua::localization::PluralRulesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::localization::FormatterClientBinding::kMetatable, haylen::lua::localization::FormatterClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::localization::CatalogSourceClientBinding::kMetatable, haylen::lua::localization::CatalogSourceClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::localization::PluralRuleClientBinding::kMetatable, haylen::lua::localization::PluralRuleClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ServicesClientBinding::kMetatable, haylen::lua::ServicesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ServiceClientBinding::kMetatable, haylen::lua::ServiceClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::SocketsClientBinding::kMetatable, haylen::lua::net::SocketsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::TransportsClientBinding::kMetatable, haylen::lua::net::TransportsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::SessionsClientBinding::kMetatable, haylen::lua::net::SessionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::ConnectTokensClientBinding::kMetatable, haylen::lua::net::ConnectTokensClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::LobbiesClientBinding::kMetatable, haylen::lua::net::LobbiesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::PeersClientBinding::kMetatable, haylen::lua::net::PeersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::MatchmakersClientBinding::kMetatable, haylen::lua::net::MatchmakersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::AuthenticatorsClientBinding::kMetatable, haylen::lua::net::AuthenticatorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::HttpClientBinding::kMetatable, haylen::lua::net::HttpClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::HttpInterceptorsClientBinding::kMetatable, haylen::lua::net::HttpInterceptorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::PeerClientBinding::kMetatable, haylen::lua::net::PeerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::SessionClientBinding::kMetatable, haylen::lua::net::SessionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::WebSocketClientBinding::kMetatable, haylen::lua::net::WebSocketClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::SocketClientBinding::kMetatable, haylen::lua::net::SocketClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::UdpSocketClientBinding::kMetatable, haylen::lua::net::UdpSocketClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::TransportClientBinding::kMetatable, haylen::lua::net::TransportClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::LobbyClientBinding::kMetatable, haylen::lua::net::LobbyClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::LobbyConnectionClientBinding::kMetatable, haylen::lua::net::LobbyConnectionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::LobbyServerClientBinding::kMetatable, haylen::lua::net::LobbyServerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::MatchmakerClientBinding::kMetatable, haylen::lua::net::MatchmakerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::AuthenticatorClientBinding::kMetatable, haylen::lua::net::AuthenticatorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::net::HttpInterceptorClientBinding::kMetatable, haylen::lua::net::HttpInterceptorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::nodes::ComponentTypesClientBinding::kMetatable, haylen::lua::nodes::ComponentTypesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::particles2d::Modules2DClientBinding::kMetatable, haylen::lua::particles2d::Modules2DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::particles3d::Modules3DClientBinding::kMetatable, haylen::lua::particles3d::Modules3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::AccessibilityClientBinding::kMetatable, haylen::lua::platform::AccessibilityClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::BackgroundAudioClientBinding::kMetatable, haylen::lua::platform::BackgroundAudioClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NetworkClientBinding::kMetatable, haylen::lua::platform::NetworkClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::WebSocketsClientBinding::kMetatable, haylen::lua::platform::WebSocketsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::PeerConnectionsClientBinding::kMetatable, haylen::lua::platform::PeerConnectionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::WebTransportsClientBinding::kMetatable, haylen::lua::platform::WebTransportsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeViewsClientBinding::kMetatable, haylen::lua::platform::NativeViewsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::WindowSizeClientBinding::kMetatable, haylen::lua::platform::WindowSizeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SystemClientBinding::kMetatable, haylen::lua::platform::SystemClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::UserDataClientBinding::kMetatable, haylen::lua::platform::UserDataClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SystemStateClientBinding::kMetatable, haylen::lua::platform::SystemStateClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::CrashReportsClientBinding::kMetatable, haylen::lua::platform::CrashReportsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::DisplaysClientBinding::kMetatable, haylen::lua::platform::DisplaysClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SystemVideoDecodersClientBinding::kMetatable, haylen::lua::platform::SystemVideoDecodersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::AudioRouteClientBinding::kMetatable, haylen::lua::platform::AudioRouteClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeViewMakersClientBinding::kMetatable, haylen::lua::platform::NativeViewMakersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeCallsClientBinding::kMetatable, haylen::lua::platform::NativeCallsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::ScreensClientBinding::kMetatable, haylen::lua::platform::ScreensClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeRepliesClientBinding::kMetatable, haylen::lua::platform::NativeRepliesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::BridgeClientBinding::kMetatable, haylen::lua::platform::BridgeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::BridgeHandlersClientBinding::kMetatable, haylen::lua::platform::BridgeHandlersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::ScreenOpenersClientBinding::kMetatable, haylen::lua::platform::ScreenOpenersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::StreamsClientBinding::kMetatable, haylen::lua::platform::StreamsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SystemDisplaysClientBinding::kMetatable, haylen::lua::platform::SystemDisplaysClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::DeviceScreenClientBinding::kMetatable, haylen::lua::platform::DeviceScreenClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::DesktopClientBinding::kMetatable, haylen::lua::platform::DesktopClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::ClipboardClientBinding::kMetatable, haylen::lua::platform::ClipboardClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NoticesClientBinding::kMetatable, haylen::lua::platform::NoticesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SafeAreaClientBinding::kMetatable, haylen::lua::platform::SafeAreaClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::GamepadsClientBinding::kMetatable, haylen::lua::platform::GamepadsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::TextInputClientBinding::kMetatable, haylen::lua::platform::TextInputClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::OutputsClientBinding::kMetatable, haylen::lua::platform::OutputsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::AppOutputsClientBinding::kMetatable, haylen::lua::platform::AppOutputsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::WindowClientBinding::kMetatable, haylen::lua::platform::WindowClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SocketsClientBinding::kMetatable, haylen::lua::platform::SocketsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::WebSocketConnectionClientBinding::kMetatable, haylen::lua::platform::WebSocketConnectionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::PeerConnectionClientBinding::kMetatable, haylen::lua::platform::PeerConnectionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::WebTransportConnectionClientBinding::kMetatable, haylen::lua::platform::WebTransportConnectionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeViewClientBinding::kMetatable, haylen::lua::platform::NativeViewClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeOverlayClientBinding::kMetatable, haylen::lua::platform::NativeOverlayClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeViewMakerClientBinding::kMetatable, haylen::lua::platform::NativeViewMakerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::NativeViewContentClientBinding::kMetatable, haylen::lua::platform::NativeViewContentClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::VideoReaderClientBinding::kMetatable, haylen::lua::platform::VideoReaderClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::BridgeHandlerClientBinding::kMetatable, haylen::lua::platform::BridgeHandlerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::ScreenOpenerClientBinding::kMetatable, haylen::lua::platform::ScreenOpenerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::VideoStreamClientBinding::kMetatable, haylen::lua::platform::VideoStreamClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::AudioStreamClientBinding::kMetatable, haylen::lua::platform::AudioStreamClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::platform::SocketConnectionClientBinding::kMetatable, haylen::lua::platform::SocketConnectionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::procedural2d::Generators2DClientBinding::kMetatable, haylen::lua::procedural2d::Generators2DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::procedural3d::Generators3DClientBinding::kMetatable, haylen::lua::procedural3d::Generators3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::scenes::ScenesClientBinding::kMetatable, haylen::lua::scenes::ScenesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::scenes::SceneTypesClientBinding::kMetatable, haylen::lua::scenes::SceneTypesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::scenes::EffectsClientBinding::kMetatable, haylen::lua::scenes::EffectsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::scenes::SceneTypeClientBinding::kMetatable, haylen::lua::scenes::SceneTypeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::scenes::SceneClientBinding::kMetatable, haylen::lua::scenes::SceneClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::scenes::TransitionClientBinding::kMetatable, haylen::lua::scenes::TransitionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::spatial2d::Indexes2DClientBinding::kMetatable, haylen::lua::spatial2d::Indexes2DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::spatial3d::Indexes3DClientBinding::kMetatable, haylen::lua::spatial3d::Indexes3DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::FilesClientBinding::kMetatable, haylen::lua::storage::FilesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::SaveSlotsClientBinding::kMetatable, haylen::lua::storage::SaveSlotsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::PreferencesClientBinding::kMetatable, haylen::lua::storage::PreferencesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::SettingsSectionsClientBinding::kMetatable, haylen::lua::storage::SettingsSectionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::ResumeStoreClientBinding::kMetatable, haylen::lua::storage::ResumeStoreClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::SharedContainerClientBinding::kMetatable, haylen::lua::storage::SharedContainerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::SaveBackendsClientBinding::kMetatable, haylen::lua::storage::SaveBackendsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::CloudSavesClientBinding::kMetatable, haylen::lua::storage::CloudSavesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::SettingsSectionClientBinding::kMetatable, haylen::lua::storage::SettingsSectionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::storage::SaveBackendClientBinding::kMetatable, haylen::lua::storage::SaveBackendClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::text::LanguageSegmentersClientBinding::kMetatable, haylen::lua::text::LanguageSegmentersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::text::LanguageSegmenterClientBinding::kMetatable, haylen::lua::text::LanguageSegmenterClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tiled::Maps2DClientBinding::kMetatable, haylen::lua::tiled::Maps2DClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::timers::TimersClientBinding::kMetatable, haylen::lua::timers::TimersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::TweensClientBinding::kMetatable, haylen::lua::tweens::TweensClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::EasingsClientBinding::kMetatable, haylen::lua::tweens::EasingsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::InterpolatorsClientBinding::kMetatable, haylen::lua::tweens::InterpolatorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::MotionsClientBinding::kMetatable, haylen::lua::tweens::MotionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::TweenClientBinding::kMetatable, haylen::lua::tweens::TweenClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::EasingClientBinding::kMetatable, haylen::lua::tweens::EasingClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::InterpolatorClientBinding::kMetatable, haylen::lua::tweens::InterpolatorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::MotionClientBinding::kMetatable, haylen::lua::tweens::MotionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::MotionFactoryClientBinding::kMetatable, haylen::lua::tweens::MotionFactoryClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::tweens::TweenTrackClientBinding::kMetatable, haylen::lua::tweens::TweenTrackClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::GuisClientBinding::kMetatable, haylen::lua::ui::GuisClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::SurfacesClientBinding::kMetatable, haylen::lua::ui::SurfacesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::ThemesClientBinding::kMetatable, haylen::lua::ui::ThemesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::NavigationClientBinding::kMetatable, haylen::lua::ui::NavigationClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::RoutersClientBinding::kMetatable, haylen::lua::ui::RoutersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::NavigationEffectsClientBinding::kMetatable, haylen::lua::ui::NavigationEffectsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::PresentationStylesClientBinding::kMetatable, haylen::lua::ui::PresentationStylesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::MessageStylesClientBinding::kMetatable, haylen::lua::ui::MessageStylesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::ComponentKindsClientBinding::kMetatable, haylen::lua::ui::ComponentKindsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::FilePreviewsClientBinding::kMetatable, haylen::lua::ui::FilePreviewsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::LayersClientBinding::kMetatable, haylen::lua::ui::LayersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::AccessibilityProvidersClientBinding::kMetatable, haylen::lua::ui::AccessibilityProvidersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::PropertyEditorsClientBinding::kMetatable, haylen::lua::ui::PropertyEditorsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::TextInputSessionsClientBinding::kMetatable, haylen::lua::ui::TextInputSessionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::LanguageProvidersClientBinding::kMetatable, haylen::lua::ui::LanguageProvidersClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::PainterClientBinding::kMetatable, haylen::lua::ui::PainterClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::ComponentKindClientBinding::kMetatable, haylen::lua::ui::ComponentKindClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::ComponentChildrenClientBinding::kMetatable, haylen::lua::ui::ComponentChildrenClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::ComponentControlClientBinding::kMetatable, haylen::lua::ui::ComponentControlClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::ScreenClientBinding::kMetatable, haylen::lua::ui::ScreenClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::RouteScreensClientBinding::kMetatable, haylen::lua::ui::RouteScreensClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::NavigationEffectClientBinding::kMetatable, haylen::lua::ui::NavigationEffectClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::PresentationStyleClientBinding::kMetatable, haylen::lua::ui::PresentationStyleClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::MessageStyleClientBinding::kMetatable, haylen::lua::ui::MessageStyleClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::GuiAnchorClientBinding::kMetatable, haylen::lua::ui::GuiAnchorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::LayerClientBinding::kMetatable, haylen::lua::ui::LayerClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::AccessibilityElementsClientBinding::kMetatable, haylen::lua::ui::AccessibilityElementsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::AccessibilityProviderClientBinding::kMetatable, haylen::lua::ui::AccessibilityProviderClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::PropertyEditorClientBinding::kMetatable, haylen::lua::ui::PropertyEditorClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::TextInputSessionClientBinding::kMetatable, haylen::lua::ui::TextInputSessionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::ui::LanguageProviderClientBinding::kMetatable, haylen::lua::ui::LanguageProviderClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::viewport::ViewportClientBinding::kMetatable, haylen::lua::viewport::ViewportClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::RuntimesClientBinding::kMetatable, haylen::lua::xr::RuntimesClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::ExtensionsClientBinding::kMetatable, haylen::lua::xr::ExtensionsClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::SystemRuntimeClientBinding::kMetatable, haylen::lua::xr::SystemRuntimeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::RuntimeClientBinding::kMetatable, haylen::lua::xr::RuntimeClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::SessionClientBinding::kMetatable, haylen::lua::xr::SessionClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::TrackingClientBinding::kMetatable, haylen::lua::xr::TrackingClientBinding::getMethods());
        ContractValues::installObject(L, haylen::lua::xr::ExtensionClientBinding::kMetatable, haylen::lua::xr::ExtensionClientBinding::getMethods());
    }

    // What a plugin file gives to contribute to the registry of the name, or nothing for a name that is no registry whose `add` takes an owner.
    [[nodiscard]] static std::optional<Contribution> findContribution(std::string_view registry) noexcept {
        if (registry == "haylen.conversation.Functions") {
            return Contribution{.parameters = kConversationFunctions, .owner = 2};
        }
        if (registry == "haylen.conversation.StepTypes") {
            return Contribution{.parameters = kConversationStepTypes, .owner = 2};
        }
        if (registry == "haylen.core.Snapshots") {
            return Contribution{.parameters = kCoreSnapshots, .owner = 2};
        }
        if (registry == "haylen.core.BackgroundTasks") {
            return Contribution{.parameters = kCoreBackgroundTasks, .owner = 2};
        }
        if (registry == "haylen.core.StageHooks") {
            return Contribution{.parameters = kCoreStageHooks, .owner = 3};
        }
        if (registry == "haylen.debug.Drawings") {
            return Contribution{.parameters = kDebugDrawings, .owner = 2};
        }
        if (registry == "haylen.debug.Monitors") {
            return Contribution{.parameters = kDebugMonitors, .owner = 2};
        }
        if (registry == "haylen.debug.ConsoleCommands") {
            return Contribution{.parameters = kDebugConsoleCommands, .owner = 4};
        }
        if (registry == "haylen.debug.Windows") {
            return Contribution{.parameters = kDebugWindows, .owner = 1};
        }
        if (registry == "haylen.graphics3d.BehaviorOperations3D") {
            return Contribution{.parameters = kGraphics3dBehaviorOperations3D, .owner = 3};
        }
        if (registry == "haylen.graphics3d.PickSources3D") {
            return Contribution{.parameters = kGraphics3dPickSources3D, .owner = 2};
        }
        if (registry == "haylen.input.Devices") {
            return Contribution{.parameters = kInputDevices, .owner = 2};
        }
        if (registry == "haylen.input.Filters") {
            return Contribution{.parameters = kInputFilters, .owner = 1};
        }
        if (registry == "haylen.input.Recognizers") {
            return Contribution{.parameters = kInputRecognizers, .owner = 2};
        }
        if (registry == "haylen.input.GlyphSets") {
            return Contribution{.parameters = kInputGlyphSets, .owner = 1};
        }
        if (registry == "haylen.input.VirtualGamepads") {
            return Contribution{.parameters = kInputVirtualGamepads, .owner = 2};
        }
        if (registry == "haylen.localization.CatalogSources") {
            return Contribution{.parameters = kLocalizationCatalogSources, .owner = 2};
        }
        if (registry == "haylen.localization.PluralRules") {
            return Contribution{.parameters = kLocalizationPluralRules, .owner = 2};
        }
        if (registry == "haylen.lua.Services") {
            return Contribution{.parameters = kLuaServices, .owner = 2};
        }
        if (registry == "haylen.net.Transports") {
            return Contribution{.parameters = kNetTransports, .owner = 2};
        }
        if (registry == "haylen.net.Peers") {
            return Contribution{.parameters = kNetPeers, .owner = 2};
        }
        if (registry == "haylen.net.Matchmakers") {
            return Contribution{.parameters = kNetMatchmakers, .owner = 2};
        }
        if (registry == "haylen.net.Authenticators") {
            return Contribution{.parameters = kNetAuthenticators, .owner = 2};
        }
        if (registry == "haylen.net.HttpInterceptors") {
            return Contribution{.parameters = kNetHttpInterceptors, .owner = 2};
        }
        if (registry == "haylen.platform.NativeViewMakers") {
            return Contribution{.parameters = kPlatformNativeViewMakers, .owner = 3};
        }
        if (registry == "haylen.platform.BridgeHandlers") {
            return Contribution{.parameters = kPlatformBridgeHandlers, .owner = 2};
        }
        if (registry == "haylen.platform.ScreenOpeners") {
            return Contribution{.parameters = kPlatformScreenOpeners, .owner = 3};
        }
        if (registry == "haylen.scenes.SceneTypes") {
            return Contribution{.parameters = kScenesSceneTypes, .owner = 2};
        }
        if (registry == "haylen.storage.SettingsSections") {
            return Contribution{.parameters = kStorageSettingsSections, .owner = 2};
        }
        if (registry == "haylen.text.LanguageSegmenters") {
            return Contribution{.parameters = kTextLanguageSegmenters, .owner = 1};
        }
        if (registry == "haylen.tweens.Easings") {
            return Contribution{.parameters = kTweensEasings, .owner = 2};
        }
        if (registry == "haylen.tweens.Interpolators") {
            return Contribution{.parameters = kTweensInterpolators, .owner = 2};
        }
        if (registry == "haylen.tweens.Motions") {
            return Contribution{.parameters = kTweensMotions, .owner = 2};
        }
        if (registry == "haylen.ui.NavigationEffects") {
            return Contribution{.parameters = kUiNavigationEffects, .owner = 2};
        }
        if (registry == "haylen.ui.PresentationStyles") {
            return Contribution{.parameters = kUiPresentationStyles, .owner = 2};
        }
        if (registry == "haylen.ui.MessageStyles") {
            return Contribution{.parameters = kUiMessageStyles, .owner = 2};
        }
        if (registry == "haylen.ui.ComponentKinds") {
            return Contribution{.parameters = kUiComponentKinds, .owner = 3};
        }
        if (registry == "haylen.ui.Layers") {
            return Contribution{.parameters = kUiLayers, .owner = 2};
        }
        if (registry == "haylen.ui.AccessibilityProviders") {
            return Contribution{.parameters = kUiAccessibilityProviders, .owner = 2};
        }
        if (registry == "haylen.ui.PropertyEditors") {
            return Contribution{.parameters = kUiPropertyEditors, .owner = 3};
        }
        if (registry == "haylen.ui.TextInputSessions") {
            return Contribution{.parameters = kUiTextInputSessions, .owner = 2};
        }
        if (registry == "haylen.ui.LanguageProviders") {
            return Contribution{.parameters = kUiLanguageProviders, .owner = 3};
        }
        if (registry == "haylen.xr.Runtimes") {
            return Contribution{.parameters = kXrRuntimes, .owner = 1};
        }
        if (registry == "haylen.xr.Extensions") {
            return Contribution{.parameters = kXrExtensions, .owner = 1};
        }
        return std::nullopt;
    }

  private:
    static constexpr std::array<std::string_view, 3> kConversationFunctions{"name", "function", "owner"};
    static constexpr std::array<std::string_view, 3> kConversationStepTypes{"key", "type", "owner"};
    static constexpr std::array<std::string_view, 3> kCoreSnapshots{"name", "part", "owner"};
    static constexpr std::array<std::string_view, 3> kCoreBackgroundTasks{"task", "description", "owner"};
    static constexpr std::array<std::string_view, 4> kCoreStageHooks{"stage", "placement", "hook", "owner"};
    static constexpr std::array<std::string_view, 3> kDebugDrawings{"name", "drawer", "owner"};
    static constexpr std::array<std::string_view, 3> kDebugMonitors{"name", "monitor", "owner"};
    static constexpr std::array<std::string_view, 5> kDebugConsoleCommands{"name", "help", "parameters", "command", "owner"};
    static constexpr std::array<std::string_view, 2> kDebugWindows{"window", "owner"};
    static constexpr std::array<std::string_view, 4> kGraphics3dBehaviorOperations3D{"extension", "name", "operation", "owner"};
    static constexpr std::array<std::string_view, 3> kGraphics3dPickSources3D{"name", "source", "owner"};
    static constexpr std::array<std::string_view, 3> kInputDevices{"device", "description", "owner"};
    static constexpr std::array<std::string_view, 2> kInputFilters{"filter", "owner"};
    static constexpr std::array<std::string_view, 3> kInputRecognizers{"recognizer", "types", "owner"};
    static constexpr std::array<std::string_view, 2> kInputGlyphSets{"set", "owner"};
    static constexpr std::array<std::string_view, 3> kInputVirtualGamepads{"gamepad", "description", "owner"};
    static constexpr std::array<std::string_view, 3> kLocalizationCatalogSources{"name", "source", "owner"};
    static constexpr std::array<std::string_view, 3> kLocalizationPluralRules{"language", "rule", "owner"};
    static constexpr std::array<std::string_view, 3> kLuaServices{"name", "service", "owner"};
    static constexpr std::array<std::string_view, 3> kNetTransports{"name", "transport", "owner"};
    static constexpr std::array<std::string_view, 3> kNetPeers{"name", "peer", "owner"};
    static constexpr std::array<std::string_view, 3> kNetMatchmakers{"name", "matchmaker", "owner"};
    static constexpr std::array<std::string_view, 3> kNetAuthenticators{"name", "authenticator", "owner"};
    static constexpr std::array<std::string_view, 3> kNetHttpInterceptors{"name", "interceptor", "owner"};
    static constexpr std::array<std::string_view, 4> kPlatformNativeViewMakers{"plugin", "view", "maker", "owner"};
    static constexpr std::array<std::string_view, 3> kPlatformBridgeHandlers{"method", "handler", "owner"};
    static constexpr std::array<std::string_view, 4> kPlatformScreenOpeners{"plugin", "screen", "opener", "owner"};
    static constexpr std::array<std::string_view, 3> kScenesSceneTypes{"name", "type", "owner"};
    static constexpr std::array<std::string_view, 3> kStorageSettingsSections{"key", "section", "owner"};
    static constexpr std::array<std::string_view, 2> kTextLanguageSegmenters{"segmenter", "owner"};
    static constexpr std::array<std::string_view, 3> kTweensEasings{"name", "easing", "owner"};
    static constexpr std::array<std::string_view, 3> kTweensInterpolators{"name", "interpolator", "owner"};
    static constexpr std::array<std::string_view, 3> kTweensMotions{"name", "factory", "owner"};
    static constexpr std::array<std::string_view, 3> kUiNavigationEffects{"name", "effect", "owner"};
    static constexpr std::array<std::string_view, 3> kUiPresentationStyles{"name", "style", "owner"};
    static constexpr std::array<std::string_view, 3> kUiMessageStyles{"name", "style", "owner"};
    static constexpr std::array<std::string_view, 4> kUiComponentKinds{"kind", "description", "component", "owner"};
    static constexpr std::array<std::string_view, 3> kUiLayers{"layer", "order", "owner"};
    static constexpr std::array<std::string_view, 3> kUiAccessibilityProviders{"label", "provider", "owner"};
    static constexpr std::array<std::string_view, 4> kUiPropertyEditors{"match", "cell", "editor", "owner"};
    static constexpr std::array<std::string_view, 3> kUiTextInputSessions{"field", "session", "owner"};
    static constexpr std::array<std::string_view, 4> kUiLanguageProviders{"language", "provider", "capabilities", "owner"};
    static constexpr std::array<std::string_view, 2> kXrRuntimes{"runtime", "owner"};
    static constexpr std::array<std::string_view, 2> kXrExtensions{"extension", "owner"};
};

} // namespace haylen::lua
