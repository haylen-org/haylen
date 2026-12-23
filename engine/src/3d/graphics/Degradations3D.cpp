#include "3d/graphics/Degradations3D.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace haylen::graphics3d {

void Degradations3D::begin() noexcept {
    shown = 0;
}

void Degradations3D::add(Degradation3D::Kind kind, std::size_t amount, std::string_view reason, core::Log::Level level) {
    if (count(kind, {}, amount, reason)) {
        core::Log::write(level, reason);
    }
}

std::span<const Degradation3D> Degradations3D::getEntries() const noexcept {
    return std::span(entries).first(shown);
}

bool Degradations3D::count(Degradation3D::Kind kind, std::string_view name, std::size_t amount, std::string_view reason) {
    if (amount == 0) {
        return false;
    }

    // clang-format off
    auto found = std::ranges::find_if(entries, [&](const Degradation3D& entry) {
        return entry.kind == kind && entry.name == name && entry.reason == reason;
    });
    // clang-format on
    const bool fresh = found == entries.end();
    if (fresh) {
        entries.push_back({.kind = kind, .name = std::string(name), .reason = std::string(reason)});
        found = entries.end() - 1;
    }

    const auto first = entries.begin() + static_cast<std::ptrdiff_t>(shown);
    if (found < first) {
        found->count += amount;
        return fresh;
    }

    found->count = amount;
    std::iter_swap(found, first);
    ++shown;
    return fresh;
}

} // namespace haylen::graphics3d
