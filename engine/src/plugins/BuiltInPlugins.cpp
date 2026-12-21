#include "plugins/BuiltInPlugins.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "2d/procedural/Procedural2DPlugin.hpp"
#include "2d/spatial/Spatial2DPlugin.hpp"
#include "2d/tiled/TiledPlugin.hpp"
#include "ai/AiPlugin.hpp"
#include "content/ContentPlugin.hpp"
#include "content/HttpTransportPlugin.hpp"
#include "conversation/ConversationPlugin.hpp"
#include "graphics/GraphicsPlugin.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/gltf/GltfPlugin.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/audio/AudioPlugin.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/localization/LocalizationPlugin.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/platform/AudioOutputClient.hpp"
#include "haylen/platform/AudioRouteClient.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/storage/StoragePlugin.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "input/InputPlugin.hpp"
#include "net/Quic.hpp"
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

void BuiltInPlugins::addAll(core::PluginSet& set, const core::Engine::Setup& setup) {
    set.addBuiltIn(std::make_unique<viewport::ViewportPlugin>());
    set.addBuiltIn(std::make_unique<storage::StoragePlugin>());
    set.addBuiltIn(std::make_unique<input::InputPlugin>(setup.window.getTextInput()));
    set.addBuiltIn(std::make_unique<timers::TimersPlugin>());
    set.addBuiltIn(std::make_unique<tweens::TweensPlugin>());
    set.addBuiltIn(std::make_unique<graphics::GraphicsPlugin>());
    set.addBuiltIn(std::make_unique<nodes::NodesPlugin>());
    set.addBuiltIn(std::make_unique<graphics2d::Graphics2DPlugin>());
    set.addBuiltIn(std::make_unique<graphics3d::Graphics3DPlugin>());
    set.addBuiltIn(std::make_unique<content::HttpTransportPlugin>());
    set.addBuiltIn(std::make_unique<content::ContentPlugin>());
    set.addBuiltIn(std::make_unique<text::TextPlugin>());
    set.addBuiltIn(std::make_unique<animation::AnimationPlugin>());
    set.addBuiltIn(std::make_unique<animation2d::Animation2DPlugin>());
    set.addBuiltIn(std::make_unique<particles2d::Particles2DPlugin>());
    set.addBuiltIn(std::make_unique<audio::AudioPlugin>(getAudioSetup(setup)));
    set.addBuiltIn(std::make_unique<graphics::VideoPlugin>());
    set.addBuiltIn(std::make_unique<spatial2d::Spatial2DPlugin>());
    set.addBuiltIn(std::make_unique<procedural2d::Procedural2DPlugin>());
    set.addBuiltIn(std::make_unique<tiled::TiledPlugin>());
    set.addBuiltIn(std::make_unique<gltf::GltfPlugin>());
    set.addBuiltIn(std::make_unique<animation3d::Animation3DPlugin>());
    set.addBuiltIn(std::make_unique<navigation2d::Navigation2DPlugin>());
    set.addBuiltIn(std::make_unique<navigation3d::Navigation3DPlugin>());
    set.addBuiltIn(std::make_unique<localization::LocalizationPlugin>());
    set.addBuiltIn(std::make_unique<conversation::ConversationPlugin>());
    set.addBuiltIn(std::make_unique<ai::AiPlugin>());
    set.addBuiltIn(std::make_unique<debug::DebugPlugin>(setup.launches.getDevelopmentSession(), setup.console));
    set.addBuiltIn(std::make_unique<platform::HotReloadPlugin>(setup.launches.getDevelopmentSession()));
    set.addBuiltIn(std::make_unique<physics2d::Physics2DPlugin>());
    set.addBuiltIn(std::make_unique<physics3d::Physics3DPlugin>());
    set.addBuiltIn(std::make_unique<xr::XrPlugin>());
    set.addBuiltIn(std::make_unique<ui::UiPlugin>());
    set.addBuiltIn(std::make_unique<platform::ReturnHoldPlugin>(setup.launches));
    net::Quic::addPlugin(set);
    set.addBuiltIn(std::make_unique<net::NetPlugin>());
    set.addBuiltIn(std::make_unique<platform::PlatformPlugin>(setup.systemState.getAccessibilityRelay(), setup.nativeReplies.getBridgeRelay(), setup.nativeLibraries, setup.pluginStreams));
    set.addBuiltIn(std::make_unique<scenes::ScenesPlugin>());
}

void BuiltInPlugins::keepModules(core::PluginSet& set, std::span<const std::string> modules) {
    for (const std::string& module : modules) {
        if (std::ranges::find(kModules, module) == kModules.end()) {
            throw std::invalid_argument(std::format("The \"modules\" list of \"haylen.json\" names \"{}\", which is no module of the engine. Name \"animation2d\", \"particles2d\", \"physics2d\", \"navigation2d\", \"tiled\", \"graphics3d\", \"gltf\", \"animation3d\", \"navigation3d\" or \"physics3d\".", module));
        }
    }

    for (const std::string_view module : kModules) {
        const std::string plugin = std::string("haylen.").append(module);
        if (std::ranges::find(modules, module) == modules.end() && set.contains(plugin)) {
            set.remove(plugin);
        }
    }
}

// The mix plays through the audio output of the runtime, or else through the device of the system where the audio library of the engine knows it, and the mixer of a runtime with neither keeps time without sound.
audio::Mixer::Setup BuiltInPlugins::getAudioSetup(const core::Engine::Setup& setup) {
    const platform::AudioOutputClient output = platform::RuntimeServices::find<platform::AudioOutputClient>(setup.kernel);
    const bool device = output.isPresent() || setup.audioDevice;
    const platform::AudioRouteClient route = platform::RuntimeServices::find<platform::AudioRouteClient>(setup.kernel);
    return {.device = device, .keepsTime = !device, .output = output, .route = route};
}

} // namespace haylen::plugins
