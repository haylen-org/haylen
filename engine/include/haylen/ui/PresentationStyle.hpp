#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "haylen/ui/Scaling.hpp"

namespace haylen::ui {

class Presentation;

// How the presentations of a style lay out, look and move, which `PresentationStyles` keeps by name: the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and the styles that the app and its plugins add, such as a panel that slides in from the end edge. The navigation reads the traits of the style once as it presents a screen, and asks its layout in every frame the presentation draws, after it asks whether the style becomes another one on that frame, as a popover becomes a sheet on a compact screen.
class PresentationStyle {
  public:
    // How the person drags the surface toward where it closes: not at all, down, toward the start edge, or between the detents of the presentation, below the lowest of which it closes. A surface that slides down or toward the start closes once the drag takes it a third of its length or flings it.
    enum class Drag : std::uint8_t {
        None,
        Down,
        Start,
        Detents,
    };

    // What every presentation of the style takes as it is presented: its transition when the presentation names none, whether it may leave the input and the focus of the app under it, and whether it needs the node it points at as its anchor.
    struct Traits {
        NavigationTransition transition{.effect = std::string(NavigationTransition::kRise)};
        bool modeless = false;
        bool anchored = false;
    };

    // What a layout depends on: the visible and safe areas of the screen, the points of the screen one UI unit spans, the corner radius of the theme panels, the height the screen measures at the width of its area, where the anchor drew, and the direction of the UI. The presentation adds as it asks its style whether the screen is compact, how far a drag or a glide moved the surface from where it rests toward where it closes, and the top of the surface at its detent with that move, which stretches past the highest detent, with the tops of the highest and the lowest detents.
    struct Frame {
        math::Rect2D display;
        math::Rect2D safe;
        float pointsPerUnit = Scaling::kPointsPerUnit;
        float radius = 0.0F;
        float contentHeight = 0.0F;
        std::optional<math::Rect2D> anchor{};
        bool rightToLeft = false;
        bool compact = false;
        float offset = 0.0F;
        float top = 0.0F;
        float highest = 0.0F;
        float lowest = 0.0F;
    };

    // Where a presentation lays out its screen and draws its surface in UI coordinates, the radius of each corner of the surface from the top left clockwise, the grabber of a sheet, the tip of the arrow toward the anchor and the side it points from, how much the GUIs behind a modal presentation shrink, whether a modal presentation dims what lies under it, whether the surface casts the shadow of the theme and takes the background color of the theme instead of its panel color, and how the person drags it. A layout without a surface draws only its screen, as a dialog that draws its own card does.
    struct Layout {
        math::Rect2D area{};
        math::Rect2D surface{};
        std::array<float, 4> radii{};
        math::Rect2D grabber{};
        std::optional<math::Vec2> arrow{};
        bool arrowUp = false;
        float behindScale = 1.0F;
        bool backdrop = true;
        bool shadow = false;
        bool background = false;
        Drag drag = Drag::None;
    };

    PresentationStyle() = default;
    PresentationStyle(const PresentationStyle&) = delete;
    PresentationStyle& operator=(const PresentationStyle&) = delete;
    virtual ~PresentationStyle() = default;

    // Whether a screen is compact: its safe area is narrower than a form sheet with its margins, in UI units or in the points that sheet spans in the physical scale mode, such as a phone in portrait whatever the scale of its UI, or too short to float a card in.
    [[nodiscard]] static bool isCompact(const Frame& frame) noexcept;

    [[nodiscard]] virtual Traits getTraits() const = 0;

    // The name of the style that the presentation takes on a frame instead of this one, such as `sheet` for a popover on a compact screen, or an empty name to keep this style. The navigation follows one change of style, so the style it names lays the presentation out as it is.
    [[nodiscard]] virtual std::string adapt(const Presentation& presentation, const Frame& frame) const = 0;

    [[nodiscard]] virtual Layout layout(const Presentation& presentation, const Frame& frame) const = 0;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::PresentationStyle::Drag> : EnumTable<haylen::ui::PresentationStyle::Drag> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"down", Value::Down}, {"start", Value::Start}, {"detents", Value::Detents}}};
};

} // namespace haylen::core
