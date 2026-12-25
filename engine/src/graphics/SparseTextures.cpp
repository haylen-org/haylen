#include "graphics/SparseTextures.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

#include "graphics/ResourceGraveyard.hpp"
#include "graphics/StreamedTexture.hpp"
#include "graphics/Streaming.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::graphics {

void SparseTextures::add(const std::shared_ptr<StreamedTexture>& texture) {
    entries.push_back({.owner = texture, .texture = texture->getSparse()});
}

// What waits for a frame goes first, since the pool counts a tile that leaves as free only behind the ones that were queued before it.
void SparseTextures::update(gpu::Device& gpu, const std::shared_ptr<ResourceGraveyard>& graveyard, Streaming& streaming, bool drew) {
    if (entries.empty() || isQueued()) {
        return;
    }

    dropEnded();
    fitPool(gpu, streaming);
    listed = false;
    if (drew) {
        ++frame;
        drawn = takeAsks();
    }

    if ((!drawn && pages == 0) || !openPool(gpu, streaming)) {
        return;
    }

    takeArrived();
    if (drew && drawn) {
        loadTails(gpu, graveyard);
        loadTiles();
    }
}

// A texture that ended gives its tiles back as its image goes to the graveyard, which empties before the next frame.
void SparseTextures::dropEnded() {
    for (const Entry& entry : entries) {
        const std::shared_ptr<StreamedTexture> owner = entry.owner.lock();
        if (owner && owner->hold() != nullptr) {
            continue;
        }

        taken -= entry.texture->taken;
        std::erase_if(loads, [&entry](const std::shared_ptr<Load>& load) { return load->texture == entry.texture; });
        entry.texture->clear();
    }

    // clang-format off
    std::erase_if(entries, [](const Entry& entry) {
        const std::shared_ptr<StreamedTexture> owner = entry.owner.lock();
        return !owner || owner->hold() == nullptr;
    });
    // clang-format on
}

bool SparseTextures::takeAsks() {
    bool any = false;
    for (Entry& entry : entries) {
        entry.asked = entry.texture->getTiles().takeAsks(frame);
        any = any || entry.asked;
    }

    return any;
}

int SparseTextures::findCapacity(const Streaming& streaming) noexcept {
    return static_cast<int>(streaming.getLimit() / 2 / gpu::Device::kTileBytes);
}

// A pool never grows in place, so a full one makes way once the budget allows twice as much, and one that the budget no longer holds goes at once.
void SparseTextures::fitPool(gpu::Device& gpu, Streaming& streaming) {
    const int allowed = findCapacity(streaming);
    if (pages > 0 && (allowed < capacity || (full && allowed >= capacity * 2))) {
        release(gpu, streaming);
    }

    if (pages == 0) {
        capacity = allowed;
        for (const Entry& entry : entries) {
            entry.texture->setUsable(capacity >= kFewestTiles);
        }
    }
}

// The pages count from the first ask on, so the levels leave, and the pool takes their room once they did.
bool SparseTextures::openPool(gpu::Device& gpu, Streaming& streaming) {
    if (pool.isValid()) {
        return true;
    }

    if (capacity < kFewestTiles) {
        return false;
    }

    if (pages == 0) {
        pages = static_cast<std::size_t>(capacity) * gpu::Device::kTileBytes;
        streaming.holdPages(pages);
    }

    if (streaming.getStats().bytes > streaming.getLimit()) {
        return false;
    }

    pool = gpu.makeTilePool({.tiles = capacity, .label = "haylen-texture-tiles"});
    return true;
}

void SparseTextures::takeArrived() {
    std::size_t count = 0;
    for (const std::shared_ptr<Load>& load : loads) {
        if (!load->texture) {
            continue;
        }

        if (load->state == Load::State::Failed) {
            failLoad(*load);
        } else if (load->state == Load::State::Arrived && count < kFrameTiles) {
            count += load->pixels.size();
            showArrived(*load);
        }
    }

    std::erase_if(loads, [](const std::shared_ptr<Load>& load) { return load->texture == nullptr; });
}

