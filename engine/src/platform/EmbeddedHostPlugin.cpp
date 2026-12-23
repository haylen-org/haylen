#include "haylen/platform/EmbeddedHostPlugin.hpp"

#include <string>
#include <utility>

#include "haylen/audio/OutputClient.hpp"
#include "haylen/core/Stages.hpp"
#include "platform/EmbeddedChannel.hpp"

namespace haylen::platform {

EmbeddedHostPlugin::EmbeddedHostPlugin(EmbeddedChannel& shared) noexcept : channel(shared) {}

void EmbeddedHostPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform.embedded-host");
    definition.setName("Embedded host");
    definition.provide(*this);
    definition.provide(audio::OutputClient::kName, channel.audio.getOutput());
    definition.hook<&EmbeddedHostPlugin::deliver>(core::Stages::kPlatform);
}

void EmbeddedHostPlugin::start(core::Engine&) {}

// Messages that the app around it sent after the app stopped reach no app.
void EmbeddedHostPlugin::stop(core::Engine&) {
    channel.toApp.clear();
    messageReceived.clear();
}

void EmbeddedHostPlugin::send(std::string_view name, const core::Json& data) {
    channel.toHost.push_back({.name = std::string(name), .data = data});
}

// A listener that sends another message makes it wait for the next frame.
void EmbeddedHostPlugin::deliver(core::Engine&, const core::Plugin::StageContext&) {
    channel.delivering.clear();
    std::swap(channel.delivering, channel.toApp);
    for (const EmbeddedChannel::Message& message : channel.delivering) {
        messageReceived.emit(message.name, message.data);
    }
}

} // namespace haylen::platform
