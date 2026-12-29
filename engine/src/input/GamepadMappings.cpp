#include "haylen/input/GamepadMappings.hpp"

#include <format>
#include <ranges>
#include <stdexcept>
#include <utility>

namespace haylen::input {

core::Connection GamepadMappings::add(const Mapping& mapping, core::Lifetime owner) {
    if (mapping.vendor == 0 || mapping.vendor > kMaxId) {
        throw std::invalid_argument(std::format("A gamepad mapping needs the USB vendor id of the maker from 1 to 0xFFFF, not {}.", mapping.vendor));
    }

    if (mapping.product > kMaxId) {
        throw std::invalid_argument(std::format("A gamepad mapping needs a USB product id of at most 0xFFFF, or 0 for every gamepad of the maker, not {}.", mapping.product));
    }

    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
    auto entry = std::make_shared<Entry>();
    entry->mapping = mapping;
    entry->owner = std::move(owner);
    entries.push_back(entry);
    return core::Connection(entry);
}

// The mapping added last that names a gamepad answers, whether it names its product or its whole maker.
std::optional<platform::GamepadLabels> GamepadMappings::find(std::uint16_t vendor, std::uint16_t product) const noexcept {
    if (vendor == 0) {
        return std::nullopt;
    }

    for (const std::shared_ptr<Entry>& entry : std::views::reverse(entries)) {
        const Mapping& mapping = entry->mapping;
        const bool names = mapping.vendor == vendor && (mapping.product == 0 || mapping.product == product);
        if (names && entry->isConnected() && !entry->isBlocked()) {
            return mapping.labels;
        }
    }

    return std::nullopt;
}

} // namespace haylen::input
