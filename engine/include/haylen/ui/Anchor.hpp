#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"

namespace haylen::ui {

// Places a node against an area instead of in the layout of its parent: at a corner, at an edge, at the center, or stretched along one or both axes.
struct Anchor {
    // The area an anchored node is placed in: the safe area, away from notches, rounded corners and system bars, the whole visible screen, or the bounds of its parent, such as touch controls in the corners of a play area.
    enum class Area : std::uint8_t {
        Safe,
        Screen,
        Parent,
    };

    struct Preset {
        std::string_view name;
        Alignment horizontal;
        Alignment vertical;
    };

    static constexpr std::array<Preset, 16> kPresets{{
        {"topLeft", Alignment::Start, Alignment::Start},
        {"top", Alignment::Center, Alignment::Start},
        {"topRight", Alignment::End, Alignment::Start},
        {"left", Alignment::Start, Alignment::Center},
        {"center", Alignment::Center, Alignment::Center},
        {"right", Alignment::End, Alignment::Center},
        {"bottomLeft", Alignment::Start, Alignment::End},
        {"bottom", Alignment::Center, Alignment::End},
        {"bottomRight", Alignment::End, Alignment::End},
        {"stretch", Alignment::Stretch, Alignment::Stretch},
        {"stretchTop", Alignment::Stretch, Alignment::Start},
        {"stretchBottom", Alignment::Stretch, Alignment::End},
        {"stretchLeft", Alignment::Start, Alignment::Stretch},
        {"stretchRight", Alignment::End, Alignment::Stretch},
        {"stretchHorizontal", Alignment::Stretch, Alignment::Center},
        {"stretchVertical", Alignment::Center, Alignment::Stretch},
    }};

    Alignment horizontal = Alignment::Start;
    Alignment vertical = Alignment::Start;

    [[nodiscard]] static std::optional<Anchor> fromName(std::string_view name) noexcept;

    // The name of the preset that places a node as the anchor does.
    [[nodiscard]] std::string_view getName() const noexcept;

    // Returns where a node of the measured size goes inside the area, taking the whole area along stretched axes.
    [[nodiscard]] math::Rect2D place(math::Vec2 size, const math::Rect2D& area) const noexcept;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::Anchor::Area> : EnumTable<ui::Anchor::Area> {
    static constexpr std::array<Entry, 3> kNames{{{"safe", Value::Safe}, {"screen", Value::Screen}, {"parent", Value::Parent}}};
};

} // namespace haylen::core
