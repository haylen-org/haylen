#include "text/GlyphFields.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "text/DistanceField.hpp"

namespace haylen::text {

GlyphFields::GlyphFields(core::JobSystem& jobSystem, std::size_t pageBudget) : jobs(jobSystem), budget(pageBudget), lanes(std::max<std::size_t>(jobSystem.getWorkerCount() / 2, 1)) {}

GlyphFields::~GlyphFields() = default;

std::size_t GlyphFields::chooseBudget(std::uint64_t memory) noexcept {
    constexpr std::uint64_t kShare = 64;
    return memory == 0 ? kUsualBudget : static_cast<std::size_t>(std::clamp<std::uint64_t>(memory / kShare, kLeastBudget, kMostBudget));
}

void GlyphFields::makeRoom(std::size_t bytes) noexcept {
    shrink(budget - std::min(bytes, budget));
}

void GlyphFields::releaseUnshown() noexcept {
    shrink(0);
    const std::scoped_lock lock(mutex);
    painters.clear();
}

void GlyphFields::shrink(std::size_t limit) noexcept {
    std::size_t held = 0;
    for (const GlyphAtlas* atlas : atlases) {
        held += atlas->getBytes();
    }

    while (held > limit) {
        GlyphAtlas* oldest = nullptr;
        std::uint64_t last = 0;
        for (GlyphAtlas* atlas : atlases) {
            const std::optional<std::uint64_t> drew = atlas->findOldest(frame);
            if (drew && (oldest == nullptr || *drew < last)) {
                oldest = atlas;
                last = *drew;
            }
        }

        if (oldest == nullptr) {
            return;
        }

        const std::size_t before = oldest->getBytes();
        oldest->dropOldest(frame);
        held -= before - oldest->getBytes();
    }
}

void GlyphFields::add(GlyphAtlas& atlas) {
    atlases.push_back(&atlas);
}

void GlyphFields::remove(const GlyphAtlas& atlas) noexcept {
    std::erase(atlases, &atlas);
}

// The pages that a change of the screen took beyond the budget go here, once the pages of the screen before it rested. The painters go once no glyph came for a while, since a single large glyph leaves buffers of many megabytes in each of them.
void GlyphFields::beginFrame(graphics::FrameComposer&) {
    spent = 0;
    ++frame;
    makeRoom(0);
    if (frame - painted > kPainterFrames) {
        const std::scoped_lock lock(mutex);
        painters.clear();
    }
}

void GlyphFields::prepare(graphics::FrameComposer&) {
    make(atlases, false);
    for (GlyphAtlas* atlas : atlases) {
        atlas->upload();
    }
}

void GlyphFields::fill(GlyphAtlas& atlas) {
    GlyphAtlas* const only = &atlas;
    make(std::span(&only, 1), false);
}

void GlyphFields::finish(GlyphAtlas& atlas) {
    GlyphAtlas* const only = &atlas;
    make(std::span(&only, 1), true);
}

bool GlyphFields::keepsPainters() {
    const std::scoped_lock lock(mutex);
    return !painters.empty();
}

bool GlyphFields::isWaiting() const noexcept {
    return std::ranges::any_of(atlases, [](const GlyphAtlas* atlas) { return !atlas->getWaiting().empty(); });
}

void GlyphFields::waitForTasks() const {
    for (const GlyphAtlas* atlas : atlases) {
        for (const GlyphAtlas::Waiting& glyph : atlas->getWaiting()) {
            glyph.task.wait();
        }
    }
}

// The glyphs follow the text that added them, so a label sharpens from its start. Every glyph has a place of its own in its atlas, so the workers write without a lock.
void GlyphFields::make(std::span<GlyphAtlas* const> from, bool urgentOnly) {
    pending.clear();
    for (GlyphAtlas* atlas : from) {
        for (GlyphAtlas::Waiting& glyph : atlas->getWaiting()) {
            const bool empty = glyph.image == GlyphAtlas::Image::None && !urgentOnly;
            if (glyph.urgent || empty) {
                pending.push_back({.atlas = atlas, .glyph = &glyph, .exact = glyph.urgent || takeExact(*atlas, glyph)});
            }
        }
    }

    if (pending.empty()) {
        return;
    }

    painted = frame;
    jobs.parallelFor(0, pending.size(), 1, [this](std::size_t begin, std::size_t end) { draw(std::span<const Work>(pending).subspan(begin, end - begin)); });
    for (const Work& work : pending) {
        work.atlas->markChanged(*work.glyph);
        if (work.exact) {
            work.glyph->image = GlyphAtlas::Image::Exact;
        } else {
            work.glyph->image = GlyphAtlas::Image::Picture;
            schedule(*work.atlas, *work.glyph);
        }
    }

    for (GlyphAtlas* atlas : from) {
        std::erase_if(atlas->getWaiting(), [](const GlyphAtlas::Waiting& glyph) { return glyph.image == GlyphAtlas::Image::Exact; });
    }
}

// The glyph that passes the bound closes it, so the exact glyphs of a frame are the first ones of its text.
bool GlyphFields::takeExact(const GlyphAtlas& atlas, const GlyphAtlas::Waiting& glyph) {
    if (spent >= kExactWork) {
        return false;
    }

    const std::size_t area = static_cast<std::size_t>(glyph.region.width) * static_cast<std::size_t>(glyph.region.height);
    const std::size_t work = area * std::max<std::size_t>(DistanceField::countEdges(*atlas.getFile(), glyph.glyph), 1);
    const bool first = spent == 0;
    spent += work;
    return first || spent <= kExactWork;
}

void GlyphFields::draw(std::span<const Work> works) {
    std::unique_ptr<CoverageField> painter = takePainter();
    for (const Work& work : works) {
        GlyphAtlas& atlas = *work.atlas;
        const GlyphAtlas::Waiting& glyph = *work.glyph;
        const std::span<std::uint16_t> pixels = atlas.getPixels(glyph);
        if (work.exact) {
            DistanceField::write(*atlas.getFile(), glyph.glyph, atlas.getScale(), atlas.getSpread(), glyph.box, pixels, atlas.getStride(glyph));
        } else {
            painter->write(*atlas.getFile(), glyph.glyph, atlas.getScale(), atlas.getSpread(), glyph.box, pixels, atlas.getStride(glyph));
        }
    }

    returnPainter(std::move(painter));
}

// The task shares the file of the font and never the atlas, whose end drops the field that it built.
void GlyphFields::schedule(GlyphAtlas& atlas, GlyphAtlas::Waiting& glyph) {
    core::TaskHandle& lane = lanes[nextLane];
    nextLane = (nextLane + 1) % lanes.size();
    // clang-format off
    glyph.task = jobs.run(
        [file = atlas.getFile(), index = glyph.glyph, scale = atlas.getScale(), spread = atlas.getSpread()] {
            return DistanceField::build(*file, index, scale, spread).value();
        },
        [&atlas, index = glyph.glyph](core::Result<DistanceField> built) {
            atlas.receive(index, built);
        }, {.after = std::span(&lane, 1), .owner = atlas.getLifetime()});
    // clang-format on
    lane = glyph.task;
}

std::unique_ptr<CoverageField> GlyphFields::takePainter() {
    {
        const std::scoped_lock lock(mutex);
        if (!painters.empty()) {
            std::unique_ptr<CoverageField> painter = std::move(painters.back());
            painters.pop_back();
            return painter;
        }
    }

    return std::make_unique<CoverageField>();
}

void GlyphFields::returnPainter(std::unique_ptr<CoverageField> painter) {
    const std::scoped_lock lock(mutex);
    painters.push_back(std::move(painter));
}

} // namespace haylen::text
