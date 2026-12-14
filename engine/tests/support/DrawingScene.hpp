#pragma once

#include <functional>
#include <optional>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"

namespace haylen::test {

// Scene that runs a drawing function inside real engine frames, in every frame, or in the first frames of a count and in none after them, so the frames that a test plays while it waits for the GPU add no work to it.
class DrawingScene final : public core::Scene {
  public:
    explicit DrawingScene(std::function<void(core::Engine&)> function, std::optional<int> frames = std::nullopt) : draw(std::move(function)), remaining(frames) {}

    void render(core::Engine& engine) override {
        if (remaining) {
            if (*remaining == 0) {
                return;
            }

            --*remaining;
        }

        draw(engine);
    }

  private:
    std::function<void(core::Engine&)> draw;
    std::optional<int> remaining;
};

} // namespace haylen::test
