#include "graphics/Streaming.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

void Streaming::add(std::shared_ptr<StreamedResource> resource) {
    const std::size_t smallest = resource->getStarts().size() - 1;
    entries.push_back(std::make_shared<Entry>(Entry{.resource = std::move(resource), .held = smallest, .wanted = smallest, .target = smallest}));
}

void Streaming::holdAll() {
    for (const std::shared_ptr<Entry>& entry : entries) {
        entry->alive = entry->resource->hold();
    }

    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->alive == nullptr; });
}

void Streaming::letGo() noexcept {
    for (const std::shared_ptr<Entry>& entry : entries) {
        entry->alive.reset();
    }
}

void Streaming::update(Device& device, bool drew) {
    holdAll();
    ++updates;
    std::erase_if(leaving, [this](const Leaving& levels) { return levels.update + kLeavingUpdates < updates; });
    takeArrived(device);
    if (drew) {
        readAsks();
        plan();
        startLoads(device);
    }

    resumeReads();
    const bool resumed = endPauses();
    busy = resumed || !leaving.empty() || countLoads() > 0;
    letGo();
}

void Streaming::readAsks() {
    ++frame;
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (const std::optional<std::size_t> wanted = entry->resource->takeRequest(entry->wanted)) {
            entry->seen = frame;
            entry->wanted = *wanted;
        }
    }
}

// Every resource that the frame drew aims for what it wants and keeps what it holds past that, since a level that is here costs nothing until something else needs the room. Then the resources that no frame drew for the longest time give their levels up, then the drawn ones give up what they no longer need, and only then the largest levels go. What a drawn resource ends with follows from what the frame asked for alone, so a view that stands still never trades levels back and forth.
void Streaming::plan() {
    std::size_t total = 0;
    std::size_t room = 0;
    for (const std::shared_ptr<Entry>& entry : entries) {
        const std::size_t kept = std::min(entry->held, entry->coming.value_or(entry->held));
        entry->target = entry->seen == frame && !entry->paused ? std::min(entry->held, entry->wanted) : kept;
        total += getBytes(*entry, entry->target);
        room = std::max(room, getRoom(*entry));
    }

    const std::size_t limit = getLevelLimit();
    if (total + room <= limit) {
        return;
    }

    order.clear();
    for (const std::shared_ptr<Entry>& entry : entries) {
        order.push_back(entry.get());
    }

    std::ranges::sort(order, {}, &Entry::seen);
    for (Entry* entry : order) {
        const std::size_t before = getBytes(*entry, entry->target);
        entry->target = entry->seen == frame ? std::max(entry->target, entry->wanted) : getSmallest(*entry);
        total -= before - getBytes(*entry, entry->target);
        if (total + room <= limit) {
            return;
        }
    }

    shrinkLargest(total, limit);
}

void Streaming::shrinkLargest(std::size_t total, std::size_t limit) {
    const std::size_t needed = total;
    const auto smaller = [](const Entry* left, const Entry* right) { return std::pair(getBytes(*left, left->target), left->resource.get()) < std::pair(getBytes(*right, right->target), right->resource.get()); };
    std::erase_if(order, [](const Entry* entry) { return entry->target == getSmallest(*entry); });
    std::ranges::make_heap(order, smaller);
    while (!order.empty() && total + getRoom(*order.front()) > limit) {
        std::ranges::pop_heap(order, smaller);
        Entry& entry = *order.back();
        const std::size_t before = getBytes(entry, entry.target);
        ++entry.target;
        total -= before - getBytes(entry, entry.target);
        if (entry.target == getSmallest(entry)) {
            order.pop_back();
        } else {
            std::ranges::push_heap(order, smaller);
        }
    }

    if (total < needed && !told) {
        told = true;
        core::Log::warning("The streamed textures and meshes that the app draws at once need {:.1f} MB of levels, which do not fit the budget of {:.1f} MB, so the largest ones draw with smaller levels. Raise the budget with \"graphics.setStreaming\", or make the textures and the models smaller.", static_cast<double>(needed) / kMegabyte, static_cast<double>(limit) / kMegabyte);
    }
}

