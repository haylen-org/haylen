#include "graphics/TextureStreaming.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

void TextureStreaming::add(const std::shared_ptr<TextureResource>& texture, std::shared_ptr<const TextureStream> stream) {
    const std::size_t small = stream->getStarts().size() - 1;
    texture->streamed = true;
    texture->loadedLevel = stream->getStarts().back().level;
    texture->width = stream->getWidth();
    texture->height = stream->getHeight();
    texture->mipLevels = stream->getLevelCount();
    if (stream->getDepth() > 0) {
        texture->layers = stream->getDepth();
    }

    entries.push_back(std::make_shared<Entry>(Entry{.texture = texture, .stream = std::move(stream), .held = small, .wanted = small, .target = small}));
}

void TextureStreaming::remove(TextureResource& texture) noexcept {
    std::erase_if(entries, [&texture](const std::shared_ptr<Entry>& entry) { return entry->texture.lock().get() == &texture; });
    texture.streamed = false;
    texture.loadedLevel = 0;
}

void TextureStreaming::move(TextureResource& from, const std::shared_ptr<TextureResource>& to) {
    to->streamed = from.streamed;
    to->loadedLevel = from.loadedLevel;
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->texture.lock().get() == &from) {
            entry->texture = to;
        }
    }
}

void TextureStreaming::update(Device& device, bool drew) {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->texture.expired(); });
    ++updates;
    std::erase_if(leaving, [this](const Leaving& image) { return image.update + kLeavingUpdates < updates; });
    busy = false;
    takeArrived(device);
    if (drew) {
        readAsks();
        plan();
        startLoads(device);
    }

    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->waitingAt && !entry->stream->isWaiting(*entry->waitingAt)) {
            entry->waitingAt.reset();
            read(entry);
        }

        busy = busy || entry->coming.has_value();
    }

    busy = busy || !leaving.empty();
}

void TextureStreaming::readAsks() {
    ++frame;
    for (const std::shared_ptr<Entry>& entry : entries) {
        const std::shared_ptr<TextureResource> texture = entry->texture.lock();
        const float pixels = texture->askedPixels.exchange(0.0F, std::memory_order_relaxed);
        if (pixels > 0.0F) {
            entry->seen = frame;
            entry->wanted = findWanted(*entry, pixels);
        }
    }
}

// A texture wants the smallest level with a texel for every pixel that it covers. It takes a larger level as soon as it needs one and a smaller one only past the margin.
std::size_t TextureStreaming::findWanted(const Entry& entry, float pixels) noexcept {
    const auto side = static_cast<float>(std::max(entry.stream->getWidth(), entry.stream->getHeight()));
    const float level = std::log2(std::max(side / pixels, 1.0F));
    const std::span<const TextureStream::Start> starts = entry.stream->getStarts();
    std::size_t place = 0;
    while (place + 1 < starts.size()) {
        const float edge = static_cast<float>(starts[place + 1].level) + (place + 1 > entry.wanted ? kMargin : 0.0F);
        if (level < edge) {
            break;
        }

        ++place;
    }

    return place;
}

// Every texture that the frame drew aims for what it wants and keeps what it holds past that, since a level that is here costs nothing until something else needs the room. Then the textures that no frame drew for the longest time give their levels up, then the drawn ones give up what they no longer need, and only then the largest levels go. What a drawn texture ends with follows from what the frame asked for alone, so a view that stands still never trades levels back and forth.
void TextureStreaming::plan() {
    std::size_t total = 0;
    std::size_t largest = 0;
    for (const std::shared_ptr<Entry>& entry : entries) {
        const std::size_t kept = std::min(entry->held, entry->coming.value_or(entry->held));
        entry->target = entry->seen == frame && !entry->failed ? std::min(entry->held, entry->wanted) : kept;
        total += getBytes(*entry, entry->target);
        largest = std::max(largest, getBytes(*entry, entry->target));
    }

    const std::size_t limit = getLimit();
    if (fits(total, largest, limit)) {
        return;
    }

    order.clear();
    for (const std::shared_ptr<Entry>& entry : entries) {
        order.push_back(entry.get());
    }

    std::ranges::sort(order, {}, &Entry::seen);
    for (Entry* entry : order) {
        const std::size_t before = getBytes(*entry, entry->target);
        entry->target = entry->seen == frame ? std::max(entry->target, entry->wanted) : getSmall(*entry);
        total -= before - getBytes(*entry, entry->target);
        if (fits(total, largest, limit)) {
            return;
        }
    }

    shrinkLargest(total, limit);
}

