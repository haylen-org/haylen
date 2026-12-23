#include "3d/graphics/SvgWriter3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <utility>

#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

SvgWriter3D::SvgWriter3D(const SvgExport3D& settings, const math::Mat4& matrix) : options(settings), projection(matrix) {
    text = std::format("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{0}\" height=\"{1}\" viewBox=\"0 0 {0} {1}\">\n", options.width, options.height);
    if (options.background) {
        std::format_to(std::back_inserter(text), "<rect width=\"{}\" height=\"{}\" fill=\"{}\" fill-opacity=\"{:.3f}\"/>\n", options.width, options.height, getColor(*options.background), std::clamp(options.background->a, 0.0F, 1.0F));
    }

    text += "<g stroke-linejoin=\"round\" stroke-linecap=\"round\">\n";
}

math::Vec2 SvgWriter3D::project(const math::Mat4& projection, const SvgExport3D& options, math::Vec3 point) noexcept {
    const math::Vec4 clip = projection * math::Vec4::fromVec3(point, 1.0F);
    return {(clip.x / clip.w * 0.5F + 0.5F) * static_cast<float>(options.width), (0.5F - clip.y / clip.w * 0.5F) * static_cast<float>(options.height)};
}

void SvgWriter3D::add(const ViewFace3D& face) {
    std::string color = getColor(face.color);
    const float alpha = std::clamp(face.color.a, 0.0F, 1.0F);
    if (color != fill || alpha != opacity || alpha < 1.0F) {
        flush();
        fill = std::move(color);
        opacity = alpha;
    }

    std::string lines;
    for (std::size_t index = 0; index < face.corners.size(); ++index) {
        const ViewFace3D::Corner& corner = face.corners[index];
        addPoint(path, index == 0 ? 'M' : 'L', corner.point);
        if (corner.edge && options.edgeWidth > 0.0F) {
            addPoint(lines, 'M', corner.point);
            addPoint(lines, 'L', face.corners[(index + 1) % face.corners.size()].point);
        }
    }

    path += 'Z';
    if (!lines.empty()) {
        flush();
        std::format_to(std::back_inserter(text), "<path d=\"{}\" fill=\"none\" stroke=\"{}\" stroke-opacity=\"{:.3f}\" stroke-width=\"{:.3f}\"/>\n", lines, getColor(options.edgeColor), std::clamp(options.edgeColor.a, 0.0F, 1.0F), options.edgeWidth);
    }
}

std::string SvgWriter3D::finish() {
    flush();
    text += "</g>\n</svg>\n";
    return std::exchange(text, {});
}

void SvgWriter3D::flush() {
    if (path.empty()) {
        return;
    }

    if (opacity < 1.0F) {
        std::format_to(std::back_inserter(text), "<path d=\"{}\" fill=\"{}\" fill-opacity=\"{:.3f}\"/>\n", path, fill, opacity);
    } else {
        std::format_to(std::back_inserter(text), "<path d=\"{0}\" fill=\"{1}\" stroke=\"{1}\" stroke-width=\"{2}\"/>\n", path, fill, kSeam);
    }

    path.clear();
}

void SvgWriter3D::addPoint(std::string& target, char command, math::Vec3 point) const {
    const math::Vec2 place = project(projection, options, point);
    target += command;
    addNumber(target, place.x);
    target += ' ';
    addNumber(target, place.y);
}

// Hundredths of a unit keep every line in its place at any zoom that a page is read at.
void SvgWriter3D::addNumber(std::string& target, float value) {
    std::format_to(std::back_inserter(target), "{:.2f}", value);
}

std::string SvgWriter3D::getColor(const math::Color& color) {
    const std::uint32_t packed = color.toRgba8();
    return std::format("#{:02x}{:02x}{:02x}", packed & 0xFFU, (packed >> 8U) & 0xFFU, (packed >> 16U) & 0xFFU);
}

} // namespace haylen::graphics3d
