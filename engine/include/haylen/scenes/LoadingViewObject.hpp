#pragma once

#include <memory>

#include "haylen/scenes/LoadingViewClient.hpp"
#include "haylen/scenes/LoadingViewProvider.hpp"

namespace haylen::core {
class LoadingView;
}

namespace haylen::scenes {

// A loading view of the engine lent as an object of the contract, which a change of `haylen.scenes.Scenes` takes in its chained `Loading`, while the service of the engine takes the view behind it back as it is.
class LoadingViewObject final : public LoadingViewProvider {
  public:
    // Lends the view and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static LoadingViewClient lend(std::shared_ptr<core::LoadingView> view);

    // Returns the lent view of the engine behind an object of the contract, or null for a view of another implementation.
    [[nodiscard]] static LoadingViewObject* find(const LoadingViewClient& view) noexcept;

    [[nodiscard]] const std::shared_ptr<core::LoadingView>& getView() const noexcept {
        return view;
    }

    void release() noexcept override;

  private:
    explicit LoadingViewObject(std::shared_ptr<core::LoadingView> lent) noexcept;

    std::shared_ptr<core::LoadingView> view;
};

} // namespace haylen::scenes
