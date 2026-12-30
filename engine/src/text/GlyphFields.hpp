#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

#include "haylen/core/TaskHandle.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "text/CoverageField.hpp"
#include "text/GlyphAtlas.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::text {

// Fills the places of the glyphs that came in a frame before the frame reaches the GPU. The first glyphs take their exact fields, up to a bound of work that is the same on every machine, so a label or the letters that a person types are exact in their first frame. The others show a picture made from the pixels that they cover, at the same place, until a task built their exact fields. It also bounds the memory that the pages of every atlas take together.
class GlyphFields final : public graphics::FrameSource {
  public:
    // The least and the most memory that the pages take, and the one of a device that does not tell its own.
    static constexpr std::size_t kLeastBudget = std::size_t{32} * 1024U * 1024U;
    static constexpr std::size_t kUsualBudget = std::size_t{64} * 1024U * 1024U;
    static constexpr std::size_t kMostBudget = std::size_t{256} * 1024U * 1024U;

    // The frames without a new glyph after which the buffers that drew the last ones go.
    static constexpr std::uint64_t kPainterFrames = 120;

    explicit GlyphFields(core::JobSystem& jobSystem, std::size_t pageBudget = kUsualBudget);
    ~GlyphFields() override;

    // The memory that the pages take on a device with the memory in bytes, or 0 for a device that does not tell it: a 64th of it within the bounds.
    [[nodiscard]] static std::size_t chooseBudget(std::uint64_t memory) noexcept;

    // Lets go of the pages that drew longest ago until so many bytes more fit the budget. The pages that this frame or the one before it drew stay, so a screen that needs more than the budget takes it.
    void makeRoom(std::size_t bytes) noexcept;

    // Lets go of every page that neither this frame nor the one before it drew, and of the buffers that drew glyphs, as a low memory warning of the system asks.
    void releaseUnshown() noexcept;

    // The frames that began, which tell the pages when they last drew.
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }

    // Every atlas of the engine, each from the start of its life to its end.
    void add(GlyphAtlas& atlas);
    void remove(const GlyphAtlas& atlas) noexcept;

    // Fills every glyph of an atlas that has no picture yet.
    void fill(GlyphAtlas& atlas);
    // Builds the exact fields of the glyphs of an atlas that are marked urgent, whatever work they take.
    void finish(GlyphAtlas& atlas);

    // Whether buffers that drew glyphs wait for the next ones.
    [[nodiscard]] bool keepsPainters();

    // Whether a glyph waits for its exact field.
    [[nodiscard]] bool isWaiting() const noexcept;
    // Returns once the tasks that build exact fields ended, whose fields reach their atlases in the next poll of the event loop.
    void waitForTasks() const;

    void beginFrame(graphics::FrameComposer& composer) override;
    void closeEntry() override {}
    void prepare(graphics::FrameComposer& composer) override;
    void upload(graphics::FrameComposer&) override {}
    [[nodiscard]] bool readsScreen() const override {
        return false;
    }
    void addOffscreenPasses(graphics::FrameComposer&, std::size_t) override {}
    void addCompositePasses(graphics::FrameComposer&, std::size_t, graphics::FrameTarget&) override {}
    void endFrame() noexcept override {}
    void reportStats(debug::Counters&) const override {}

  private:
    // The most work that one frame spends on exact fields besides its first glyph, in pixels of the fields times the lines and curves of their outlines. It is about 2 ms of a modest phone, an estimate.
    static constexpr std::size_t kExactWork = 100'000;

    struct Work {
        GlyphAtlas* atlas = nullptr;
        GlyphAtlas::Waiting* glyph = nullptr;
        bool exact = false;
    };

    // Lets go of the pages that drew longest ago, those of the last frames never, until the rest holds no more bytes than the limit.
    void shrink(std::size_t limit) noexcept;
    void make(std::span<GlyphAtlas* const> from, bool urgentOnly);
    [[nodiscard]] bool takeExact(const GlyphAtlas& atlas, const GlyphAtlas::Waiting& glyph);
    void draw(std::span<const Work> works);
    // Builds the exact field of a glyph that shows its first picture on the task pool.
    void schedule(GlyphAtlas& atlas, GlyphAtlas::Waiting& glyph);

    [[nodiscard]] std::unique_ptr<CoverageField> takePainter();
    void returnPainter(std::unique_ptr<CoverageField> painter);

    core::JobSystem& jobs;
    std::vector<GlyphAtlas*> atlases;
    std::vector<Work> pending;
    std::size_t spent = 0;
    std::size_t budget = kUsualBudget;
    std::uint64_t frame = 0;

    // The last task of each lane. A task of a lane enters the queue of the pool once the one before it ended, and the lanes take half of the workers, so a page of new glyphs never holds back a sound, an image or a path that the app asks for after it.
    std::vector<core::TaskHandle> lanes;
    std::size_t nextLane = 0;

    // The painters that no thread uses, each with the buffers that it grew to its largest glyph, and the frame that last drew with them.
    std::uint64_t painted = 0;
    std::mutex mutex;
    std::vector<std::unique_ptr<CoverageField>> painters;
};

} // namespace haylen::text
