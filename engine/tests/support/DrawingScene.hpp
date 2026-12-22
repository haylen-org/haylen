#pragma once

#include <functional>
#include <optional>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"

namespace haylen::test {

// Scene that runs a drawing function inside real engine frames, in every frame, or in the first frames of a count and in none after them, so the frames that a test plays while it waits for the GPU add no work to it. A frame of the count that the engine did not complete, such as one whose views waited for pipelines that the device still compiled, does not count, so the scene draws one more.
class DrawingScene final : public core::Scene {
  public:
    explicit DrawingScene(std::function<void(core::Engine&)> function, std::optional<int> frames = std::nullopt) : draw(std::move(function)), remaining(frames) {}

    void render(core::Engine& engine) override {
        if (counted && !engine.isFrameComplete()) {
            ++*remaining;
        }

        counted = false;
        if (remaining) {
            if (*remaining == 0) {
                return;
            }

            --*remaining;
            counted = true;
        }

        draw(engine);
    }

    // Whether the scene drew every frame of its count and the engine completed the last of them, which the engine tells once that frame ended.
    [[nodiscard]] bool hasDrawnItsFrames(const core::Engine& engine) const noexcept {
        return remaining && *remaining == 0 && (!counted || engine.isFrameComplete());
    }

  private:
    std::function<void(core::Engine&)> draw;
    std::optional<int> remaining;
    // Whether the last frame drew a frame of the count, which the next frame takes back when the engine did not complete it.
    bool counted = false;
};

} // namespace haylen::test
