#pragma once

#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "platform/ReturnHold.hpp"

namespace haylen::platform {
class Host;
}

namespace haylen::plugins {

// Leaves an app that another app launched once the person holds the way back of the device, as `platform::ReturnHold` describes, and shows the progress of the hold over the app. An app that nothing launched has no way back to take, so the plugin follows nothing there.
class ReturnHoldPlugin final : public core::Plugin {
  public:
    explicit ReturnHoldPlugin(platform::Host& platformHost) noexcept : host(platformHost) {}

    static constexpr std::string_view kService = "haylen.platform.ReturnHoldPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void event(core::Engine& engine, const platform::Event& event) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);

    // Whether a hold lasts, whose progress shows once it lasted long enough.
    [[nodiscard]] bool isAnimating() const override;

  private:
    static constexpr float kWidth = 320.0F;
    static constexpr float kHeight = 64.0F;
    static constexpr float kMargin = 16.0F;
    static constexpr float kTextSize = 18.0F;

    platform::Host& host;
    platform::ReturnHold hold;
    core::ConnectionScope listeners;
};

} // namespace haylen::plugins
