#include "haylen/animation/AnimationPlugin.hpp"

#include <memory>
#include <string_view>

#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/NamedRegistry.hpp"

namespace haylen::animation {

AnimationPlugin::AnimationPlugin() : tracks(std::make_unique<core::NamedRegistry<TracksProvider, TrackClient>>("animation track", "effects.glow", TracksClient::kName)), blendNodes(std::make_unique<core::NamedRegistry<BlendNodesProvider, BlendNodeClient>>("blend node", "locomotion.walk", BlendNodesClient::kName)) {}

AnimationPlugin::~AnimationPlugin() = default;

void AnimationPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.animation");
    definition.setName("Animation");
    definition.provide(*this);
    definition.provide(TracksClient::kName, tracks->getObject());
    definition.provide(BlendNodesClient::kName, blendNodes->getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
}

void AnimationPlugin::start(core::Engine& engine) {
    const core::LifetimesClient lifetimes(lifetimesObject);
    tracks->start(lifetimes);
    blendNodes->start(lifetimes);
    addStateGraphType(engine);
}

// A changed file replaces the description of its graph in place, and the players of the graph follow it, as `StateGraph::replace` says.
void AnimationPlugin::addStateGraphType(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<animation::StateGraph>, core::Json, animation::StateGraph>({
        .name = "stateGraph",
        .extensions = {".animgraph"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return readDocument(request.bytes, request.path); },
        .finalize = [](core::Json document, const assets::Manager::Request& request) {
            return std::make_shared<StateGraph>(StateGraph::parse(core::JsonReader(document, request.path)));
        },
        .view = [](std::shared_ptr<StateGraph> graph) { return graph; },
        .reload = [](const std::shared_ptr<StateGraph>& graph, assets::Manager::Request& request) {
            const core::Json document = readDocument(request.bytes, request.path);
            graph->replace(StateGraph::parse(core::JsonReader(document, request.path)));
        },
    }, getLifetime());
    // clang-format on
}

core::Json AnimationPlugin::readDocument(std::span<const std::uint8_t> bytes, const std::string& path) {
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return core::JsonReader::parse(text, path);
}

void AnimationPlugin::stop(core::Engine&) {
    blendNodes->stop();
    tracks->stop();
}

AnimationPlugin::Track AnimationPlugin::findTrack(std::string_view name) const {
    const auto entry = tracks->resolve(name);
    return {.name = std::string(name), .client = entry.client, .lifetime = entry.lifetime};
}

bool AnimationPlugin::hasTrack(std::string_view name) const {
    return tracks->contains(name);
}

AnimationPlugin::BlendNode AnimationPlugin::findBlendNode(std::string_view name) const {
    const auto entry = blendNodes->resolve(name);
    return {.name = std::string(name), .client = entry.client, .lifetime = entry.lifetime};
}

} // namespace haylen::animation
