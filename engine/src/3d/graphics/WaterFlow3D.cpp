#include "3d/graphics/WaterFlow3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/graphics/Device.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

void WaterFlow3D::check(const Water3D::Flow& flow, int maxTextureSize) {
    const auto columns = static_cast<std::size_t>(std::max(flow.columns, 0));
    const bool mapped = !flow.map.empty() || flow.columns != 0;
    const bool rows = columns > 0 && !flow.map.empty() && flow.map.size() % columns == 0;
    const bool flowing = std::ranges::all_of(flow.map, [](math::Vec2 each) { return std::isfinite(each.x) && std::isfinite(each.y); });
    const bool sized = std::isfinite(flow.size.x) && std::isfinite(flow.size.y) && flow.size.x > 0.0F && flow.size.y > 0.0F;
    if (!std::isfinite(flow.velocity.x) || !std::isfinite(flow.velocity.y) || (mapped && (!rows || !flowing || !sized || !flow.center.isFinite()))) {
        throw std::invalid_argument("The flow of the water needs a finite velocity, and a map holds finite velocities that fill rows of \"columns\" each over a finite \"center\" and a \"size\" above zero.");
    }

    const std::size_t lines = mapped ? flow.map.size() / columns : 0;
    const auto most = static_cast<std::size_t>(maxTextureSize);
    if (columns > most || lines > most) {
        throw std::invalid_argument(std::format("The map of the flow of the water holds {} by {} velocities, more than the {} along a side that a texture of this device holds.", columns, lines, maxTextureSize));
    }

    const auto fast = std::ranges::find_if(flow.map, [](math::Vec2 each) { return std::max(std::abs(each.x), std::abs(each.y)) > kMaxSpeed; });
    if (fast != flow.map.end()) {
        throw std::invalid_argument(std::format("The map of the flow of the water holds velocities of at most {:.0f} meters per second along each axis, not {:.0f}.", kMaxSpeed, std::max(std::abs(fast->x), std::abs(fast->y))));
    }
}

WaterFlow3D::WaterFlow3D(graphics::Device& device, const Water3D::Flow& flow) : velocity(flow.velocity) {
    if (flow.map.empty()) {
        return;
    }

    std::vector<std::uint16_t> texels;
    texels.reserve(flow.map.size() * 4);
    for (const math::Vec2 each : flow.map) {
        texels.insert(texels.end(), {math::HalfFloat::fromFloat(each.x), math::HalfFloat::fromFloat(each.y), std::uint16_t{0}, std::uint16_t{0}});
    }

    const int rows = static_cast<int>(flow.map.size()) / flow.columns;
    const std::array levels{std::as_bytes(std::span(texels))};
    graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear};
    options.setWrap(graphics::Texture::Wrap::Clamp);
    map = device.createTexture({.width = flow.columns, .height = rows, .format = gpu::Device::PixelFormat::Rgba16Float, .levels = levels}, options);

    const math::Vec2 scale{static_cast<float>(flow.columns - 1) / static_cast<float>(flow.columns), static_cast<float>(rows - 1) / static_cast<float>(rows)};
    const math::Vec2 middle{flow.center.x / flow.size.x, flow.center.z / flow.size.y};
    place = {scale.x / flow.size.x, scale.y / flow.size.y, 0.5F - middle.x * scale.x, 0.5F - middle.y * scale.y};
}

} // namespace haylen::graphics3d
