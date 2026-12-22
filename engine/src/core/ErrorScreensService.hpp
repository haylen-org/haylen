#pragma once

#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/ErrorScreenClient.hpp"
#include "haylen/core/ErrorScreensClient.hpp"
#include "haylen/core/ErrorScreensProvider.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {

class AppError;
class Engine;

// The provider of `haylen.core.ErrorScreens`, which keeps the error screens that plugins add and shows each error on the one added last. The engine draws its own screen while no screen of a plugin shows the error, also once a function of that screen failed, whose failure the log keeps.
class ErrorScreensService final : public ErrorScreensProvider {
  public:
    ErrorScreensService(Engine& owner, LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(ErrorScreenClient screen, HaylenOwner owner) override;
    void remove(HaylenHandle screen) override;
    void perform(ErrorScreensClient::Action action) override;

    // Shows the error on the screen added last, in place of the error that showed before.
    void show(const AppError& error, std::string_view report, std::string_view phase, bool resumable);

    // Whether a screen of a plugin shows the error, so the screen of the engine neither draws nor takes the input.
    [[nodiscard]] bool isShowing() const noexcept {
        return showing.has_value();
    }

    void update();
    void render();

    // Hides the screen that shows, once the error leaves.
    void hide() noexcept;

  private:
    // The texts of the error that shows, which the views of the struct that the screens receive read.
    struct Shown {
        std::string message;
        std::string file;
        int line = 0;
        std::string stack;
        std::string report;
        std::string phase;
        bool resumable = false;
    };

    [[nodiscard]] ErrorScreenClient::Error describe() const noexcept;
    void pick();
    void fail(HaylenHandle screen, const std::exception& exception) noexcept;
    void forget(HaylenHandle screen);

    Engine& engine;
    ContractRegistry<ErrorScreenClient> entries;

    // The handles in the order the screens came, so the screen added last shows.
    std::vector<HaylenHandle> order;
    std::optional<Shown> shown;
    std::optional<HaylenHandle> showing;

    // Whether a screen failed on the error that shows, which the screen of the engine then shows to its end.
    bool failed = false;
};

} // namespace haylen::core
