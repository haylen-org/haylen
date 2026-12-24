#pragma once

#include <memory>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Signal.hpp"

namespace haylen::platform {

struct EmbeddedChannel;
class HostAppService;

// The app around an embedded app, as the embedded app sees it: the messages that the two exchange, which the embedded app hears at the start of each frame, in the stage `haylen.stage.platform`, and the audio output `haylen.audio.Output`, whose sound plays through the mixer of the app around it, and `haylen.platform.HostApp`, through which plugins of any language exchange the messages. Only the engine of an embedded app holds the plugin, so an app finds it to tell whether another app embeds it.
class EmbeddedHostPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.EmbeddedHost";

    explicit EmbeddedHostPlugin(EmbeddedChannel& shared);
    ~EmbeddedHostPlugin() override;

    EmbeddedHostPlugin(const EmbeddedHostPlugin&) = delete;
    EmbeddedHostPlugin& operator=(const EmbeddedHostPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Sends the app around it a message, which it hears after the frame of the embedded app.
    void send(std::string_view name, const core::Json& data);

    // A message that the app around it sent.
    core::Signal<std::string_view, const core::Json&> messageReceived;

  private:
    void deliver(core::Engine& engine, const core::Plugin::StageContext& context);

    EmbeddedChannel& channel;
    std::unique_ptr<HostAppService> app;
};

} // namespace haylen::platform
