#pragma once

#include <memory>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::net {

// The built-in plugin `haylen.net.webrtc`, which provides the WebRTC connections of `net::WebRtcSession` as `haylen.platform.PeerConnections` on every platform that opens UDP sockets, so an app plays with the page of a browser over data channels. A browser brings connections of its own, so the plugin provides nothing on the web. An app that removes this plugin in the `engine` section of `haylen.json` leaves the library of the data channels out of its binary.
class WebRtcPlugin final : public core::Plugin {
  public:
    WebRtcPlugin();
    ~WebRtcPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

  private:
    // What the plugin holds on the platforms that it provides the connections on.
    struct Parts;

    void pump(core::Engine& engine, const core::Plugin::StageContext& context);

    std::unique_ptr<Parts> parts;
};

} // namespace haylen::net
