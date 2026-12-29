#include "plugins/BuiltInPlugins.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "2d/procedural/Procedural2DPlugin.hpp"
#include "2d/spatial/Spatial2DPlugin.hpp"
#include "2d/tiled/Tiled2DPlugin.hpp"
#include "3d/spatial/Spatial3DPlugin.hpp"
#include "content/ContentPlugin.hpp"
#include "content/HttpTransportPlugin.hpp"
#include "conversation/ConversationPlugin.hpp"
#include "graphics/GraphicsPlugin.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/ai/AiPlugin.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/audio/AudioPlugin.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/localization/LocalizationPlugin.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/net/RemoteFilesPlugin.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/platform/AudioRouteClient.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "input/GesturesPlugin.hpp"
#include "input/InputPlugin.hpp"
#include "net/HttpInterceptorChainPlugin.hpp"
#include "net/NetworkToolsPlugin.hpp"
#include "net/Quic.hpp"
#include "nodes/PointersPlugin.hpp"
#include "platform/LaunchStack.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/ReturnHoldPlugin.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/SystemStateService.hpp"
#include "scenes/ScenesPlugin.hpp"
#include "timers/TimersPlugin.hpp"
#include "tweens/TweensPlugin.hpp"
#include "ui/UiPlugin.hpp"
#include "viewport/ViewportPlugin.hpp"
#include "xr/XrPlugin.hpp"

