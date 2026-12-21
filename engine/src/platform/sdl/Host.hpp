#pragma once

#include "haylen/platform/DevelopmentSession.hpp"
#include "platform/ServiceWindow.hpp"

namespace haylen::platform::sdl {

// The host of the platforms that SDL runs, which hands the reporter of the platform what every batch of a development server did, such as a page, while `sdl::WindowService` hands the engine the window that SDL opens.
class Host final : public platform::ServiceWindow {
  public:
    // A host whose platform hears the batches of a development server through the reporter, or not at all without one.
    explicit Host(DevelopmentSession::Reporter reporter);

    void developmentEnabled(DevelopmentSession& session) override;

  private:
    DevelopmentSession::Reporter batchReporter;
};

} // namespace haylen::platform::sdl
