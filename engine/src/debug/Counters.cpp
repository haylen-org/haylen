#include "haylen/debug/Counters.hpp"

#include <algorithm>

namespace haylen::debug {

void Counters::add(std::string_view name, std::string_view label, std::uint64_t value) {
    add(name, label, value, Unit::Count);
}

void Counters::add(std::string_view name, std::string_view label, std::uint64_t value, Unit unit) {
    const auto found = std::ranges::find(counters, name, &Counter::name);
    if (found == counters.end()) {
        counters.push_back({.name = name, .label = label, .value = value, .unit = unit});
        return;
    }

    found->value += value;
}

std::uint64_t Counters::get(std::string_view name) const noexcept {
    const auto found = std::ranges::find(counters, name, &Counter::name);
    return found == counters.end() ? 0 : found->value;
}

void Counters::clear() noexcept {
    counters.clear();
}

std::span<const Counters::Counter> Counters::getCounters() const noexcept {
    return counters;
}

} // namespace haylen::debug
