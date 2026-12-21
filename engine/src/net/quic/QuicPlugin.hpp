#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "net/quic/QuicWebTransports.hpp"

namespace haylen::net {

// Provides `haylen.platform.WebTransports` over QUIC on the platforms that open UDP sockets. It pumps the sessions at the start of every frame, also in an app that redraws on change, so the timers of QUIC run, flushes them at the end of every frame and lets go of every session when the app stops. A port that provides the service itself removes the plugin in the `engine` section of `haylen.json`.
class QuicPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void pump(core::Engine& engine, const core::Plugin::StageContext& context);
    void flush(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    QuicWebTransports transports;
    HaylenObject networkObject{};
};

} // namespace haylen::net
