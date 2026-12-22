#pragma once

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::platform {
class Output;
}

namespace haylen::ui {

// A place besides the screen where GUIs draw, with its own size, scale, safe area, focus and input: a render target that the app shows anywhere, such as on a panel in a 3D world, which takes the pointer that the app hands it, or an output of the app on another display, whose window hands it the pointer where the platform reports it. The GUIs that mount on a surface lay out in its area and draw into its target in every frame of the UI. `Ui::createSurface` makes one.
class Surface final {
  public:
    // The size of a render target in pixels, the pixels of one UI unit, the insets of its safe area in UI units and the color that its target clears to before the GUIs draw.
    struct Options {
        int width = 0;
        int height = 0;
        float scale = 1.0F;
        math::Insets safeInsets{};
        math::Color clear = math::Color::transparent();
    };

    // The longest side of the target of a surface in pixels.
    static constexpr int kMaxSide = 4096;

    // Makes a surface of a render target of the device. Throws `std::invalid_argument` for a side that is not between 1 and `kMaxSide`, a scale that is not a finite number above 0 or insets that leave no room.
    Surface(graphics::Device& device, const Options& options);

    // Makes the surface of an output, which takes the target, the scale and the work area of the output in every frame.
    Surface(graphics::Device& device, std::shared_ptr<platform::Output> output);

    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;

    // The target that the GUIs draw into, which is invalid while an output does not show.
    [[nodiscard]] const graphics::RenderTarget& getTarget() const noexcept;

    // The output of a surface of an output, or null.
    [[nodiscard]] const std::shared_ptr<platform::Output>& getOutput() const noexcept {
        return output;
    }

    // The size of the target in pixels and in UI units, the pixels of one UI unit and the safe area in UI units from the top left corner.
    [[nodiscard]] math::Vec2 getPixelSize() const noexcept;
    [[nodiscard]] float getScale() const noexcept;
    [[nodiscard]] math::Vec2 getSize() const noexcept;
    [[nodiscard]] math::Rect2D getSafeRect() const noexcept;

    [[nodiscard]] math::Color getClearColor() const noexcept {
        return options.clear;
    }
    void setClearColor(math::Color value) noexcept {
        options.clear = value;
    }

    // Whether screen readers leave the GUIs of the surface out, such as a picture that only decorates a wall of a 3D world, which a surface is not by default.
    [[nodiscard]] bool isDecorative() const noexcept {
        return decorative;
    }
    void setDecorative(bool value) noexcept {
        decorative = value;
    }

    // The corners of the place where the app shows the target of a surface of a render target on the screen, in the design coordinates of the screen from the top left corner of the target clockwise, such as where a camera projects the corners of a panel of a 3D world, or empty while the target shows nowhere on the screen. Screen readers find the elements of the GUIs of the surface there. Throws `std::invalid_argument` for a corner that is not finite, and `std::logic_error` for the surface of an output, which shows on its own display.
    [[nodiscard]] const std::optional<std::array<math::Vec2, 4>>& getScreenCorners() const noexcept {
        return screenCorners;
    }
    void setScreenCorners(const std::optional<std::array<math::Vec2, 4>>& value);

    // Gives a surface of a render target a new size in pixels, scale and safe area, with a new target. Throws `std::invalid_argument` as the constructor does, and `std::logic_error` for the surface of an output, whose output sets them.
    void reshape(const Options& value);

    // Hands the surface a pointer in its UI units, such as where a ray from a camera meets a panel that shows the surface, which the GUIs of the surface hear in the next frame of the UI. Throws `std::invalid_argument` for a position that is not finite.
    void pointer(const PointerEvent& event);

    // Moves the pointers that the app handed the surface since the last frame into the storage of the UI, which the next call reuses.
    void takePointers(std::vector<PointerEvent>& out);

    // Whether the surface ended, as the app closed it or its output closed, after which its GUIs leave it and it draws no more.
    [[nodiscard]] bool isClosed() const noexcept;
    void close() noexcept {
        closed = true;
    }

  private:
    static void checkOptions(const Options& value);

    graphics::Device& graphics;
    Options options;
    std::shared_ptr<platform::Output> output;
    graphics::RenderTarget target;
    std::vector<PointerEvent> pointers;
    std::optional<std::array<math::Vec2, 4>> screenCorners;
    bool decorative = false;
    bool closed = false;
};

} // namespace haylen::ui
