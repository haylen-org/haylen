#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Theme.hpp"

namespace haylen::platform {

// What the app shows on a display other than the one of its window: a window of its own that covers the display or sits on it on a desktop, the scene that UIKit connects for an external display of an iPhone or an iPad, or a window of the browser on another screen. The app draws into its render target with any canvas, and the engine shows the target on the display at the end of every frame, as large as it fits, with bars of the clear color around it. The target takes the size of the display in pixels and changes its size with it. An output opens until the platform gives it its surface, shows while the display shows it, hides while the platform holds its surface back, such as while the app is in the background, and closes once the app closed it, the person closed its window, its display disconnected or the platform could not show it there.
class Output final {
  public:
    enum class State : std::uint8_t {
        Opening,
        Shown,
        Hidden,
        Closed,
    };

    enum class Ending : std::uint8_t {
        App,
        Person,
        Disconnected,
        Unsupported,
    };

    // How an output opens: on a desktop, a window that covers the display or a window of the size in points with the title, and the color of the bars around the target. The output closes once its owner ends, and stays open until something closes it without one.
    struct Options {
        bool fullscreen = true;
        math::Vec2 size{1280.0F, 720.0F};
        std::string title{};
        math::Color clearColor = math::Color::black();
        core::Lifetime owner{};
    };

    Output(std::uint32_t number, std::string display, math::Color clear) : id(number), displayId(std::move(display)), clearColor(clear) {}

    [[nodiscard]] std::uint32_t getId() const noexcept {
        return id;
    }

    [[nodiscard]] const std::string& getDisplayId() const noexcept {
        return displayId;
    }

    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    // Why the output closed, which matters only once it is closed.
    [[nodiscard]] Ending getEnding() const noexcept {
        return ending;
    }

    // The render target that the app draws into, which is invalid until the output first shows and changes when the display changes its size.
    [[nodiscard]] const graphics::RenderTarget& getTarget() const noexcept {
        return target;
    }

    // The pixels in a point of the display.
    [[nodiscard]] float getPixelDensity() const noexcept {
        return pixelDensity;
    }

    [[nodiscard]] math::Color getClearColor() const noexcept {
        return clearColor;
    }

    void setClearColor(math::Color value) noexcept {
        clearColor = value;
    }

    // The surface of the GPU device that the target shows in, or 0 while the output does not show.
    [[nodiscard]] int getSurface() const noexcept {
        return surface;
    }

    [[nodiscard]] math::Vec2 getSurfaceSize() const noexcept {
        return surfaceSize;
    }

    // The part of the output that its display leaves free, in its points from its top left corner, such as the map of a car display without the panels that the system draws over it, or the whole output where nothing covers it.
    [[nodiscard]] const math::Rect2D& getWorkArea() const noexcept {
        return workArea;
    }

    // Whether the display of the output shows light or dark colors, which a display that a plugin provides tells, such as the night mode of a car, and empty where the display does not tell.
    [[nodiscard]] std::optional<Theme> getAppearance() const noexcept {
        return appearance;
    }

  private:
    friend class Outputs;

    std::uint32_t id;
    std::string displayId;
    State state = State::Opening;
    Ending ending = Ending::App;
    graphics::RenderTarget target;
    float pixelDensity = 1.0F;
    math::Color clearColor;
    int surface = 0;
    math::Vec2 surfaceSize;
    math::Rect2D workArea;
    std::optional<Theme> appearance;
    bool provided = false;
    core::ScopedConnection ownerEnding;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Output::State> : EnumTable<haylen::platform::Output::State> {
    static constexpr std::array<Entry, 4> kNames{{{"opening", Value::Opening}, {"shown", Value::Shown}, {"hidden", Value::Hidden}, {"closed", Value::Closed}}};
};

template <> struct EnumNames<haylen::platform::Output::Ending> : EnumTable<haylen::platform::Output::Ending> {
    static constexpr std::array<Entry, 4> kNames{{{"app", Value::App}, {"person", Value::Person}, {"disconnected", Value::Disconnected}, {"unsupported", Value::Unsupported}}};
};

} // namespace haylen::core
