#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/RenderGraph.hpp"

namespace haylen::test {

// A renderer that draws nothing and fails in the step of the frame that a test picks: while it prepares, before the frame took anything, while it uploads, once the renderers that a composer holds before it planned their work and before any of it runs, or while its entry draws, once the queued work ran.
class FailingSource final : public graphics::FrameSource {
  public:
    enum class Step : std::uint8_t {
        None,
        Prepare,
        Upload,
        Draw,
    };

    void beginFrame(graphics::FrameComposer&) override {}
    void closeEntry() override {}
    void prepare(graphics::FrameComposer&) override {
        fail(Step::Prepare);
    }
    void upload(graphics::FrameComposer&) override {
        fail(Step::Upload);
    }
    [[nodiscard]] bool readsScreen() const override {
        return false;
    }
    void addOffscreenPasses(graphics::FrameComposer&, std::size_t) override {}
    void addCompositePasses(graphics::FrameComposer&, std::size_t, graphics::FrameTarget& target) override {
        target.addPass("failing-composite", [this](const graphics::RenderGraph&) { fail(Step::Draw); });
    }
    void endFrame() noexcept override {}
    void reportStats(debug::Counters&) const override {}

    Step failing = Step::None;

  private:
    void fail(Step step) const {
        if (failing == step) {
            throw std::runtime_error("The renderer failed.");
        }
    }
};

} // namespace haylen::test