// The levels that go leave first, so the ones that come find their room, and the larger levels of a resource stay until its smaller ones arrived.
void Streaming::startLoads(Device& device) {
    const std::size_t limit = getLevelLimit();
    dropLevels(device, limit);

    std::size_t held = countHeld();
    std::size_t loads = countLoads();
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (loads >= kMaxLoads) {
            return;
        }

        if (entry->coming || entry->paused) {
            continue;
        }

        // The start that a new GPU device lacks comes first, which counts as held already.
        const std::size_t place = entry->missing ? entry->held : entry->target;
        const std::size_t bytes = entry->missing ? 0 : getBytes(*entry, place);
        if (entry->missing || (place != entry->held && held + bytes <= limit)) {
            entry->coming = place;
            entry->load = entry->resource->makeLoad(place);
            read(entry);
            held += bytes;
            ++loads;
        }
    }
}

// Lets go of the loads of levels that nothing needs anymore, larger ones than the target and smaller ones once the levels that a resource holds may stay, and shows the smallest start, which is in memory, in the resources that must shrink while there is no room for the levels that would replace theirs.
void Streaming::dropLevels(Device& device, std::size_t limit) {
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (!entry->coming) {
            continue;
        }

        const bool tooLarge = *entry->coming < entry->target;
        const bool shrinksForNothing = *entry->coming > entry->held && entry->target <= entry->held;
        if (tooLarge || shrinksForNothing) {
            dropLoad(*entry);
        }
    }

    std::size_t held = countHeld();
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->target <= entry->held || entry->coming) {
            continue;
        }

        const std::size_t before = getBytes(*entry, entry->held);
        if (entry->target == getSmallest(*entry) || entry->paused || held + getBytes(*entry, entry->target) > limit) {
            showSmallest(device, *entry);
            held -= before - getBytes(*entry, entry->held);
        }
    }
}

// A load that waits for its bytes holds no worker, so it keeps no other one back.
std::size_t Streaming::countLoads() const noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->coming && !entry->waitingAt; }));
}

void Streaming::takeArrived(Device& device) {
    std::size_t bytes = 0;
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (!entry->arrived || bytes >= kUploadBytes) {
            continue;
        }

        bytes += getBytes(*entry, *entry->coming);
        leave(*entry);
        const std::size_t place = *entry->coming;
        const std::shared_ptr<StreamedResource::Load> load = entry->load;
        dropLoad(*entry);
        entry->resource->show(device, place, *load);
        entry->held = place;
        entry->failures = 0;
        entry->missing = false;
    }
}

void Streaming::resumeReads() {
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->waitingAt && !entry->load->isWaiting(*entry->waitingAt)) {
            entry->waitingAt.reset();
            read(entry);
        }
    }
}

