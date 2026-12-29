#pragma once

#include "gpu/MobileSystem.hpp"
#include "haylen/platform/TurnScreenClient.hpp"
#include "haylen/platform/TurnScreenProvider.hpp"

namespace haylen::platform::web {

// The windows of a browser, which a phone or a tablet turns with the person whatever orientation the app takes, so the engine fits the design of the app into one of the other shape. The page shows and hides its own turn screen by the lock of the orientation, over an app that already fits, and lets the person play without turning.
class TurnScreen final : public TurnScreenProvider {
  public:
    // A finger is the main input of a device that turns, while the person of a computer gives the window its shape.
    [[nodiscard]] bool isWindowShapeFree() noexcept override {
        return gpu::MobileSystem::isRunning();
    }

    // The page never fills the screen for the engine, which leaves the turn screen to the page.
    [[nodiscard]] bool isWindowFillingScreen() noexcept override {
        return false;
    }
    void show(const TurnScreenClient::Request& /*value*/) override {}
    void hide() noexcept override {}
};

} // namespace haylen::platform::web
