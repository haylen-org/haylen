#include "net/StateTimeline.hpp"

#include <algorithm>
#include <utility>

namespace haylen::net {

void StateTimeline::grow() {
    const std::size_t size = std::min(capacity, std::max(kFirstCapacity, records.size() * 2));
    std::vector<Record> grownRecords(size);
    std::vector<std::uint32_t> grownValues(size * words);
    for (std::size_t index = 0; index < count; ++index) {
        grownRecords[index] = getRecord(index);
        std::ranges::copy(getWords(index), grownValues.begin() + static_cast<std::ptrdiff_t>(index * words));
    }

    records = std::move(grownRecords);
    values = std::move(grownValues);
    first = 0;
}

void StateTimeline::add(const Record& record, std::span<const std::uint32_t> added) {
    if (count == records.size() && count < capacity) {
        grow();
    }

    if (count == records.size()) {
        first = (first + 1) % records.size();
        --count;
    }

    const std::size_t slot = getSlot(count);
    records[slot] = record;
    std::ranges::copy(added, values.begin() + static_cast<std::ptrdiff_t>(slot * words));
    ++count;
}

void StateTimeline::clear() noexcept {
    first = 0;
    count = 0;
}

std::size_t StateTimeline::countUntil(double step) const noexcept {
    std::size_t low = 0;
    std::size_t high = count;
    while (low < high) {
        const std::size_t middle = low + ((high - low) / 2);
        if (static_cast<double>(getRecord(middle).step) <= step) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    return low;
}

std::optional<std::size_t> StateTimeline::find(std::uint64_t step) const noexcept {
    const std::size_t until = countUntil(static_cast<double>(step));
    return until > 0 && getRecord(until - 1).step == step ? std::optional(until - 1) : std::nullopt;
}

StateTimeline::View StateTimeline::view(double step, double reach) const noexcept {
    const std::size_t until = countUntil(step);
    const std::size_t held = until > 0 ? until - 1 : 0;
    View view{.held = held, .from = held, .to = held};
    if (until == 0) {
        return view;
    }

    const Record& now = getRecord(held);
    if (held + 1 < count) {
        const Record& next = getRecord(held + 1);
        const auto start = static_cast<double>(std::max(now.step, next.heldUntil));
        view.to = held + 1;
        view.share = step <= start ? 0.0 : (step - start) / (static_cast<double>(next.step) - start);
        return view;
    }

    if (now.resting || held == 0 || reach <= 0.0) {
        view.settled = true;
        return view;
    }

    // Past the newest state, the object goes on as it moved between the last two.
    const auto start = static_cast<double>(std::max(getRecord(held - 1).step, now.heldUntil));
    const double past = step - static_cast<double>(now.step);
    view.from = held - 1;
    view.share = 1.0 + (std::min(past, reach) / (static_cast<double>(now.step) - start));
    view.settled = past >= reach;
    return view;
}

} // namespace haylen::net
