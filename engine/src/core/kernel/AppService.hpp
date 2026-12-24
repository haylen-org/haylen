#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppProvider.hpp"

namespace haylen::core {

class Engine;

// The provider of `haylen.core.App`, through which plugins and language runtimes quit, restart, pause and slow down the app that an engine plays and launch other apps from it.
class AppService final : public AppProvider {
  public:
    explicit AppService(Engine& owner) noexcept : engine(owner) {}

    void quit(std::uint32_t status) override;
    [[nodiscard]] bool canQuit() noexcept override;
    void restart() noexcept override;
    void setPaused(bool paused) override;
    [[nodiscard]] bool isPaused() noexcept override;
    void setTimeScale(double scale) override;
    [[nodiscard]] double getTimeScale() noexcept override;
    void launch(const AppClient::Launch& launch) override;
    [[nodiscard]] bool isLaunched() noexcept override;
    [[nodiscard]] bool hasNativeAccess() noexcept override;
    void listArguments(HaylenSink arguments) override;

  private:
    Engine& engine;
};

} // namespace haylen::core