void TextureStreaming::shrinkLargest(std::size_t total, std::size_t limit) {
    const std::size_t needed = total;
    const auto smaller = [](const Entry* left, const Entry* right) { return std::pair(getBytes(*left, left->target), left->stream.get()) < std::pair(getBytes(*right, right->target), right->stream.get()); };
    std::erase_if(order, [](const Entry* entry) { return entry->target == getSmall(*entry); });
    std::ranges::make_heap(order, smaller);
    while (!order.empty() && !fits(total, getBytes(*order.front(), order.front()->target), limit)) {
        std::ranges::pop_heap(order, smaller);
        Entry& entry = *order.back();
        const std::size_t before = getBytes(entry, entry.target);
        ++entry.target;
        total -= before - getBytes(entry, entry.target);
        if (entry.target == getSmall(entry)) {
            order.pop_back();
        } else {
            std::ranges::push_heap(order, smaller);
        }
    }

    if (total < needed && !told) {
        told = true;
        core::Log::warning("The streamed textures that the app draws at once need {:.1f} MB of levels, which do not fit the budget of {:.1f} MB, so the largest ones draw with smaller levels. Raise the budget with \"graphics.setTextureStreaming\", or make the textures smaller.", static_cast<double>(needed) / kMegabyte, static_cast<double>(limit) / kMegabyte);
    }
}

// The levels that go leave first, so the ones that come find their room, and the larger image of a texture stays until its smaller one arrived.
void TextureStreaming::startLoads(Device& device) {
    const std::size_t limit = getLimit();
    dropLevels(device, limit);

    std::size_t held = countHeld();
    std::size_t loads = countLoads();
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (loads >= kMaxLoads) {
            return;
        }

        const std::size_t bytes = getBytes(*entry, entry->target);
        if (entry->target != entry->held && !entry->coming && !entry->failed && held + bytes <= limit) {
            entry->coming = entry->target;
            read(entry);
            held += bytes;
            ++loads;
        }
    }
}

// Lets go of the loads of levels that nothing needs anymore, and shows the small levels, which are in memory, in the textures that must shrink while there is no room for the image that would replace theirs.
void TextureStreaming::dropLevels(Device& device, std::size_t limit) {
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->coming && *entry->coming < entry->target) {
            dropLoad(*entry);
        }
    }

    std::size_t held = countHeld();
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->target <= entry->held || entry->coming) {
            continue;
        }

        const std::size_t before = getBytes(*entry, entry->held);
        if (entry->target == getSmall(*entry) || entry->failed || held + getBytes(*entry, entry->target) > limit) {
            show(device, *entry, entry->stream->getSmallLevels(), getSmall(*entry));
            held -= before - getBytes(*entry, entry->held);
        }
    }
}

std::size_t TextureStreaming::countLoads() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->coming.has_value(); }));
}

void TextureStreaming::takeArrived(Device& device) {
    std::size_t bytes = 0;
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (!entry->arrived || bytes >= kUploadBytes) {
            continue;
        }

        bytes += getBytes(*entry, *entry->coming);
        const TextureImage levels = std::move(*entry->arrived);
        const std::size_t place = *entry->coming;
        dropLoad(*entry);
        show(device, *entry, levels, place);
    }
}

