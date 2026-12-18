#pragma once

#include "platform/NativeHost.hpp"

namespace haylen::platform::sdl {

// The host of the platforms that SDL runs, which hands a page what every batch of a development server did, while `sdl::WindowService` hands the engine the window that SDL opens.
class Host final : public platform::NativeHost {
  public:
    void developmentEnabled(DevelopmentSession& session) override;
};

} // namespace haylen::platform::sdl
