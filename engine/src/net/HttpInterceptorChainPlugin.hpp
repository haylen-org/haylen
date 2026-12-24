#pragma once

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/net/HttpInterceptorChain.hpp"

namespace haylen::net {

// Owns the interceptors that every HTTP client of the engine shares, which the content, the network and the scripts take their hooks from. It requires nothing, so the content that downloads before the network starts passes them too.
class HttpInterceptorChainPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;

    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

  private:
    HttpInterceptorChain chain;
};

} // namespace haylen::net
