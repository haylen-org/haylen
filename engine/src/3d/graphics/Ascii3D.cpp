#include "haylen/3d/graphics/Ascii3D.hpp"

#include <array>
#include <format>
#include <stdexcept>

#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void Ascii3D::Options::check() const {
    if (!(size >= kMinSize && size <= kMaxSize)) {
        throw std::invalid_argument(std::format("The size of the characters of a view must be from {} to {} points.", kMinSize, kMaxSize));
    }

    if (!(strength >= 0.0F && strength <= 1.0F)) {
        throw std::invalid_argument("The strength of the characters of a view must be a share from 0 to 1.");
    }

    if (glyphCount < 2 || glyphCount > kMaxGlyphs) {
        throw std::invalid_argument(std::format("The count of the glyphs in the texture of the characters of a view must be from 2 to {}.", kMaxGlyphs));
    }

    math::ColorCheck::check(ink, "ink", "the characters of a view");
    math::ColorCheck::check(paper, "paper", "the characters of a view");
}

Ascii3D::Ascii3D(graphics::Device& device) : Ascii3D(device, Options{}) {}

Ascii3D::Ascii3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "ascii3d", .stage = Stage::Output}), options(value) {
    options.check();
}

const Ascii3D::Options& Ascii3D::getOptions() const noexcept {
    return options;
}

void Ascii3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Ascii3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Ascii3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.strength > 0.0F;
}

std::vector<std::string> Ascii3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The characters join cells of at most {} pixels across the tiles.", reach)};
}

Ascii3D::Result Ascii3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("cells", std::array{chosen.size, chosen.colored ? 1.0F : 0.0F, chosen.glyphs.isValid() ? static_cast<float>(chosen.glyphCount) : 0.0F, chosen.strength});
    material.set("ink_color", encodeOutput(frame, chosen.ink));
    material.set("paper_color", encodeOutput(frame, chosen.paper));
    material.setTexture("glyphs", chosen.glyphs);
    return draw(frame);
}

} // namespace haylen::graphics3d
