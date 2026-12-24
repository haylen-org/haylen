#include "2d/graphics/GradientRamps2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::graphics2d {

GradientRamps2D::GradientRamps2D(graphics::Device& graphicsDevice) : device(graphicsDevice) {
    device.follow({.refill = [this] { refill(); }}, lifetime.getLifetime());
}

float GradientRamps2D::getRowCenter(int row) noexcept {
    return (static_cast<float>(row) + 0.5F) / static_cast<float>(kRows);
}

// The ramp depends on the stops alone, since the kind, the angle, the center and the radius only place the ramp over the box.
std::uint64_t GradientRamps2D::hashOf(const graphics::Gradient& gradient) noexcept {
    core::Fnv1a<std::uint64_t> hash;
    for (const graphics::Gradient::Stop& stop : gradient.getStops()) {
        const std::array<float, 5> values{stop.offset, stop.color.r, stop.color.g, stop.color.b, stop.color.a};
        for (const float value : values) {
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }
    }

    return hash.getValue();
}

bool GradientRamps2D::holds(const Row& row, const graphics::Gradient& gradient) noexcept {
    const std::vector<graphics::Gradient::Stop>& stops = gradient.getStops();
    if (row.stops.size() != stops.size()) {
        return false;
    }

    for (std::size_t index = 0; index < stops.size(); ++index) {
        if (row.stops[index].offset != stops[index].offset || row.stops[index].color != stops[index].color) {
            return false;
        }
    }

    return true;
}

int GradientRamps2D::find(const graphics::Gradient& gradient, std::uint64_t frame) {
    if (rows.empty()) {
        rows.resize(kRows);
        pixels.assign(static_cast<std::size_t>(kWidth) * kRows * 4U, 0);
        texture = device.createDynamicTexture(kWidth, kRows, math::Color::transparent(), {.filter = graphics::Texture::Filter::Linear, .announcesLoss = false});
    }

    const std::uint64_t hash = hashOf(gradient);
    for (std::size_t index = 0; index < rows.size(); ++index) {
        Row& row = rows[index];
        if (row.used && row.hash == hash && holds(row, gradient)) {
            row.frame = frame;
            return static_cast<int>(index);
        }
    }

    const int taken = takeRow(frame);
    Row& row = rows[static_cast<std::size_t>(taken)];
    row.stops.assign(gradient.getStops().begin(), gradient.getStops().end());
    row.hash = hash;
    row.frame = frame;
    row.used = true;
    paint(taken, gradient);
    return taken;
}

// A row that no gradient holds goes first, then the row that drew longest ago, and a row that a draw of this frame takes never goes.
int GradientRamps2D::takeRow(std::uint64_t frame) const {
    std::optional<std::size_t> oldest;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const Row& row = rows[index];
        if (!row.used) {
            return static_cast<int>(index);
        }

        if (row.frame != frame && (!oldest || row.frame < rows[*oldest].frame)) {
            oldest = index;
        }
    }

    if (!oldest) {
        throw std::length_error(std::format("The boxes of one frame draw more than {} different gradients, which is the most a frame draws. Share gradients between boxes or draw fewer of them.", kRows));
    }

    return static_cast<int>(*oldest);
}

// The texels hold the straight colors of the gradient from its first stop at the left texel to its last at the right one, which the linear filter blends between.
void GradientRamps2D::paint(int row, const graphics::Gradient& gradient) {
    const std::size_t start = static_cast<std::size_t>(row) * kWidth * 4U;
    for (int texel = 0; texel < kWidth; ++texel) {
        const math::Color color = gradient.getColor(static_cast<float>(texel) / static_cast<float>(kWidth - 1));
        const std::array<float, 4> channels{color.r, color.g, color.b, color.a};
        for (std::size_t channel = 0; channel < channels.size(); ++channel) {
            pixels[start + static_cast<std::size_t>(texel) * 4U + channel] = static_cast<std::uint8_t>(std::lround(std::clamp(channels[channel], 0.0F, 1.0F) * 255.0F));
        }
    }

    const graphics::Device::Region painted{.x = 0, .y = row, .width = kWidth, .height = 1};
    changed = changed ? changed->merged(painted) : painted;
}

void GradientRamps2D::refill() {
    if (texture.isValid()) {
        changed = graphics::Device::Region{.x = 0, .y = 0, .width = kWidth, .height = kRows};
        stage();
    }
}

void GradientRamps2D::stage() {
    if (changed) {
        device.updateTexture(texture, pixels, *changed);
        changed.reset();
    }
}

} // namespace haylen::graphics2d
