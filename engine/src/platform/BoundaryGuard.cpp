#include "haylen/platform/BoundaryGuard.hpp"

#include <algorithm>

#include "haylen/core/Log.hpp"

namespace haylen::platform {

BoundaryGuard::RealtimeFailure BoundaryGuard::realtimeFailure;
std::atomic<std::uint64_t> BoundaryGuard::droppedFailures = 0;

void BoundaryGuard::report(std::string_view entry, std::string_view reason) noexcept {
    core::Log::error("Haylen could not finish \"{}\". {}", entry, reason);
}

// Only the thread that claims the empty record writes it, so the copies need no lock, and a failure that finds the record taken only counts.
void BoundaryGuard::keep(std::string_view entry, std::string_view reason) noexcept {
    std::uint8_t expected = kEmpty;
    if (!realtimeFailure.state.compare_exchange_strong(expected, kWriting, std::memory_order_acquire)) {
        droppedFailures.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    realtimeFailure.entrySize = std::min(entry.size(), kRealtimeEntrySize);
    std::copy_n(entry.data(), realtimeFailure.entrySize, realtimeFailure.entry.data());

    realtimeFailure.reasonSize = std::min(reason.size(), kRealtimeReasonSize);
    std::copy_n(reason.data(), realtimeFailure.reasonSize, realtimeFailure.reason.data());

    realtimeFailure.state.store(kReady, std::memory_order_release);
}

void BoundaryGuard::reportRealtime() {
    if (realtimeFailure.state.load(std::memory_order_acquire) != kReady) {
        return;
    }

    const std::string_view entry(realtimeFailure.entry.data(), realtimeFailure.entrySize);
    const std::string_view reason(realtimeFailure.reason.data(), realtimeFailure.reasonSize);
    const std::uint64_t dropped = droppedFailures.exchange(0, std::memory_order_relaxed);
    if (dropped == 0) {
        report(entry, reason);
    } else {
        core::Log::error("Haylen could not finish \"{}\". {} Realtime entries failed {} more times since.", entry, reason, dropped);
    }

    realtimeFailure.state.store(kEmpty, std::memory_order_release);
}

} // namespace haylen::platform
