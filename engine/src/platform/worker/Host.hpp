#pragma once

#include "platform/NativeHost.hpp"

namespace haylen::platform::worker {

// The host of the Worker mode of the web, whose window the `OffscreenCanvas` of the worker is, which `worker::WindowService` hands the engine, while the page owns everything of the document and hears what every batch of a development server did.
class Host final : public platform::NativeHost {
  public:
    void developmentEnabled(DevelopmentSession& session) override;
};

} // namespace haylen::platform::worker
