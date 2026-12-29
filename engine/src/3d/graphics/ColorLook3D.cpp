#include "haylen/3d/graphics/ColorLook3D.hpp"

#include <array>
#include <stdexcept>

#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void ColorLook3D::Options::check() const {
    if (!(strength >= 0.0F && strength <= 1.0F)) {
        throw std::invalid_argument("The strength of a color look must be a share from 0 to 1.");
    }

    math::ColorCheck::check(color, "color", "a color look");
    math::ColorCheck::check(fade, "fade", "a color look");
}

ColorLook3D::ColorLook3D(graphics::Device& device) : ColorLook3D(device, Options{}) {}

ColorLook3D::ColorLook3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "colorlook3d", .stage = Stage::Output}), options(value) {
    options.check();
}

const ColorLook3D::Options& ColorLook3D::getOptions() const noexcept {
    return options;
}

void ColorLook3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void ColorLook3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool ColorLook3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return (chosen.look != Look::None && chosen.strength > 0.0F) || chosen.fade.a > 0.0F;
}

ColorLook3D::Result ColorLook3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    if ((chosen.look == Look::None || chosen.strength == 0.0F) && chosen.fade.a == 0.0F) {
        return keep(frame);
    }

    PostMaterial3D& material = prepareMaterial(frame);
    material.set("look", std::array{static_cast<float>(chosen.look), chosen.strength, 0.0F, 0.0F});
    material.set("tone", encodeOutput(frame, chosen.color));
    material.set("cover", encodeOutput(frame, chosen.fade));
    return draw(frame);
}

} // namespace haylen::graphics3d