namespace haylen::plugins {

// clang-format off
const std::array<BuiltInPlugins::Optional, 21> BuiltInPlugins::kOptional{{
    {.id = "haylen.physics2d"},
    {.id = "haylen.physics2d.box2d", .needs = {"haylen.physics2d"}},
    {.id = "haylen.particles2d", .needs = {"haylen.physics2d"}},
    {.id = "haylen.navigation2d"},
    {.id = "haylen.navigation2d.delaunay", .needs = {"haylen.navigation2d"}},
    {.id = "haylen.gltf"},
    {.id = "haylen.gltf.draco", .needs = {"haylen.gltf"}, .offByDefault = true},
    {.id = "haylen.animation3d", .needs = {"haylen.gltf"}},
    {.id = "haylen.graphics3d", .needs = {"haylen.gltf", "haylen.animation3d"}},
    {.id = "haylen.procedural3d", .needs = {"haylen.graphics3d"}},
    {.id = "haylen.procedural3d.manifold", .needs = {"haylen.procedural3d"}, .offByDefault = true},
    {.id = "haylen.physics3d", .needs = {"haylen.gltf", "haylen.animation3d"}},
    {.id = "haylen.physics3d.jolt", .needs = {"haylen.physics3d"}},
    {.id = "haylen.particles3d", .needs = {"haylen.graphics3d", "haylen.physics3d", "haylen.procedural3d"}},
    {.id = "haylen.navigation3d"},
    {.id = "haylen.navigation3d.recast", .needs = {"haylen.navigation3d"}},
    {.id = "haylen.terrain3d", .needs = {"haylen.graphics3d"}},
    {.id = "haylen.audio.miniaudio", .needs = {"haylen.audio"}},
    {.id = "haylen.audio.vorbis", .needs = {"haylen.audio"}},
    {.id = "haylen.audio.opus", .needs = {"haylen.audio"}},
    {.id = "haylen.net.webrtc"},
}};
// clang-format on

void BuiltInPlugins::addAll(core::PluginSet& set, const core::Engine::Setup& setup, std::span<const core::AppPlugins::BuiltIn> linked, std::span<const std::string> added) {
    for (const core::AppPlugins::BuiltIn& builtIn : linked) {
        if (!isOptional(builtIn.id)) {
            throw std::logic_error(std::format("The program of the app links the built-in plugin \"{}\", which is no optional plugin of this engine. Build the app again with \"haylen app build\".", builtIn.id));
        }
    }

    set.addBuiltIn(std::make_unique<viewport::ViewportPlugin>());
    set.addBuiltIn(std::make_unique<storage::StoragePlugin>());
    set.addBuiltIn(std::make_unique<input::InputPlugin>(setup.window.getTextInput()));
    set.addBuiltIn(std::make_unique<input::GesturesPlugin>());
    set.addBuiltIn(std::make_unique<timers::TimersPlugin>());
    set.addBuiltIn(std::make_unique<tweens::TweensPlugin>());
    set.addBuiltIn(std::make_unique<graphics::GraphicsPlugin>());
    set.addBuiltIn(std::make_unique<text::TextPlugin>());
    set.addBuiltIn(std::make_unique<net::HttpInterceptorChainPlugin>());
    set.addBuiltIn(std::make_unique<content::HttpTransportPlugin>());
    set.addBuiltIn(std::make_unique<content::ContentPlugin>());
    set.addBuiltIn(std::make_unique<animation::AnimationPlugin>());
    set.addBuiltIn(std::make_unique<audio::AudioPlugin>(getAudioSetup(set, setup)));
    set.addBuiltIn(std::make_unique<nodes::NodesPlugin>());
    set.addBuiltIn(std::make_unique<graphics2d::Graphics2DPlugin>());
    set.addBuiltIn(std::make_unique<animation2d::Animation2DPlugin>());
    addLinked(set, linked, "haylen.particles2d");
    addLinked(set, linked, "haylen.audio.miniaudio");
    addLinked(set, linked, "haylen.audio.vorbis");
    addLinked(set, linked, "haylen.audio.opus");
    set.addBuiltIn(std::make_unique<graphics::VideoPlugin>());
    set.addBuiltIn(std::make_unique<spatial2d::Spatial2DPlugin>());
    set.addBuiltIn(std::make_unique<spatial3d::Spatial3DPlugin>());
    set.addBuiltIn(std::make_unique<procedural2d::Procedural2DPlugin>());
    set.addBuiltIn(std::make_unique<tiled::Tiled2DPlugin>());
    addLinked(set, linked, "haylen.gltf");
    if (std::ranges::find(added, "haylen.gltf.draco") != added.end()) {
        addLinked(set, linked, "haylen.gltf.draco");
    }

    addLinked(set, linked, "haylen.animation3d");
    set.addBuiltIn(std::make_unique<localization::LocalizationPlugin>());
    set.addBuiltIn(std::make_unique<conversation::ConversationPlugin>());
    set.addBuiltIn(std::make_unique<ai::AiPlugin>());
    set.addBuiltIn(std::make_unique<debug::DebugPlugin>(setup.launches.getDevelopmentSession(), setup.console));
    addLinked(set, linked, "haylen.navigation2d");
    addLinked(set, linked, "haylen.navigation2d.delaunay");
    addLinked(set, linked, "haylen.navigation3d");
    addLinked(set, linked, "haylen.navigation3d.recast");
    set.addBuiltIn(std::make_unique<platform::HotReloadPlugin>(setup.launches.getDevelopmentSession()));
    addLinked(set, linked, "haylen.physics2d");
    addLinked(set, linked, "haylen.physics2d.box2d");
    addLinked(set, linked, "haylen.physics3d");
    addLinked(set, linked, "haylen.physics3d.jolt");
    set.addBuiltIn(std::make_unique<ui::UiPlugin>());
    set.addBuiltIn(std::make_unique<nodes::PointersPlugin>());
    addLinked(set, linked, "haylen.graphics3d");
    addLinked(set, linked, "haylen.terrain3d");
    addLinked(set, linked, "haylen.procedural3d");
    if (std::ranges::find(added, "haylen.procedural3d.manifold") != added.end()) {
        addLinked(set, linked, "haylen.procedural3d.manifold");
    }

    addLinked(set, linked, "haylen.particles3d");
    set.addBuiltIn(std::make_unique<xr::XrPlugin>());
    set.addBuiltIn(std::make_unique<platform::ReturnHoldPlugin>(setup.launches));
    net::Quic::addPlugin(set);
    addLinked(set, linked, "haylen.net.webrtc");
    set.addBuiltIn(std::make_unique<net::NetPlugin>());
    set.addBuiltIn(std::make_unique<net::RemoteFilesPlugin>());
    set.addBuiltIn(std::make_unique<net::NetworkToolsPlugin>());
    set.addBuiltIn(std::make_unique<platform::PlatformPlugin>(setup.systemState.getAccessibilityRelay(), setup.nativeReplies.getBridgeRelay(), setup.nativeLibraries, setup.pluginStreams));
    set.addBuiltIn(std::make_unique<scenes::ScenesPlugin>());
    set.addBuiltIn(std::make_unique<platform::EmbeddedRuntimesPlugin>());
}

bool BuiltInPlugins::isOptional(std::string_view id) noexcept {
    return std::ranges::find(kOptional, id, &Optional::id) != kOptional.end();
}

bool BuiltInPlugins::isOffByDefault(std::string_view id) noexcept {
    const auto found = std::ranges::find(kOptional, id, &Optional::id);
    return found != kOptional.end() && found->offByDefault;
}

void BuiltInPlugins::checkAdded(const core::PluginSet& set, std::span<const std::string> added) {
    for (const std::string& id : added) {
        const bool holds = set.contains(id);
        if (isOffByDefault(id)) {
            if (!holds) {
                throw std::invalid_argument(std::format("The \"engine.add\" list of \"haylen.json\" names the plugin \"{}\", which the program of the app does not hold. Build the app again with \"haylen app build\".", id));
            }

            continue;
        }

        if (holds || isOptional(id)) {
            throw std::invalid_argument(std::format("The \"engine.add\" list of \"haylen.json\" names the plugin \"{}\", which the app has without it. Take it out of the list.", id));
        }

        throw std::invalid_argument(std::format("The \"engine.add\" list of \"haylen.json\" names the plugin \"{}\", which is no plugin of the engine that is off by default. Name one that is, such as \"haylen.gltf.draco\", or take it out of the list.", id));
    }
}

std::vector<std::string> BuiltInPlugins::withDependents(std::span<const std::string> removed) {
    std::vector<std::string> taken(removed.begin(), removed.end());
    bool grew = true;
    while (grew) {
        grew = false;
        for (const Optional& optional : kOptional) {
            const bool taking = std::ranges::find(taken, optional.id) != taken.end();
            const bool needsTaken = std::ranges::any_of(optional.needs, [&taken](std::string_view need) { return !need.empty() && std::ranges::find(taken, need) != taken.end(); });
            if (!taking && needsTaken) {
                taken.emplace_back(optional.id);
                grew = true;
            }
        }
    }

    return taken;
}

std::string BuiltInPlugins::findRemoval(std::span<const std::string> removed, std::string_view id) {
    if (std::ranges::find(removed, id) != removed.end()) {
        return std::string(id);
    }

    for (const std::string& removal : removed) {
        const std::vector<std::string> taken = withDependents(std::span(&removal, 1));
        if (std::ranges::find(taken, id) != taken.end()) {
            return removal;
        }
    }

    return {};
}

// An optional plugin joins the set at its place among the built-ins only when the program links it, so a plugin that the app removes in the "engine" section of "haylen.json" is not in the program at all.
void BuiltInPlugins::addLinked(core::PluginSet& set, std::span<const core::AppPlugins::BuiltIn> linked, std::string_view id) {
    for (const core::AppPlugins::BuiltIn& builtIn : linked) {
        if (builtIn.id == id) {
            set.addBuiltIn(builtIn.create());
        }
    }
}

// The mix plays through the device of the system where the audio library of the engine knows it, unless a runtime or a plugin provides the audio output that the audio plugin requires.
audio::Mixer::Setup BuiltInPlugins::getAudioSetup(const core::PluginSet& set, const core::Engine::Setup& setup) {
    const bool reachesRoute = set.reaches(platform::AudioRouteClient::kName);
    const platform::AudioRouteClient route = reachesRoute ? platform::RuntimeServices::find<platform::AudioRouteClient>(setup.kernel) : platform::AudioRouteClient{};
    return {.device = setup.audioDevice, .keepsTime = !setup.audioDevice, .route = route};
}

} // namespace haylen::plugins
