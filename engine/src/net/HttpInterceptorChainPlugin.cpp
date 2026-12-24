#include "net/HttpInterceptorChainPlugin.hpp"

#include "haylen/core/Engine.hpp"

namespace haylen::net {

void HttpInterceptorChainPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net.http");
    definition.setName("HTTP interceptors");
    definition.provide(chain);
}

void HttpInterceptorChainPlugin::start(core::Engine& engine) {
    chain.start(engine.getJobs());
}

void HttpInterceptorChainPlugin::stop(core::Engine&) {
    chain.stop();
}

} // namespace haylen::net
