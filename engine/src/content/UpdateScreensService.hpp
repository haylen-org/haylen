#pragma once

#include <exception>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/content/UpdateScreenClient.hpp"
#include "haylen/content/UpdateScreensClient.hpp"
#include "haylen/content/UpdateScreensProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::content {

// The provider of `haylen.content.UpdateScreens`, which keeps the update screens that plugins add and shows the one added last while the start of the app waits for its content. The engine draws its own screen while no screen of a plugin shows, also once a function of that screen failed, whose failure the log keeps.
class UpdateScreensService final : public UpdateScreensProvider {
  public:
    // Takes the engine and the owners of the kernel once the engine starts the plugin.
    void start(core::Engine& owner, core::LifetimesClient lifetimes);

    // Hides the screen that shows and removes every screen, which the stop of the plugin needs.
    void stop() noexcept;

    HaylenHandle add(UpdateScreenClient screen, HaylenOwner owner) override;
    void remove(HaylenHandle screen) override;
    void perform(UpdateScreensClient::Action action) override;

    // Shows the screen added last, once the start of the app waits for content.
    void show();

    // Whether a screen of a plugin shows, so the screen of the engine neither draws nor takes the input.
    [[nodiscard]] bool isShowing() const noexcept {
        return showing.has_value();
    }

    // Whether a plugin added a screen, which then shows the wait whatever screen the platform has.
    [[nodiscard]] bool hasScreens() const noexcept {
        return !order.empty();
    }

    void update(const UpdateScreenClient::Progress& progress);
    void render();

    // Hides the screen that shows, once the content came.
    void hide() noexcept;

  private:
    [[nodiscard]] core::ContractRegistry<UpdateScreenClient>& require() const;
    void pick();
    void fail(HaylenHandle screen, const std::exception& exception) noexcept;
    void forget(HaylenHandle screen);

    core::Engine* engine = nullptr;
    std::unique_ptr<core::ContractRegistry<UpdateScreenClient>> registry;

    // The handles in the order the screens came, so the screen added last shows.
    std::vector<HaylenHandle> order;
    std::optional<HaylenHandle> showing;

    // Whether the start of the app waits for content, so a screen shows.
    bool waiting = false;

    // Whether a screen failed while the start waits, which the screen of the engine then shows to its end.
    bool failed = false;
};

} // namespace haylen::content
