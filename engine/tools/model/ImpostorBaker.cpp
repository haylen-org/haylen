#include "model/ImpostorBaker.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>

#include "3d/graphics/ImpostorViews3D.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Color.hpp"
#include "model/EncoderThreads.hpp"
#include "model/OutputFile.hpp"

namespace haylen::tools::model {

void ImpostorBaker::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("ImpostorBake");
    type.field<&Options::views>("views", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = gltf::Material::Impostor::kMinViews, .max = gltf::Material::Impostor::kMaxViews, .step = 1.0}, .unit = "views", .hint = "The views along each side of their square grid, where more views turn the model in smaller steps."});
    type.field<&Options::viewSize>("viewSize", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 16.0, .max = 1024.0, .step = 1.0}, .unit = "pixels", .hint = "The pixels along each side of a view, about as many as the model spans on the screen where the impostor takes over."});
    type.field<&Options::hemisphere>("hemisphere", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the views look from above the horizon alone, for a model that no camera sees from below."});
    type.defaults();
}

ImpostorBaker::Result ImpostorBaker::bake(const Request& request) {
    const Options& options = request.options;
    const std::size_t side = options.views * options.viewSize;
    if (side > static_cast<std::size_t>(graphics::Image::kMaxSide)) {
        throw std::invalid_argument(std::format("The {} views of {} pixels along each side make images of {} pixels, longer than the {} pixels that an image holds. Bake fewer views or smaller ones.", options.views, options.viewSize, side, graphics::Image::kMaxSide));
    }

    const std::filesystem::path output = placeOutput(request);
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    const gltf::Document document = gltf::Reader::read(*package, request.model);
    const graphics3d::ModelData3D data = graphics3d::ModelData3D::fromGltfWithoutImages(document);
    const ModelSurfaces model(document, data, request.node);
    ImpostorFile::Content content = drawViews(model, options);
    content.name = request.node.empty() ? std::filesystem::path(request.model).stem().string() : request.node;
    const std::vector<std::uint8_t> bytes = ImpostorFile::encode(document, content);
    OutputFile::write(output, bytes);
    return {.triangles = model.getTriangles().size(), .views = options.views * options.views, .imageSize = side, .bytes = bytes.size()};
}

// The sphere of the views leaves a pixel free around the model, so no filter reads the edge of a view.
ImpostorFile::Content ImpostorBaker::drawViews(const ModelSurfaces& model, const Options& options) {
    const auto pixels = static_cast<float>(options.viewSize);
    const int side = static_cast<int>(options.views * options.viewSize);
    ImpostorFile::Content content{.views = static_cast<std::uint32_t>(options.views), .hemisphere = options.hemisphere, .unlit = model.isUnlit(), .box = model.getBox(), .radius = model.getRadius() * pixels / (pixels - 2.0F), .emissionStrength = model.getEmissionStrength(), .colors = graphics::Image(side, side), .normals = graphics::Image(side, side)};
    Canvas canvas{.colors = content.colors.getWritablePixels(), .normals = content.normals.getWritablePixels()};
    if (!content.unlit) {
        content.surfaces = graphics::Image(side, side);
        canvas.surfaces = content.surfaces.getWritablePixels();
    }

    if (content.emissionStrength > 0.0F) {
        canvas.emissions = content.emissions.emplace(side, side).getWritablePixels();
    }

    const graphics3d::ImpostorViews3D views(options.views, options.hemisphere);
    const std::size_t count = options.views * options.views;
    const auto threads = static_cast<unsigned>(std::min<std::size_t>(EncoderThreads::getCount(), count));
    std::atomic<std::size_t> next = 0;
    // clang-format off
    EncoderThreads::run(threads, [&](unsigned) {
        ImpostorRasterizer rasterizer(model, options.viewSize, content.radius);
        for (std::size_t view = next++; view < count; view = next++) {
            const graphics3d::ImpostorViews3D::Frame frame = views.getFrame(view % options.views, view / options.views);
            placeView(canvas, options, content.emissionStrength, rasterizer.draw(frame), view);
        }
    });
    // clang-format on
    return content;
}

void ImpostorBaker::placeView(const Canvas& canvas, const Options& options, float emissionStrength, std::span<const ImpostorRasterizer::Pixel> pixels, std::size_t view) {
    static constexpr math::Vec3 kHalf{0.5F, 0.5F, 0.5F};
    const std::size_t left = view % options.views * options.viewSize;
    const std::size_t top = view / options.views * options.viewSize;
    for (std::size_t index = 0; index < pixels.size(); ++index) {
        const ImpostorRasterizer::Pixel& pixel = pixels[index];
        const std::size_t row = top + index / options.viewSize;
        const std::size_t place = row * options.views * options.viewSize + left + index % options.viewSize;
        writePixel(canvas.colors, place, encodeLight(pixel.look.color), pixel.coverage);
        writePixel(canvas.normals, place, pixel.look.normal * 0.5F + kHalf, pixel.height * 0.5F + 0.5F);
        if (!canvas.surfaces.empty()) {
            writePixel(canvas.surfaces, place, pixel.look.surface, 1.0F);
        }

        if (!canvas.emissions.empty()) {
            writePixel(canvas.emissions, place, encodeLight(pixel.look.emission / emissionStrength), 1.0F);
        }
    }
}

void ImpostorBaker::writePixel(std::span<std::uint8_t> bytes, std::size_t place, math::Vec3 values, float alpha) {
    const std::array<float, 4> channels{values.x, values.y, values.z, alpha};
    for (std::size_t channel = 0; channel < channels.size(); ++channel) {
        bytes[place * channels.size() + channel] = static_cast<std::uint8_t>(std::lround(std::clamp(channels[channel], 0.0F, 1.0F) * 255.0F));
    }
}

math::Vec3 ImpostorBaker::encodeLight(math::Vec3 light) noexcept {
    const math::Color encoded = math::Color::fromLinear({light.x, light.y, light.z, 1.0F});
    return {encoded.r, encoded.g, encoded.b};
}

std::filesystem::path ImpostorBaker::placeOutput(const Request& request) {
    const std::filesystem::path name(request.output);
    if (name.extension() != ".glb") {
        throw std::invalid_argument(std::format("The output \"{}\" is no GLB file. Name a \".glb\" file.", request.output));
    }

    const std::filesystem::path path = request.app / "content" / name;
    std::filesystem::create_directories(path.parent_path());
    return path;
}

} // namespace haylen::tools::model
