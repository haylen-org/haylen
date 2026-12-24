#pragma once

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/platform/ReturnHoldGestures.hpp"
#include "platform/ReturnHold.hpp"

namespace haylen::platform {

class LaunchStack;

// Leaves an app that another app launched once the person holds one of the gestures that the launcher and the launched app chose, as `platform::ReturnHold` describes, and shows the progress of the hold over the app. An app that nothing launched has no way back to take, so the plugin follows nothing there.
class ReturnHoldPlugin final : public core::Plugin {
  public:
    // The launches tell the colors of the panel that the app that launched the one that plays named.
    explicit ReturnHoldPlugin(const platform::LaunchStack& launchStack) noexcept : launches(launchStack) {}

    static constexpr std::string_view kService = "haylen.platform.ReturnHold";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    [[nodiscard]] static ReturnHoldGestures chooseGestures(const ReturnHoldGestures& launcher, const core::AppConfig::Input::ReturnHold& app) noexcept;

    // Whether a hold lasts, whose progress shows once it lasted long enough.
    [[nodiscard]] bool isMoving() const;

    static constexpr float kWidth = 320.0F;
    static constexpr float kHeight = 64.0F;
    static constexpr float kMargin = 16.0F;
    static constexpr float kTextSize = 18.0F;

    const platform::LaunchStack& launches;
    platform::ReturnHold hold;
    core::ConnectionScope listeners;
    HaylenObject inputObject{};
    HaylenObject viewportObject{};
    HaylenObject fontsObject{};
};

} // namespace haylen::platform