void TextureStreaming::read(const std::shared_ptr<Entry>& entry) {
    // clang-format off
    jobs.run([stream = entry->stream, level = entry->stream->getStarts()[*entry->coming].level]() -> Read {
        try {
            return {.bytes = stream->read(level)};
        } catch (const io::PackageReader::Waiting& waiting) {
            return {.waitingAt = waiting.getOffset()};
        }
    }, [this, target = std::weak_ptr(entry), load = entry->load](core::JobSystem::Result<Read> result) {
        const std::shared_ptr<Entry> loading = target.lock();
        if (!loading || loading->load != load) {
            return;
        }

        if (!result.value) {
            fail(*loading, result.error);
        } else if (result.value->waitingAt) {
            loading->waitingAt = result.value->waitingAt;
        } else {
            decode(loading, load, std::move(result.value->bytes));
        }
    }, {.owner = lifetime.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void TextureStreaming::decode(const std::shared_ptr<Entry>& entry, std::uint32_t load, std::vector<std::uint8_t> bytes) {
    // clang-format off
    jobs.run([stream = entry->stream, bytes = std::move(bytes)] { return stream->decode(bytes); }, [target = std::weak_ptr(entry), load](core::JobSystem::Result<TextureImage> result) {
        const std::shared_ptr<Entry> loading = target.lock();
        if (!loading || loading->load != load) {
            return;
        }

        if (result.value) {
            loading->arrived = std::move(result.value);
        } else {
            fail(*loading, result.error);
        }
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

// A texture whose file stopped reading keeps drawing with the levels it holds.
void TextureStreaming::fail(Entry& entry, const std::string& error) {
    dropLoad(entry);
    entry.failed = true;
    core::Log::error("The larger levels of the texture \"{}\" did not load, so it draws with the smaller ones. {}", entry.stream->getFile(), error);
}

void TextureStreaming::dropLoad(Entry& entry) noexcept {
    ++entry.load;
    entry.coming.reset();
    entry.waitingAt.reset();
    entry.arrived.reset();
}

// The texture made for the image goes at once and leaves its image to the texture that streams, whose old image the graveyard keeps until the frame that drew it was submitted.
void TextureStreaming::show(Device& device, Entry& entry, const TextureImage& levels, std::size_t place) {
    const std::shared_ptr<TextureResource> texture = entry.texture.lock();
    const Texture made = device.createTexture(levels, texture->options);
    leaving.push_back({.bytes = getBytes(entry, entry.held), .update = updates});
    texture->image = std::move(made.getResource()->image);
    texture->tracked.setBytes(getBytes(entry, place));
    texture->loadedLevel = entry.stream->getStarts()[place].level;
    ++texture->revision;
    entry.held = place;
}

void TextureStreaming::release(Device& device, bool every) {
    caution = countHeld() / 2;
    cautionEnd = std::chrono::steady_clock::now() + kCaution;

    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->texture.expired() || (!every && entry->seen == frame)) {
            continue;
        }

        dropLoad(*entry);
        if (entry->held < getSmall(*entry)) {
            show(device, *entry, entry->stream->getSmallLevels(), getSmall(*entry));
        }
    }
}

void TextureStreaming::setBudget(std::size_t bytes) noexcept {
    budget = bytes;
    told = false;
}

std::size_t TextureStreaming::getLimit() const noexcept {
    return std::chrono::steady_clock::now() < cautionEnd ? std::min(budget, caution) : budget;
}

Device::TextureStreamingStats TextureStreaming::getStats() const noexcept {
    Device::TextureStreamingStats stats{.budget = budget, .bytes = countHeld(), .wantedBytes = 0, .textures = entries.size(), .loading = countLoads()};
    for (const std::shared_ptr<Entry>& entry : entries) {
        stats.wantedBytes += getBytes(*entry, entry->seen == frame ? entry->wanted : getSmall(*entry));
    }

    return stats;
}

// The levels under way count as soon as their load starts, next to the ones that they replace, which count until the GPU let go of them.
std::size_t TextureStreaming::countHeld() const noexcept {
    std::size_t bytes = 0;
    for (const Leaving& image : leaving) {
        bytes += image.bytes;
    }

    for (const std::shared_ptr<Entry>& entry : entries) {
        bytes += getBytes(*entry, entry->held) + (entry->coming ? getBytes(*entry, *entry->coming) : 0);
    }

    return bytes;
}

std::size_t TextureStreaming::getBytes(const Entry& entry, std::size_t place) noexcept {
    return entry.stream->getStarts()[place].bytes;
}

std::size_t TextureStreaming::getSmall(const Entry& entry) noexcept {
    return entry.stream->getStarts().size() - 1;
}

} // namespace haylen::graphics
