#pragma once

#include "haylen/core/LoadingView.hpp"
#include "haylen/scenes/LoadingViewClient.hpp"

namespace haylen::scenes {

// The loading view that a plugin built, which hands every hook of the view to its client and releases it once the change that shows it let go of the view.
class ContractLoadingView final : public core::LoadingView {
  public:
    // Takes over the view, which the object releases from here on.
    explicit ContractLoadingView(LoadingViewClient taken) noexcept : client(taken) {}
    ~ContractLoadingView() override {
        client.release();
    }

    ContractLoadingView(const ContractLoadingView&) = delete;
    ContractLoadingView& operator=(const ContractLoadingView&) = delete;

    void enter(core::Engine& engine) override;
    void exit(core::Engine& engine) override;
    void update(core::Engine& engine, float deltaSeconds, const core::SceneLoad::Progress& progress) override;
    void render(core::Engine& engine, const core::SceneLoad::Progress& progress) override;
    void ui(core::Engine& engine, const core::SceneLoad::Progress& progress) override;

  private:
    // The progress as the contract carries it, whose message lasts as long as the progress.
    [[nodiscard]] static LoadingViewClient::Progress toContract(const core::SceneLoad::Progress& progress) noexcept {
        return {.value = progress.value, .message = progress.message, .next = nullptr};
    }

    LoadingViewClient client;
};

} // namespace haylen::scenes
