#include "haylen/ui/Surface.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/platform/Output.hpp"

namespace haylen::ui {

void Surface::describe(core::TypeBuilder<Surface>& type) {
    type.name("Surface");
    type.property<&Surface::isClosed>("closed", {.flags = {.inspect = true}});
    type.property<&Surface::getPixelDensity>("pixelDensity", {.flags = {.inspect = true}});
    type.property<&Surface::isVisible, &Surface::setVisible>("visible", {.flags = {.inspect = true}});
}

Surface::Surface(graphics::Device& device, const Options& value) : graphics(device), options(value) {
    checkOptions(options);
    target = createTarget();
}

Surface::Surface(graphics::Device& device, std::shared_ptr<platform::Output> shown) : graphics(device), output(std::move(shown)) {
    if (!output) {
        throw std::invalid_argument("The surface of an output needs an output that \"display.open\" opened.");
    }

    options.clear = output->getClearColor();
}

// The target samples smoothly, since the app shows it at any size and angle, such as on a panel that turns in a 3D world. The UI draws it again in every frame, so the app never hears that it came back empty from a lost GPU device.
graphics::RenderTarget Surface::createTarget() const {
    return graphics.createRenderTarget(options.width, options.height, {.filter = graphics::Texture::Filter::Linear, .mipmaps = options.mipmaps}, {.announcesLoss = false});
}

void Surface::checkOptions(const Options& value) {
    if (value.width < 1 || value.height < 1 || value.width > kMaxSide || value.height > kMaxSide) {
        throw std::invalid_argument("A surface of the UI is between 1 and 4096 pixels on each side.");
    }

    if (!std::isfinite(value.pixelDensity) || value.pixelDensity <= 0.0F) {
        throw std::invalid_argument("The pixel density of a surface of the UI, the pixels of one UI unit, must be a finite number above 0.");
    }

    const math::Insets& insets = value.safeInsets;
    const bool finite = std::isfinite(insets.left) && std::isfinite(insets.top) && std::isfinite(insets.right) && std::isfinite(insets.bottom);
    const float width = static_cast<float>(value.width) / value.pixelDensity;
    const float height = static_cast<float>(value.height) / value.pixelDensity;
    if (!finite || insets.left < 0.0F || insets.top < 0.0F || insets.right < 0.0F || insets.bottom < 0.0F || insets.left + insets.right >= width || insets.top + insets.bottom >= height) {
        throw std::invalid_argument("The safe insets of a surface of the UI are numbers of 0 or more that leave room inside the surface.");
    }
}

const graphics::RenderTarget& Surface::getTarget() const noexcept {
    if (output) {
        return output->getTarget();
    }

    return sharedTarget ? *sharedTarget : target;
}

math::Vec2 Surface::getPixelSize() const noexcept {
    if (output) {
        const graphics::RenderTarget& shown = output->getTarget();
        return shown.isValid() ? shown.getTexture().getSize() : math::Vec2{};
    }

    return {static_cast<float>(options.width), static_cast<float>(options.height)};
}

float Surface::getPixelDensity() const noexcept {
    return output ? output->getPixelDensity() : options.pixelDensity;
}

math::Vec2 Surface::getSize() const noexcept {
    const float density = getPixelDensity();
    const math::Vec2 pixels = getPixelSize();
    return {pixels.x / density, pixels.y / density};
}

// The work area of an output is in its points, which are the UI units of its surface.
math::Rect2D Surface::getSafeRect() const noexcept {
    if (output) {
        return output->getWorkArea();
    }

    const math::Vec2 size = getSize();
    const math::Insets& insets = options.safeInsets;
    return {insets.left, insets.top, size.x - insets.left - insets.right, size.y - insets.top - insets.bottom};
}

void Surface::reshape(const Options& value) {
    if (output) {
        throw std::logic_error("The surface of an output takes its size, pixel density and safe area from its output.");
    }

    checkOptions(value);
    const bool resized = value.width != options.width || value.height != options.height;
    const bool remade = resized || value.mipmaps != options.mipmaps;
    options = value;
    if (resized) {
        sharedTarget.reset();
    }

    if (remade) {
        target = createTarget();
    }
}

void Surface::setSharedTarget(const std::optional<graphics::RenderTarget>& value) {
    if (output) {
        throw std::logic_error("The surface of an output draws into the target of its output.");
    }

    if (value && value->isValid() && value->getTexture().getSize() != getPixelSize()) {
        throw std::invalid_argument("The target that a surface of the UI shares must have the size of the surface.");
    }

    sharedTarget = value;
}

void Surface::setScreenCorners(const std::optional<std::array<math::Vec2, 4>>& value) {
    if (output) {
        throw std::logic_error("The surface of an output shows on its own display, so it has no corners on the screen.");
    }

    if (value && std::ranges::any_of(*value, [](math::Vec2 corner) { return !std::isfinite(corner.x) || !std::isfinite(corner.y); })) {
        throw std::invalid_argument("The corners of a surface of the UI on the screen must be finite.");
    }

    screenCorners = value;
}

void Surface::setScreenMap(ScreenMap value) {
    if (output) {
        throw std::logic_error("The surface of an output shows on its own display, so it has no place on the screen.");
    }

    screenMap = std::move(value);
}

void Surface::checkPointer(const PointerEvent& event) {
    if (!std::isfinite(event.position.x) || !std::isfinite(event.position.y)) {
        throw std::invalid_argument("The position of a pointer on a surface of the UI must be finite.");
    }
}

void Surface::pointer(const PointerEvent& event) {
    checkPointer(event);
    pointers.push_back(event);
    if (event.inputTime == 0.0) {
        pointers.back().inputTime = platform::InputClock::toSeconds(platform::InputClock::now());
    }
}

bool Surface::isClosed() const noexcept {
    return closed || (output && output->getState() == platform::Output::State::Closed);
}

void Surface::takePointers(std::vector<PointerEvent>& out) {
    out.clear();
    std::swap(out, pointers);
}

} // namespace haylen::ui
