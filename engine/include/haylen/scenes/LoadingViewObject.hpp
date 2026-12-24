#pragma once

#include <memory>

#include "haylen/scenes/LoadingViewClient.hpp"
#include "haylen/scenes/LoadingViewProvider.hpp"

namespace haylen::core {
class Engine;
class LoadingView;
} // namespace haylen::core

namespace haylen::scenes {

// A loading view of the engine lent as an object of the contract, which a change of `haylen.scenes.Scenes` takes in its chained `Loading`, while the service of the engine takes the view behind it back as it is and a service of a plugin shows it through its functions.
class LoadingViewObject final : public LoadingViewProvider {
  public:
    // Lends the view, which draws in the frames of the engine, and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static LoadingViewClient lend(core::Engine& engine, std::shared_ptr<core::LoadingView> view);

    // Returns the lent view of the engine behind an object of the contract, or null for a view of another implementation.
    [[nodiscard]] static LoadingViewObject* find(const LoadingViewClient& view) noexcept;

    [[nodiscard]] const std::shared_ptr<core::LoadingView>& getView() const noexcept {
        return view;
    }

    void enter() override;
    void exit() override;
    void update(float delta, const LoadingViewClient::Progress& progress) override;
    void render(const LoadingViewClient::Progress& progress) override;
    void ui(const LoadingViewClient::Progress& progress) override;
    void release() noexcept override;

  private:
    LoadingViewObject(core::Engine& engineOfView, std::shared_ptr<core::LoadingView> lent) noexcept;

    core::Engine& engine;
    std::shared_ptr<core::LoadingView> view;
};

} // namespace haylen::scenes
