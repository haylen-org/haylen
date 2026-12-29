#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::nodes {

// The fields of a pointer event by their names, which the listeners of components of every language read, for what `pointer2d` and `pointer3d` share. Each dimension adds what its space tells besides.
class PointerFields final {
  public:
    PointerFields() = delete;

    template <typename Event> [[nodiscard]] static std::vector<std::pair<std::string, core::Variant>> describe(const Event& event) {
        using core::Variant;
        return {
            {"device", Variant::of(core::EnumNames<ui::PointerEvent::Device>::name(event.device))}, {"id", Variant::fromInteger(static_cast<std::int64_t>(event.id))}, {"button", Variant::of(core::EnumNames<input::MouseButton>::name(event.button))}, {"modifiers", Variant::fromMap({{"shift", Variant::of(event.modifiers.shift)}, {"control", Variant::of(event.modifiers.control)}, {"alt", Variant::of(event.modifiers.alt)}, {"super", Variant::of(event.modifiers.super)}})}, {"node", Variant::of(event.node.getKey())}, {"point", Variant::of(event.point)}, {"clicks", Variant::of(event.clicks)}, {"cancelled", Variant::of(event.cancelled)}, {"travel", Variant::of(event.travel)}, {"delta", Variant::of(event.delta)}, {"scale", Variant::of(event.scale)}, {"rotation", Variant::of(event.rotation)},
        };
    }
};

} // namespace haylen::nodes
