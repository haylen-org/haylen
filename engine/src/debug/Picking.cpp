#include "haylen/debug/Picking.hpp"

#include <bit>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::debug {

void Picking::request(math::Vec2 point) noexcept {
    requested = point;
}

void Picking::beginFrame() noexcept {
    searching = requested;
    requested.reset();
    best.reset();
    placement.reset();
    placement3D.reset();
    mover3D = nullptr;
}

void Picking::offer(const Tag& tag, const Placement& drawn, const Depth& depth) noexcept {
    if (selected && *selected == tag) {
        placement = drawn;
    }

    if (!searching || !math::Geometry2D::contains(drawn.outline, *searching)) {
        return;
    }

    if (!best || !(depth < best->depth)) {
        best = Hit{.tag = tag, .depth = depth};
    }
}

void Picking::offer(const Tag& tag, const Placement3D& drawn, const Depth& depth, std::optional<float> distance, Mover3D& mover) noexcept {
    if (selected && *selected == tag) {
        placement3D = drawn;
        mover3D = &mover;
    }

    if (!searching || !distance) {
        return;
    }

    const bool over = !best || best->depth < depth || (best->depth == depth && best->distance && *distance < *best->distance);
    if (over) {
        best = Hit{.tag = tag, .depth = depth, .distance = distance};
    }
}

std::uint64_t Picking::ownerOf(const void* address) noexcept {
    return static_cast<std::uint64_t>(std::bit_cast<std::uintptr_t>(address));
}

bool Picking::takeResult(std::optional<Tag>& hit) noexcept {
    if (!searching) {
        return false;
    }

    hit = best ? std::optional(best->tag) : std::nullopt;
    searching.reset();
    best.reset();
    return true;
}

void Picking::select(const Tag& tag) noexcept {
    selected = tag;
    placement.reset();
    placement3D.reset();
    mover3D = nullptr;
}

void Picking::clear() noexcept {
    selected.reset();
    placement.reset();
    placement3D.reset();
    mover3D = nullptr;
}

void Picking::move(const math::Mat4& transform) {
    if (selected && placement3D && placement3D->movable) {
        mover3D->move(*selected, transform);
    }
}

} // namespace haylen::debug
