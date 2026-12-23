#include "gpu/PassTimes.hpp"

#include <utility>

namespace haylen::gpu {

PassTimes::PassTimes(std::size_t framesInFlight) : slots(framesInFlight) {}

void PassTimes::setEnabled(bool value) noexcept {
    enabled = value;
    if (!enabled) {
        times.clear();
    }
}

void PassTimes::beginFrame(std::size_t slot, std::uint64_t frame) noexcept {
    Slot& opened = slots[slot];
    opened.count = 0;
    opened.frame = frame;
    opened.measured = enabled;
}

std::optional<std::size_t> PassTimes::addPass(std::size_t slot, std::string_view label, bool compute) {
    Slot& open = slots[slot];
    if (!open.measured || open.count == kMaxPasses) {
        return std::nullopt;
    }

    if (open.count == open.passes.size()) {
        open.passes.emplace_back();
    }

    Pass& pass = open.passes[open.count];
    pass.label.assign(label);
    pass.compute = compute;
    return open.count++;
}

void PassTimes::finishFrame(std::size_t slot, std::span<const std::uint64_t> timestamps) {
    Slot& done = slots[slot];
    if (done.count == 0) {
        return;
    }

    const std::span<double> seconds = std::span(durations).first(done.count);
    if (timeline.addFrame(done.frame, timestamps.first(done.count * 2U), seconds)) {
        publish(done, seconds);
    }

    done.count = 0;
}

void PassTimes::finishFrame(std::size_t slot, std::span<const double> seconds) {
    Slot& done = slots[slot];
    if (done.count != 0) {
        publish(done, seconds.first(done.count));
    }

    done.count = 0;
}

// The passes of the frame change places with those that were published before it, so both keep the storage of their labels, and a frame that finishes after the measuring ended leaves no times.
void PassTimes::publish(Slot& slot, std::span<const double> seconds) {
    if (!enabled) {
        return;
    }

    std::swap(finished, slot.passes);
    times.clear();
    for (std::size_t pass = 0; pass < seconds.size(); ++pass) {
        times.push_back({.label = finished[pass].label, .compute = finished[pass].compute, .seconds = seconds[pass], .frame = slot.frame});
    }
}

} // namespace haylen::gpu
