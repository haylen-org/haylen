#pragma once

#include <cstdint>

#include "haylen/core/SceneManager.hpp"
#include "haylen/scenes/ViewsClient.hpp"
#include "haylen/scenes/ViewsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::scenes {

// The provider of `haylen.scenes.Views`, which hands the frame the views that the scene manager works out in the stage `haylen.stage.prepareRender`, and captures the image of each view that renders into one.
class ViewsService final : public ViewsProvider {
  public:
    explicit ViewsService(const core::SceneManager& scenes) noexcept : manager(scenes) {}

    // Takes the engine, whose frame composer captures the images of the views, once the engine starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override;
    [[nodiscard]] ViewsClient::View beginView(std::uint32_t index) override;
    void endView(std::uint32_t index) override;

  private:
    [[nodiscard]] const core::SceneView& find(std::uint32_t index) const;

    const core::SceneManager& manager;
    core::Engine* engine = nullptr;
};

} // namespace haylen::scenes
