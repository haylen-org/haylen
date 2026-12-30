#include "platform/EmbeddedScope.hpp"

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/audio/InputClient.hpp"
#include "haylen/audio/OutputClient.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/AudioRouteClient.hpp"
#include "haylen/platform/AudioSessionClient.hpp"
#include "haylen/platform/BackgroundAudioClient.hpp"
#include "haylen/platform/CoversClient.hpp"
#include "haylen/platform/CrashReportsClient.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "haylen/platform/LinksClient.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "haylen/platform/NativeViewMakersClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/OutputsClient.hpp"
#include "haylen/platform/ScreensClient.hpp"
#include "haylen/platform/StartScreenClient.hpp"
#include "haylen/platform/StreamsClient.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/platform/TurnScreenClient.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "haylen/platform/WindowSizeClient.hpp"
#include "haylen/xr/SystemRuntimeClient.hpp"
#include "platform/BridgeHandlersService.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/ScreenOpenersService.hpp"

namespace haylen::platform {

const std::array<std::string_view, 26> EmbeddedScope::kWithheld{WindowClient::kName, WindowSizeClient::kName, DeviceScreenClient::kName, DesktopClient::kName, TextInputClient::kName, TurnScreenClient::kName, StartScreenClient::kName, OutputsClient::kName, NativeViewsClient::kName, NativeViewMakersClient::kName, NativeCallsClient::kName, ScreensClient::kName, CoversClient::kName, LinksClient::kName, AccessibilityClient::kName, AudioRouteClient::kName, AudioSessionClient::kName, BackgroundAudioClient::kName, GamepadsClient::kName, CrashReportsClient::kName, EventQueueClient::kName, StreamsClient::kName, core::EmbeddingClient::kName, audio::OutputClient::kName, audio::InputClient::kName, xr::SystemRuntimeClient::kName};

void EmbeddedScope::withhold(core::PluginSet& set) {
    for (const std::string_view service : kWithheld) {
        set.withhold(service);
    }
}

void EmbeddedScope::provide(core::ServiceRegistry& services, const core::Engine::Setup& setup) {
    services.set(BridgeHandlersClient::kName, setup.bridgeHandlers.getObject());
    services.set(ScreenOpenersClient::kName, setup.screenOpeners.getObject());
    services.set(NativeRepliesClient::kName, setup.nativeReplies.getObject());
}

} // namespace haylen::platform
