#include "plugins/HttpTransportPlugin.hpp"

#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::plugins {

void HttpTransportPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.content.http");
    definition.setName("HTTP transport");
    definition.provide<content::Transport>(*this);
}

void HttpTransportPlugin::start(core::Engine& engine) {
    http.emplace(engine.getJobs().getScheduler());
}

void HttpTransportPlugin::stop(core::Engine&) {
    http.reset();
}

std::shared_ptr<content::Transport::Transfer> HttpTransportPlugin::fetch(Request request, Callbacks callbacks, core::Lifetime owner) {
    return http->fetch(std::move(request), std::move(callbacks), std::move(owner));
}

} // namespace haylen::plugins
