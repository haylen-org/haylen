#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// The fold of a foldable device, or the hinge between the two screens of a dual-screen device, across the window, with its bounds in framebuffer pixels. A vertical fold runs from the top to the bottom of the window and a horizontal one from side to side. A seamless fold has an empty width or height, while a hinge that hides content occludes its bounds. A fold that is half opened or occludes separates the window into two segments, one on each side, which content should not cross.
struct Fold {
    enum class Axis : std::uint8_t {
        Vertical,
        Horizontal,
    };

    enum class State : std::uint8_t {
        Flat,
        HalfOpened,
    };

    // How the device is held: flat without a fold or with a fold opened flat, a tabletop with a horizontal fold half opened, and a book with a vertical fold half opened.
    enum class Posture : std::uint8_t {
        Flat,
        Tabletop,
        Book,
    };

    math::Rect2D bounds{};
    Axis axis = Axis::Vertical;
    State state = State::Flat;
    bool separating = false;
    bool occluding = false;

    [[nodiscard]] Posture getPosture() const noexcept;

    // Returns the areas of a window of the given size on each side of a separating fold, the left or top one first and without the bounds of the fold, or the whole window when the fold does not separate it.
    [[nodiscard]] std::vector<math::Rect2D> getSegments(math::Vec2 size) const;

    [[nodiscard]] bool operator==(const Fold&) const = default;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Fold::Axis> : EnumTable<haylen::platform::Fold::Axis> {
    static constexpr std::array<Entry, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};
};

template <> struct EnumNames<haylen::platform::Fold::State> : EnumTable<haylen::platform::Fold::State> {
    static constexpr std::array<Entry, 2> kNames{{{"flat", Value::Flat}, {"halfOpened", Value::HalfOpened}}};
};

template <> struct EnumNames<haylen::platform::Fold::Posture> : EnumTable<haylen::platform::Fold::Posture> {
    static constexpr std::array<Entry, 3> kNames{{{"flat", Value::Flat}, {"tabletop", Value::Tabletop}, {"book", Value::Book}}};
};

} // namespace haylen::core