// The table of a texture may name a tile from here on, since the next frame gives it its memory and its pixels before any of its passes.
void SparseTextures::showArrived(Load& load) {
    SparseTexture& texture = *load.texture;
    const gpu::Device::Image image = texture.image.get();
    if (load.tail) {
        bindings.push_back({.image = image, .mipLevel = texture.getTailLevel()});
        texture.shown = true;
    }

    for (const std::size_t tile : load.tiles) {
        const TextureTiles::Tile place = texture.getTiles().getTile(tile);
        bindings.push_back({.image = image, .mipLevel = place.level, .x = place.column, .y = place.row});
        texture.loading[tile] = false;
        texture.getTiles().setHeld(tile, true);
    }

    noteChange(texture);
    sending.push_back({.texture = std::move(load.texture), .pixels = std::move(load.pixels)});
}

void SparseTextures::noteChange(const SparseTexture& texture) const {
    for (const Entry& entry : entries) {
        const std::shared_ptr<StreamedTexture> owner = entry.owner.lock();
        if (owner && entry.texture.get() == &texture) {
            owner->noteTiles();
        }
    }
}

// The tiles that did not come give their room back, and the texture draws with what it holds from here on, or by its levels when even its tail did not come.
void SparseTextures::failLoad(Load& load) {
    const std::shared_ptr<SparseTexture> texture = std::move(load.texture);
    if (!texture->failed) {
        texture->failed = true;
        core::Log::error("The larger levels of \"{}\" did not load, so it draws with the smaller ones. {}", texture->getFile(), load.error);
    }

    if (load.tail) {
        taken -= texture->taken;
        texture->clear();
        texture->setUsable(false);
        for (const std::shared_ptr<Load>& other : loads) {
            if (other->texture == texture) {
                other->texture.reset();
            }
        }

        std::erase_if(entries, [&texture](const Entry& entry) { return entry.texture == texture; });
        return;
    }

    texture->taken -= static_cast<int>(load.tiles.size());
    taken -= static_cast<int>(load.tiles.size());
    for (const std::size_t tile : load.tiles) {
        texture->loading[tile] = false;
    }
}

void SparseTextures::loadTails(gpu::Device& gpu, const std::shared_ptr<ResourceGraveyard>& graveyard) {
    for (const Entry& entry : entries) {
        SparseTexture& texture = *entry.texture;
        if (!entry.asked || texture.failed || texture.image.isValid()) {
            continue;
        }

        const int count = texture.getTailTiles();
        while (taken + count > capacity) {
            if (!makeRoom(texture.getTailLevel())) {
                return;
            }
        }

        texture.image = GpuObject<gpu::Device::Image>(graveyard, gpu.makeImage(texture.describe(pool)));
        texture.taken = count;
        taken += count;
        start(std::make_shared<Load>(Load{.texture = entry.texture, .tail = true, .level = texture.getTailLevel()}));
    }
}

// The tiles of small levels come first, since a larger one shows only where every smaller one is there. The tiles of one row of a level load together, since their file holds them side by side.
void SparseTextures::loadTiles() {
    wanted.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        if (!entry.asked || entry.texture->failed || !entry.texture->image.isValid()) {
            continue;
        }

        const TextureTiles& tiles = entry.texture->getTiles();
        for (std::size_t tile = 0; tile < tiles.getCount(); ++tile) {
            if (tiles.getSeen(tile) == frame && !tiles.isHeld(tile) && !entry.texture->loading[tile]) {
                wanted.push_back({.texture = entry.texture.get(), .entry = index, .tile = tile, .place = tiles.getTile(tile)});
            }
        }
    }

    std::ranges::sort(wanted, {}, [](const Candidate& candidate) { return std::tuple(-candidate.place.level, candidate.entry, candidate.tile); });
    for (std::size_t next = 0; next < wanted.size() && loads.size() < kMaxLoads;) {
        const Candidate& first = wanted[next];
        auto load = std::make_shared<Load>(Load{.texture = entries[first.entry].texture, .level = first.place.level, .row = first.place.row});
        bool room = true;
        for (; next < wanted.size() && isSameRow(first, wanted[next]); ++next) {
            room = taken < capacity || makeRoom(first.place.level);
            if (!room) {
                break;
            }

            load->tiles.push_back(wanted[next].tile);
            first.texture->loading[wanted[next].tile] = true;
            ++first.texture->taken;
            ++taken;
        }

        if (!load->tiles.empty()) {
            start(std::move(load));
        }

        if (!room) {
            return;
        }
    }
}

