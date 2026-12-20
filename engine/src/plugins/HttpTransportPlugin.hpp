#pragma once

#include <memory>
#include <optional>

#include "content/HttpTransport.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::plugins {

// Provides the transport of the content over HTTP and HTTPS, which the content manager downloads through unless the app removes this plugin or chooses another provider of `haylen.content.Transport`.
class HttpTransportPlugin final : public core::Plugin, public content::Transport {
  public:
    void define(core::PluginDefinition& definition) override;

    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    std::shared_ptr<Transfer> fetch(Request request, Callbacks callbacks, core::Lifetime owner) override;

  private:
    std::optional<content::HttpTransport> http;
};

} // namespace haylen::plugins
