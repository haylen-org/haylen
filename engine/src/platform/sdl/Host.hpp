#pragma once

#include "platform/NativeHost.hpp"

namespace haylen::platform::sdl {

// The host of the platforms that SDL runs, which hands the frame pacer of Apple platforms the GPU device of each app and tells a page what the player does with its apps, while `sdl::WindowService` hands the engine the window that SDL opens.
class Host final : public platform::NativeHost {
  public:
    void appStarted(core::Engine& engine, bool playing) override;
    void appStartFailed(const core::Json& report) override;
    void appStopped(bool playing) override;
    void frameFinished(core::Engine& engine) override;
    void developmentEnabled(DevelopmentSession& session) override;
};

} // namespace haylen::platform::sdl
