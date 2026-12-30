#include "debug/StatisticsService.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/MemoryClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"

namespace haylen::debug {

// The sink may read the statistics again, so the list stands apart while its numbers cross and comes back with its room after the last one.
void StatisticsService::read(HaylenSink values) {
    if (running == nullptr) {
        throw std::logic_error("The debug plugin has not started.");
    }

    plugin.updateStats(*running, stats);
    used = 0;
    addFrames();
    addMemory();
    addCounts();
    addNamed();

    const std::size_t count = used;
    std::vector<Entry> read = std::exchange(entries, {});
    for (std::size_t index = 0; index < count; ++index) {
        const Entry& entry = read[index];
        const HaylenDebugStatisticsValue value = StatisticsClient::Value::toC({.name = entry.name, .number = entry.number, .unit = entry.unit, .next = nullptr});
        values.write(values.user, &value);
    }

    entries = std::move(read);
}

void StatisticsService::add(std::initializer_list<std::string_view> path, double number, StatisticsClient::Unit unit) {
    if (used == entries.size()) {
        entries.emplace_back();
    }

    Entry& entry = entries[used++];
    entry.name.clear();
    for (const std::string_view part : path) {
        if (!entry.name.empty()) {
            entry.name += '.';
        }

        entry.name += part;
    }

    entry.number = number;
    entry.unit = unit;
}

void StatisticsService::addFrames() {
    using Unit = StatisticsClient::Unit;
    const Stats::Frame& frame = stats.frame;
    add({"frame", "fps"}, frame.fps, Unit::FramesPerSecond);
    add({"frame", "time"}, frame.time, Unit::Seconds);
    add({"frame", "average"}, frame.average, Unit::Seconds);
    add({"frame", "min"}, frame.min, Unit::Seconds);
    add({"frame", "max"}, frame.max, Unit::Seconds);
    add({"frame", "onePercentLow"}, frame.onePercentLow, Unit::Seconds);
    add({"frame", "fixedSteps"}, frame.fixedSteps);
    add({"frame", "droppedTime"}, frame.droppedTime, Unit::Seconds);
    if (frame.inputAge) {
        add({"frame", "inputAge"}, *frame.inputAge, Unit::Seconds);
    }

    const Stats::EventLoop& loop = stats.eventLoop;
    add({"eventLoop", "budget"}, loop.budget, Unit::Seconds);
    add({"eventLoop", "ran"}, loop.ran ? 1.0 : 0.0, Unit::Flag);
    add({"eventLoop", "pending"}, loop.pending ? 1.0 : 0.0, Unit::Flag);
    if (loop.idle >= 0.0) {
        add({"eventLoop", "idle"}, loop.idle, Unit::Seconds);
    }

    for (const Counters::Counter& counter : stats.rendering.getCounters()) {
        add({"rendering", counter.name}, static_cast<double>(counter.value), counter.unit == Counters::Unit::Bytes ? Unit::Bytes : Unit::Count);
    }
}

void StatisticsService::addMemory() {
    using Unit = StatisticsClient::Unit;
    const Stats::Memory& memory = stats.memory;
    add({"memory", "scripts"}, static_cast<double>(memory.scripts), Unit::Bytes);
    add({"memory", "textures"}, static_cast<double>(memory.textures), Unit::Bytes);
    add({"memory", "targets"}, static_cast<double>(memory.targets), Unit::Bytes);
    add({"memory", "batches"}, static_cast<double>(memory.batches), Unit::Bytes);
    add({"memory", "meshes"}, static_cast<double>(memory.meshes), Unit::Bytes);
    add({"memory", "buffers"}, static_cast<double>(memory.buffers), Unit::Bytes);
    add({"memory", "sounds"}, static_cast<double>(memory.sounds), Unit::Bytes);
    add({"memory", "copies"}, static_cast<double>(memory.copies), Unit::Bytes);
    add({"memory", "gpuSpare"}, static_cast<double>(memory.gpuSpare), Unit::Bytes);
    for (const core::MemoryClient::Category& category : memory.tracked) {
        const std::string_view name = core::Names::getText(category.name);
        add({"memory", "tracked", name, "bytes"}, static_cast<double>(category.bytes), Unit::Bytes);
        add({"memory", "tracked", name, "peak"}, static_cast<double>(category.peak), Unit::Bytes);
    }
}

void StatisticsService::addCounts() {
    const Stats::Counts& counts = stats.counts;
    add({"counts", "scenes"}, static_cast<double>(counts.scenes));
    add({"counts", "tweens"}, static_cast<double>(counts.tweens));
    add({"counts", "timers"}, static_cast<double>(counts.timers));
    add({"counts", "voices"}, static_cast<double>(counts.voices));
    add({"counts", "assetsCached"}, static_cast<double>(counts.assetsCached));
    add({"counts", "assetsPending"}, static_cast<double>(counts.assetsPending));
    add({"counts", "sockets"}, static_cast<double>(counts.sockets));
    add({"counts", "bodies2d"}, static_cast<double>(counts.bodies2d));
    add({"counts", "bodies3d"}, static_cast<double>(counts.bodies3d));
    add({"counts", "contacts2d"}, static_cast<double>(counts.contacts2d));
    add({"counts", "particles2d"}, static_cast<double>(counts.particles2d));

    const ui::LayoutStats& layout = stats.layout;
    add({"layout", "measures"}, layout.measures);
    add({"layout", "cacheHits"}, layout.cacheHits);
    add({"layout", "arranges"}, layout.arranges);
    add({"layout", "roots", "area"}, layout.roots.area);
    add({"layout", "roots", "environment"}, layout.roots.environment);
    add({"layout", "roots", "change"}, layout.roots.change);
}

// The pools, the buses and the counted types carry the names that the GPU device, the app and the engine gave them.
void StatisticsService::addNamed() {
    using Unit = StatisticsClient::Unit;
    for (const graphics::Device::Pool& pool : stats.pools) {
        add({"pools", pool.name, "used"}, static_cast<double>(pool.used));
        add({"pools", pool.name, "size"}, static_cast<double>(pool.size));
    }

    for (const Stats::Bus& bus : stats.buses) {
        add({"buses", bus.name, "voices"}, static_cast<double>(bus.voices));
        add({"buses", bus.name, "playing"}, static_cast<double>(bus.playing));
        add({"buses", bus.name, "paused"}, static_cast<double>(bus.paused));
        add({"buses", bus.name, "processing"}, bus.processing ? 1.0 : 0.0, Unit::Flag);
    }

    for (const ObjectCounter::Snapshot& object : stats.objects) {
        add({"objects", object.name, "created"}, static_cast<double>(object.created));
        add({"objects", object.name, "alive"}, static_cast<double>(object.alive));
        add({"objects", object.name, "destroyed"}, static_cast<double>(object.destroyed));
        add({"objects", object.name, "bytes"}, static_cast<double>(object.bytes), Unit::Bytes);
    }
}

} // namespace haylen::debug