bool SparseTextures::isSameRow(const Candidate& left, const Candidate& right) noexcept {
    return left.entry == right.entry && left.place.level == right.place.level && left.place.row == right.place.row;
}

// A tile that the last frame asked for gives way only to one of a smaller level, so two tiles never take turns.
bool SparseTextures::makeRoom(int level) {
    if (!listed) {
        listVictims();
    }

    if (nextVictim == victims.size() || (victims[nextVictim].seen == frame && victims[nextVictim].place.level >= level)) {
        tellFull();
        return false;
    }

    const Candidate& victim = victims[nextVictim++];
    bindings.push_back({.image = victim.texture->image.get(), .mipLevel = victim.place.level, .x = victim.place.column, .y = victim.place.row, .bound = false});
    victim.texture->getTiles().setHeld(victim.tile, false);
    --victim.texture->taken;
    --taken;
    return true;
}

// The tiles in the order that they leave: those that no frame asked for the longest, and then those that the last frame asked for, of both the larger levels first.
void SparseTextures::listVictims() {
    victims.clear();
    nextVictim = 0;
    listed = true;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const TextureTiles& tiles = entries[index].texture->getTiles();
        for (std::size_t tile = 0; tile < tiles.getCount(); ++tile) {
            if (tiles.isHeld(tile)) {
                victims.push_back({.texture = entries[index].texture.get(), .entry = index, .tile = tile, .place = tiles.getTile(tile), .seen = tiles.getSeen(tile)});
            }
        }
    }

    std::ranges::sort(victims, {}, [](const Candidate& candidate) { return std::tuple(candidate.seen, candidate.place.level, candidate.entry, candidate.tile); });
}

void SparseTextures::start(std::shared_ptr<Load> load) {
    load->source = load->texture;
    loads.push_back(load);
    // clang-format off
    jobs.run([load] {
        const SparseTexture& texture = *load->source;
        load->stored = load->tail ? texture.readTail() : texture.readRow(load->level, load->row);
        return true;
    }, [this, load](const core::Result<bool>& result) {
        if (result.isOk()) {
            decode(load);
        } else {
            load->error = result.getFailure().message;
            load->state = Load::State::Failed;
        }
    }, {.owner = lifetime.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void SparseTextures::decode(const std::shared_ptr<Load>& load) {
    // clang-format off
    jobs.run([load] {
        const SparseTexture& texture = *load->source;
        load->pixels = load->tail ? texture.decodeTail(load->stored) : texture.decodeRow(load->level, load->row, load->tiles, load->stored);
        load->stored = {};
        return true;
    }, [load](const core::Result<bool>& result) {
        if (result.isOk()) {
            load->state = Load::State::Arrived;
        } else {
            load->error = result.getFailure().message;
            load->state = Load::State::Failed;
        }
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

std::size_t SparseTextures::gather(gpu::Device& gpu, std::vector<gpu::Device::ImageWrite>& writes) {
    if (!bindings.empty()) {
        gpu.bindTiles(bindings);
        bindings.clear();
    }

    std::size_t bytes = 0;
    for (const Sending& sent : sending) {
        for (const SparseTexture::Pixels& pixels : sent.pixels) {
            writes.push_back({.image = sent.texture->image.get(), .mipLevel = pixels.level, .region = pixels.region, .pixels = pixels.bytes});
            bytes += pixels.bytes.size();
        }
    }

    return bytes;
}

void SparseTextures::finish() noexcept {
    sending.clear();
}

void SparseTextures::release(gpu::Device& gpu, Streaming& streaming) {
    loads.clear();
    bindings.clear();
    sending.clear();
    for (const Entry& entry : entries) {
        entry.texture->clear();
    }

    if (pool.isValid()) {
        gpu.destroy(pool);
        pool = {};
    }

    streaming.releasePages(pages);
    pages = 0;
    taken = 0;
    full = false;
}

void SparseTextures::tellFull() {
    full = true;
    if (!told) {
        told = true;
        core::Log::warning("The parts of the streamed textures that the app draws at once do not fit half of the streaming budget, which is {} MB, so the nearest surfaces draw with smaller levels. Raise the budget with \"graphics.setStreaming\", or make the textures smaller.", pages / (1024 * 1024));
    }
}

} // namespace haylen::graphics
