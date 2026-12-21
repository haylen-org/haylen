#include "platform/ContractDesktop.hpp"

#include <cstddef>
#include <cstdint>

#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The points of every region lie in one buffer, which holds them all before the regions point into it.
std::span<const HaylenPlatformDesktopRegion> ContractDesktop::Regions::write(std::span<const math::Polygon2D::Outline> outlines) {
    points.clear();
    for (const math::Polygon2D::Outline& outline : outlines) {
        for (const math::Vec2 point : outline) {
            points.push_back(core::ContractValues::toC(point));
        }
    }

    regions.clear();
    std::size_t first = 0;
    for (const math::Polygon2D::Outline& outline : outlines) {
        const std::span<const HaylenVec2> outlinePoints(points.data() + first, outline.size());
        regions.push_back(DesktopClient::Region::toC({.points = outlinePoints}));
        first += outline.size();
    }

    return regions;
}

DesktopClient::Style ContractDesktop::write(const WindowStyle& value) noexcept {
    return {.transparent = value.transparent, .resizable = value.resizable, .decorated = value.decorated, .alwaysOnTop = value.alwaysOnTop, .shownInTaskbar = value.shownInTaskbar};
}

WindowStyle ContractDesktop::read(const DesktopClient::Style& value) noexcept {
    return {.transparent = value.transparent, .resizable = value.resizable, .decorated = value.decorated, .alwaysOnTop = value.alwaysOnTop, .shownInTaskbar = value.shownInTaskbar};
}

DesktopClient::Passthrough ContractDesktop::write(Window::Passthrough value) noexcept {
    static_assert(static_cast<DesktopClient::Passthrough>(Window::Passthrough::Off) == DesktopClient::Passthrough::Off && static_cast<DesktopClient::Passthrough>(Window::Passthrough::Whole) == DesktopClient::Passthrough::Whole);
    static_assert(static_cast<DesktopClient::Passthrough>(Window::Passthrough::Regions) == DesktopClient::Passthrough::Regions);
    return static_cast<DesktopClient::Passthrough>(value);
}

Window::Passthrough ContractDesktop::read(DesktopClient::Passthrough value) noexcept {
    return static_cast<Window::Passthrough>(value);
}

std::vector<math::Polygon2D::Outline> ContractDesktop::read(std::span<const HaylenPlatformDesktopRegion> regions) {
    std::vector<math::Polygon2D::Outline> outlines;
    outlines.reserve(regions.size());
    for (const HaylenPlatformDesktopRegion& region : regions) {
        const DesktopClient::Region described = DesktopClient::Region::fromC(region);
        math::Polygon2D::Outline& outline = outlines.emplace_back();
        outline.reserve(described.points.size());
        for (const HaylenVec2 point : described.points) {
            outline.push_back(core::ContractValues::fromC(point));
        }
    }

    return outlines;
}

DesktopClient::NativeWindow ContractDesktop::write(const HaylenNativeWindow& value) noexcept {
    return {.handle = reinterpret_cast<std::uintptr_t>(value.handle), .display = reinterpret_cast<std::uintptr_t>(value.display)};
}

HaylenNativeWindow ContractDesktop::read(const DesktopClient::NativeWindow& value) noexcept {
    return {.handle = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.handle)), .display = reinterpret_cast<void*>(static_cast<std::uintptr_t>(value.display))};
}

} // namespace haylen::platform
