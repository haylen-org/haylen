#include "haylen/animation/AnimationPlugin.hpp"

#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/TracksClient.hpp"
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

void AnimationPlugin::start(core::Engine&) {
    const core::LifetimesClient lifetimes(lifetimesObject);
    tracks->start(lifetimes);
    blendNodes->start(lifetimes);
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
