#include "3d/graphics/GltfProcedurals3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/GltfPixels3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/ColorSpace.hpp"

namespace haylen::graphics3d {

GltfProcedurals3D::GltfProcedurals3D(const gltf::GltfDocument3D& source, const graphics::ImageDecoders& imageDecoders, const Options& paintingOptions) : document(source), decoders(imageDecoders), options(paintingOptions), programs(source) {}

const GltfProcedurals3D::Painting* GltfProcedurals3D::paint(const gltf::GltfMaterial3D::TextureInfo& info, std::size_t material, graphics::Texture::ColorSpace colorSpace) {
    const std::optional<std::size_t> graph = GltfTexturePrograms3D::findGraph(info);
    if (!graph) {
        return nullptr;
    }

    try {
        return findPainting(programs.readOutput(info), material, colorSpace);
    } catch (const std::invalid_argument& failure) {
        addNote(std::format("The procedural graph {} of the glTF file \"{}\" does not show, and its textures keep the images of the file: {}", programs.describe(*graph), document.file, failure.what()));
        return nullptr;
    }
}

void GltfProcedurals3D::addNote(std::string sentence) {
    if (std::ranges::find(notes, sentence) == notes.end()) {
        notes.push_back(std::move(sentence));
    }
}

const GltfProcedurals3D::Painting* GltfProcedurals3D::findPainting(const Output& output, std::size_t material, graphics::Texture::ColorSpace colorSpace) {
    const Program& program = programs.compile(output);
    const Area area = program.getCoordinates() ? measureArea(material, *program.getCoordinates()) : Area{};
    for (const Entry& entry : entries) {
        if (entry.output == output && entry.colorSpace == colorSpace && entry.area == area) {
            return entry.painting.get();
        }
    }

    auto painting = std::make_unique<const Painting>(makePainting(output.graph, program, area, colorSpace));
    entries.push_back({.output = output, .colorSpace = colorSpace, .area = area, .painting = std::move(painting)});
    return entries.back().painting.get();
}

GltfProcedurals3D::Pictures GltfProcedurals3D::readPictures(const Program& program) {
    Pictures pictures;
    for (const std::size_t texture : program.getTextures()) {
        const std::optional<std::size_t> image = texture < document.textures.size() ? document.textures[texture].getImage() : std::nullopt;
        if (!image) {
            throw std::invalid_argument(std::format("it reads the texture {}, which has no image that Haylen reads.", texture));
        }

        auto found = decoded.find(*image);
        if (found == decoded.end()) {
            found = decoded.emplace(*image, GltfPixels3D::decode(document, *image, decoders)).first;
        }

        pictures.push_back(&found->second);
    }

    return pictures;
}

// A graph whose colors come back after one repeat of the coordinates paints that repeat alone, and any other graph paints all the repeats that the material shows.
GltfProcedurals3D::Painting GltfProcedurals3D::makePainting(std::size_t graph, const Program& program, const Area& area, graphics::Texture::ColorSpace colorSpace) {
    Painting painting;
    const Pictures pictures = readPictures(program);
    if (!program.getCoordinates()) {
        painting.image = paintImage(program, pictures, painting, {1, 1}, colorSpace);
        return painting;
    }

    painting.coordinates = *program.getCoordinates();
    painting.repeats = {repeats(program, pictures, area, {1.0F, 0.0F}), repeats(program, pictures, area, {0.0F, 1.0F})};
    painting.corner = {painting.repeats[0] ? 0.0F : area.corner.x, painting.repeats[1] ? 0.0F : area.corner.y};
    painting.size = {painting.repeats[0] ? 1.0F : area.size.x, painting.repeats[1] ? 1.0F : area.size.y};
    const std::array<int, 2> sides = pickSides(program, painting.size);
    noteReduction(graph, sides, painting.size);
    painting.image = paintImage(program, pictures, painting, sides, colorSpace);
    return painting;
}

void GltfProcedurals3D::noteReduction(std::size_t graph, std::array<int, 2> sides, const math::Vec2& size) {
    const int painted = static_cast<int>(std::min(static_cast<float>(sides[0]) / size.x, static_cast<float>(sides[1]) / size.y));
    if (painted < options.size) {
        addNote(std::format("The procedural graph {} of the glTF file \"{}\" paints {} texels along each side of a repeat of its texture instead of the {} that \"proceduralSize\" asks for, since more would take too much work or a larger texture than Haylen paints.", programs.describe(graph), document.file, painted, options.size));
    }
}

std::array<int, 2> GltfProcedurals3D::pickSides(const Program& program, const math::Vec2& size) {
    const int largest = std::min(kLargestSide, options.largestSide);
    std::array<int, 2> sides{};
    for (std::size_t axis = 0; axis < sides.size(); ++axis) {
        const float wanted = static_cast<float>(options.size) * (axis == 0 ? size.x : size.y);
        sides[axis] = static_cast<int>(std::min(wanted, static_cast<float>(largest)));
    }

    const std::uint64_t texelWork = std::max(program.getWork(), kLeastWork);
    const std::uint64_t allowed = std::min(kPaintingWork, workLeft);
    std::uint64_t work = texelWork * static_cast<std::uint64_t>(sides[0]) * static_cast<std::uint64_t>(sides[1]);
    while (work > allowed && std::max(sides[0], sides[1]) > kSmallestSide) {
        sides = {std::max(sides[0] / 2, 1), std::max(sides[1] / 2, 1)};
        work = texelWork * static_cast<std::uint64_t>(sides[0]) * static_cast<std::uint64_t>(sides[1]);
    }

    if (work > allowed) {
        throw std::invalid_argument("it takes more work than Haylen gives the procedural graphs of one file. Give it fewer nodes or fewer octaves of noise.");
    }

    workLeft -= work;
    return sides;
}

// The whole repeats around the coordinates of every primitive that draws with the material, in the file or in one of its variants.
const GltfProcedurals3D::Area& GltfProcedurals3D::measureArea(std::size_t material, std::uint32_t set) {
    const std::pair key{material, set};
    if (const auto found = areas.find(key); found != areas.end()) {
        return found->second;
    }

    const std::string attribute = std::format("TEXCOORD_{}", set);
    math::Vec2 least{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec2 most{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (const gltf::GltfMesh3D& mesh : document.meshes) {
        for (const gltf::GltfMesh3D::Primitive& primitive : mesh.primitives) {
            const bool draws = primitive.material == material || std::ranges::find(primitive.variantMaterials, material, &gltf::GltfMesh3D::Primitive::VariantMaterial::material) != primitive.variantMaterials.end();
            const std::optional<std::size_t> accessor = draws ? primitive.findAttribute(attribute) : std::nullopt;
            if (!accessor) {
                continue;
            }

            const std::vector<float> numbers = gltf::AccessorReader3D::readFloats(document, *accessor);
            for (std::size_t vertex = 0; vertex + 1 < numbers.size(); vertex += 2) {
                const math::Vec2 place{numbers[vertex], numbers[vertex + 1]};
                if (place.isFinite()) {
                    least = math::Vec2::min(least, place);
                    most = math::Vec2::max(most, place);
                }
            }
        }
    }

    Area area;
    if (least.x <= most.x) {
        // A coordinate a hair past a repeat, as tools round them, takes no repeat of its own.
        constexpr math::Vec2 kSlack{1e-3F, 1e-3F};
        area.corner = math::Vec2::floor(least + kSlack);
        const math::Vec2 end = -math::Vec2::floor(-(most - kSlack));
        area.size = math::Vec2::max(end - area.corner, {1.0F, 1.0F});
    }

    return areas.emplace(key, area).first->second;
}

// The places follow a sequence that fills the area evenly without a grid, which a regular pattern would hide in.
bool GltfProcedurals3D::repeats(const Program& program, const Pictures& pictures, const Area& area, math::Vec2 step) {
    std::vector<math::Vec2> places(kProbes);
    std::vector<math::Vec2> moved(kProbes);
    math::Vec2 share{0.5F, 0.5F};
    for (std::size_t probe = 0; probe < kProbes; ++probe) {
        share += {0.7548777F, 0.5698403F};
        share -= math::Vec2::floor(share);
        places[probe] = area.corner + area.size * share;
        moved[probe] = places[probe] + step;
    }

    std::vector<Texel> memory;
    std::vector<Texel> here(kProbes);
    std::vector<Texel> there(kProbes);
    program.run(places, pictures, memory, here);
    program.run(moved, pictures, memory, there);
    for (std::size_t probe = 0; probe < kProbes; ++probe) {
        for (std::size_t lane = 0; lane < program.getLanes(); ++lane) {
            // A value that is no number differs from every other one.
            if (!(std::abs(here[probe][lane] - there[probe][lane]) <= kProbeTolerance)) {
                return false;
            }
        }
    }

    return true;
}

// Every row is a run of the program of its own, so the image is the same to the bit however the workers share the rows.
graphics::Image GltfProcedurals3D::paintImage(const Program& program, const Pictures& pictures, const Painting& place, std::array<int, 2> sides, graphics::Texture::ColorSpace colorSpace) const {
    const auto width = static_cast<std::size_t>(sides[0]);
    const auto height = static_cast<std::size_t>(sides[1]);
    const std::size_t lanes = program.getLanes();
    const bool isColor = colorSpace == graphics::Texture::ColorSpace::Srgb;
    const math::Vec2 texel = place.size / math::Vec2{static_cast<float>(width), static_cast<float>(height)};
    std::vector<std::uint8_t> pixels(width * height * 4);
    // clang-format off
    const auto paintRows = [&](std::size_t begin, std::size_t end) {
        std::vector<math::Vec2> points(width);
        std::vector<Texel> memory;
        std::vector<Texel> row(width);
        for (std::size_t y = begin; y < end; ++y) {
            for (std::size_t x = 0; x < width; ++x) {
                points[x] = place.corner + texel * math::Vec2{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
            }

            program.run(points, pictures, memory, row);
            for (std::size_t x = 0; x < width; ++x) {
                // One number shows gray, two show red and green, and only a fourth one is an alpha.
                const Texel& value = row[x];
                const std::span<std::uint8_t> pixel = std::span(pixels).subspan((y * width + x) * 4, 4);
                pixel[0] = encode(value[0], isColor);
                pixel[1] = encode(value[1], isColor);
                pixel[2] = lanes == 2 ? std::uint8_t{0} : encode(value[2], isColor);
                pixel[3] = lanes == 4 ? encode(value[3], false) : std::uint8_t{255};
            }
        }
    };
    // clang-format on
    if (options.jobs != nullptr) {
        options.jobs->parallelFor(0, height, kRowGrain, paintRows);
    } else {
        paintRows(0, height);
    }

    return {sides[0], sides[1], std::move(pixels)};
}

// A value that is no number shows black.
std::uint8_t GltfProcedurals3D::encode(float value, bool isColor) noexcept {
    const float held = value > 0.0F ? std::min(value, 1.0F) : 0.0F;
    return static_cast<std::uint8_t>(std::lround((isColor ? math::ColorSpace::encodeSrgb(held) : held) * 255.0F));
}

} // namespace haylen::graphics3d
