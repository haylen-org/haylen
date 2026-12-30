#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::platform {
class Output;
}

namespace haylen::ui {

// A place besides the screen where GUIs draw, with its own size, pixel density, safe area, focus and input: a render target that the app shows anywhere, such as on a panel in a 3D world, which takes the pointer that the app hands it, or an output of the app on another display, whose window hands it the pointer where the platform reports it. The GUIs that mount on a surface lay out in its area and draw into its target in every frame of the UI. `Ui::createSurface` makes one.
class Surface final : public std::enable_shared_from_this<Surface> {
  public:
    // The size of a render target in pixels, the pixels of one UI unit, the insets of its safe area in UI units, the color that its target clears to before the GUIs draw, and whether the target keeps mipmaps, which the UI makes after each draw, so what shows it small or at an angle samples it cleanly.
    struct Options {
        int width = 0;
        int height = 0;
        float pixelDensity = 1.0F;
        math::Insets safeInsets{};
        math::Color clear = math::Color::transparent();
        bool mipmaps = false;
    };

    // Where a point of the surface in its UI units shows on the screen, in the design coordinates of the screen, or nothing for a point that shows nowhere, such as one behind the camera.
    using ScreenMap = std::function<std::optional<math::Vec2>(math::Vec2)>;

    // The longest side of the target of a surface in pixels.
    static constexpr int kMaxSide = 4096;

    // Makes a surface of a render target of the device. Throws `std::invalid_argument` for a side that is not between 1 and `kMaxSide`, a pixel density that is not a finite number above 0 or insets that leave no room.
    Surface(graphics::Device& device, const Options& options);

    // Makes the surface of an output, which takes the target, the pixel density and the work area of the output in every frame.
    Surface(graphics::Device& device, std::shared_ptr<platform::Output> output);

    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;

    static void describe(core::TypeBuilder<Surface>& type);

    // The target that the GUIs draw into, which is invalid while an output does not show.
    [[nodiscard]] const graphics::RenderTarget& getTarget() const noexcept;

    // The output of a surface of an output, or null.
    [[nodiscard]] const std::shared_ptr<platform::Output>& getOutput() const noexcept {
        return output;
    }

    // The size of the target in pixels and in UI units, the pixels of one UI unit and the safe area in UI units from the top left corner.
    [[nodiscard]] math::Vec2 getPixelSize() const noexcept;
    [[nodiscard]] float getPixelDensity() const noexcept;
    [[nodiscard]] math::Vec2 getSize() const noexcept;
    [[nodiscard]] math::Rect2D getSafeRect() const noexcept;

    [[nodiscard]] bool hasMipmaps() const noexcept {
        return options.mipmaps;
    }

    [[nodiscard]] math::Color getClearColor() const noexcept {
        return options.clear;
    }
    void setClearColor(math::Color value) noexcept {
        options.clear = value;
    }

    // The name that the development tools show the surface by, such as `door panel`, which is empty at first.
    [[nodiscard]] const std::string& getName() const noexcept {
        return name;
    }
    void setName(std::string value) noexcept {
        name = std::move(value);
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

    // The map of the points of the surface onto the screen, for a target that shows on something other than a flat rectangle, such as a curved panel, which takes the place of the corners while it is set, or null. Throws `std::logic_error` for the surface of an output.
    [[nodiscard]] const ScreenMap& getScreenMap() const noexcept {
        return screenMap;
    }
    void setScreenMap(ScreenMap value);

    // Whether anyone sees what the surface shows, which the app turns off while its target shows nowhere, such as a panel behind the camera: its GUIs then keep their state and the target its last image, and neither costs a frame.
    [[nodiscard]] bool isVisible() const noexcept {
        return visible;
    }
    void setVisible(bool value) noexcept {
        visible = value;
    }

    // Draws the GUIs into a target of the caller in place of that of the surface from the next frame on, such as the image that a composition layer of XR hands out for the frame, or into its own again with nothing. While the caller hands an invalid target, the GUIs do not draw. Throws `std::invalid_argument` for a target whose size is not that of the surface, and `std::logic_error` for the surface of an output.
    void setSharedTarget(const std::optional<graphics::RenderTarget>& value);

    // Gives a surface of a render target a new size in pixels, pixel density and safe area, with a new target. Throws `std::invalid_argument` as the constructor does, and `std::logic_error` for the surface of an output, whose output sets them.
    void reshape(const Options& value);

    // Hands the surface a pointer in its UI units, such as where a ray from a camera meets a panel that shows the surface, which the GUIs of the surface hear in the next frame of the UI. Throws `std::invalid_argument` for a position that is not finite.
    void pointer(const PointerEvent& event);

    // Throws `std::invalid_argument` for a pointer whose position is not finite.
    static void checkPointer(const PointerEvent& event);

    // Whether pointers that the app handed the surface wait for the next frame of the UI.
    [[nodiscard]] bool hasPointers() const noexcept {
        return !pointers.empty();
    }

    // Moves the pointers that the app handed the surface since the last frame into the storage of the UI, which the next call reuses.
    void takePointers(std::vector<PointerEvent>& out);

    // Whether the surface ended, as the app closed it or its output closed, after which its GUIs leave it and it draws no more.
    [[nodiscard]] bool isClosed() const noexcept;
    void close() noexcept {
        closed = true;
    }

  private:
    // The UI that shows the surface tells it the moment of the input of the app.
    friend class SurfaceRunner;

    static void checkOptions(const Options& value);
    [[nodiscard]] graphics::RenderTarget createTarget() const;

    graphics::Device& graphics;
    Options options;
    std::shared_ptr<platform::Output> output;
    std::string name;
    graphics::RenderTarget target;
    std::optional<graphics::RenderTarget> sharedTarget;
    std::vector<PointerEvent> pointers;
    platform::InputClock::Source inputClock = &platform::InputClock::now;
    std::optional<std::array<math::Vec2, 4>> screenCorners;
    ScreenMap screenMap;
    bool visible = true;
    bool decorative = false;
    bool closed = false;
};

} // namespace haylen::ui