void Streaming::read(const std::shared_ptr<Entry>& entry) {
    // clang-format off
    jobs.run([load = entry->load]() -> std::optional<std::uint64_t> {
        try {
            load->read();
            return std::nullopt;
        } catch (const io::PackageReader::Waiting& waiting) {
            return waiting.getOffset();
        }
    }, [this, target = std::weak_ptr(entry), load = entry->load](core::Result<std::optional<std::uint64_t>> result) {
        const std::shared_ptr<Entry> loading = target.lock();
        if (!loading || loading->load != load) {
            return;
        }

        if (!result.isOk()) {
            fail(*loading, result.getFailure().message);
        } else if (result.getValue()) {
            loading->waitingAt = result.getValue();
        } else {
            decode(loading);
        }
    }, {.owner = lifetime.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void Streaming::decode(const std::shared_ptr<Entry>& entry) {
    // clang-format off
    jobs.run([load = entry->load] {
        load->decode();
        return true;
    }, [target = std::weak_ptr(entry), load = entry->load](core::Result<bool> result) {
        const std::shared_ptr<Entry> loading = target.lock();
        if (!loading || loading->load != load) {
            return;
        }

        if (result.isOk()) {
            loading->arrived = true;
        } else {
            fail(*loading, result.getFailure().message);
        }
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
}

bool Streaming::endPauses() noexcept {
    bool resumed = false;
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (entry->paused && now >= entry->pauseEnd) {
            entry->paused = false;
            resumed = true;
        }
    }

    return resumed;
}

// A resource whose file does not read keeps drawing with the levels that it holds and tries again after a pause, since a read may fail for a moment, such as one over the network. The log tells the first failure alone, until a load arrives. Bytes that a reader still brings only make their load wait.
void Streaming::fail(Entry& entry, const std::string& error) {
    dropLoad(entry);
    const auto pause = std::min(kLongestPause, kFirstPause * (1 << std::min(entry.failures, 10)));
    entry.paused = true;
    entry.pauseEnd = std::chrono::steady_clock::now() + pause;
    ++entry.failures;
    if (entry.failures > 1) {
        return;
    }

    if (entry.missing) {
        core::Log::error("The levels of \"{}\" did not load again after the graphics device was lost, so it does not draw until they do. {}", entry.resource->getFile(), error);
    } else {
        core::Log::error("The larger levels of \"{}\" did not load, so it draws with the smaller ones until they do. {}", entry.resource->getFile(), error);
    }
}

void Streaming::dropLoad(Entry& entry) noexcept {
    entry.coming.reset();
    entry.load.reset();
    entry.waitingAt.reset();
    entry.arrived = false;
}

void Streaming::showSmallest(Device& device, Entry& entry) {
    leave(entry);
    entry.resource->showSmallest(device);
    entry.held = getSmallest(entry);
}

void Streaming::leave(const Entry& entry) {
    leaving.push_back({.bytes = getBytes(entry, entry.held), .update = updates});
}

void Streaming::release(Device& device, bool every) {
    holdAll();
    caution = (countHeld() + pages) / 2;
    cautionEnd = std::chrono::steady_clock::now() + kCaution;

    for (const std::shared_ptr<Entry>& entry : entries) {
        if ((!every && entry->seen == frame) || isRestoring(*entry)) {
            continue;
        }

        dropLoad(*entry);
        if (entry->held < getSmallest(*entry)) {
            showSmallest(device, *entry);
        }
    }

    letGo();
}

void Streaming::restore(Device& device) {
    holdAll();
    leaving.clear();
    for (const std::shared_ptr<Entry>& entry : entries) {
        dropLoad(*entry);
        entry->held = getSmallest(*entry);
        entry->target = entry->held;
        entry->paused = false;
        entry->failures = 0;
        entry->missing = !entry->resource->restore(device);
        if (entry->missing) {
            entry->coming = entry->held;
            entry->load = entry->resource->makeLoad(entry->held);
            read(entry);
        }
    }

    busy = true;
    letGo();
}

// An entry whose last handle went waits for nothing, and the next update drops it.
bool Streaming::isRestoring() const noexcept {
    return std::ranges::any_of(entries, [](const std::shared_ptr<Entry>& entry) { return isRestoring(*entry) && entry->resource->hold() != nullptr; });
}

void Streaming::setBudget(std::size_t bytes) noexcept {
    budget = bytes;
    told = false;
}

std::size_t Streaming::getLimit() const noexcept {
    return std::chrono::steady_clock::now() < cautionEnd ? std::min(budget, caution) : budget;
}

std::size_t Streaming::getLevelLimit() const noexcept {
    const std::size_t limit = getLimit();
    return limit - std::min(limit, pages);
}

Device::StreamingStats Streaming::getStats() const noexcept {
    Device::StreamingStats stats{.budget = budget, .bytes = countHeld() + pages, .wantedBytes = pages, .pageBytes = pages};
    for (const std::shared_ptr<Entry>& entry : entries) {
        stats.wantedBytes += getBytes(*entry, entry->seen == frame ? entry->wanted : getSmallest(*entry));
        ++(entry->resource->getKind() == StreamedResource::Kind::Texture ? stats.textures : stats.meshes);
        stats.loading += entry->coming ? 1U : 0U;
        stats.reduced += entry->seen == frame && !entry->paused && entry->target > entry->wanted ? 1U : 0U;
    }

    return stats;
}

// The levels under way count as soon as their load starts, next to the ones that they replace, which count until the GPU let go of them.
std::size_t Streaming::countHeld() const noexcept {
    std::size_t bytes = 0;
    for (const Leaving& levels : leaving) {
        bytes += levels.bytes;
    }

    for (const std::shared_ptr<Entry>& entry : entries) {
        bytes += getBytes(*entry, entry->held) + (entry->coming ? getBytes(*entry, *entry->coming) : 0);
    }

    return bytes;
}

std::size_t Streaming::getBytes(const Entry& entry, std::size_t place) noexcept {
    return entry.resource->getStarts()[place].bytes;
}

std::size_t Streaming::getSmallest(const Entry& entry) noexcept {
    return entry.resource->getStarts().size() - 1;
}

std::size_t Streaming::getRoom(const Entry& entry) noexcept {
    return entry.target < getSmallest(entry) ? getBytes(entry, entry.target + 1) : 0;
}

} // namespace haylen::graphics
