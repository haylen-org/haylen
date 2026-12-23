#include "model/LightmapBaker.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/gltf/FormatNames.hpp"
#include "3d/gltf/NodeNames.hpp"
#include "3d/graphics/GltfEnvironment3D.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "model/EncoderThreads.hpp"
#include "model/GltfFileWriter.hpp"
#include "model/LightmapFilter.hpp"
#include "model/LightmapTexels.hpp"
#include "model/ModelSurfaces.hpp"
#include "model/SampleSequence.hpp"

namespace haylen::tools::model {

void LightmapBaker::Options::describe(core::TypeBuilder<Options>& type) {
    type.name("LightmapBake");
    type.field<&Options::density>("density", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.01, .max = 1024.0, .step = 1.0}, .unit = "texels per meter", .hint = "The texels of the lightmap for each meter of a surface, where more texels keep finer shadows."});
    type.field<&Options::size>("size", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 64.0, .max = 8192.0, .step = 1.0}, .unit = "texels", .hint = "The longest side of a page."});
    type.field<&Options::samples>("samples", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 64.0, .max = 65536.0, .step = 1.0}, .unit = "samples", .hint = "The paths of light that each texel follows, where more of them take longer and leave less noise."});
    type.field<&Options::bounces>("bounces", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 64.0, .step = 1.0}, .unit = "bounces", .hint = "The most surfaces that light bounces off on its way."});
    type.field<&Options::lightRadius>("lightRadius", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 100.0, .step = 0.01}, .unit = "meters", .hint = "The radius of the source of the point and spot lights, where a larger source throws softer shadows."});
    type.field<&Options::skyIntensity>("skyIntensity", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1000000.0, .step = 0.1}, .hint = "The factor of the light of the sky."});
    type.field<&Options::threads>("threads", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1024.0, .step = 1.0}, .unit = "threads", .hint = "The threads that the bake runs on, every processor of the machine with 0."});
    type.defaults();
}

LightmapBaker::Result LightmapBaker::bake(const Request& request) {
    checkRequest(request);
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    const gltf::Document document = gltf::Reader::read(*package, request.model);
    checkSource(document);
    graphics3d::ModelData3D model = graphics3d::ModelData3D::fromGltfWithoutImages(document);
    const StillNodes still(document, model, request.moving);
    const LightmapCopies copies(document, model, still, {.density = request.options.density, .size = static_cast<int>(request.options.size)});
    if (copies.getNodes().empty()) {
        const std::string reason = copies.getSkipped().empty() ? std::string("No mesh with a lit material stands still in it") : std::format("The node \"{}\" takes none, since {}", copies.getSkipped().front().name, copies.getSkipped().front().reason);
        throw std::invalid_argument(std::format("The glTF file \"{}\" shows nothing that takes a lightmap. {}.", document.file, reason));
    }

    Lights lights = collectLights(document, model, still, request);

    // What moves neither shadows nor lights what stands still, since the bake holds one moment.
    for (std::size_t node = 0; node < model.nodes.size(); ++node) {
        if (!still.isStill(node)) {
            model.nodes[node].mesh.reset();
        }
    }

    const ModelSurfaces surfaces(document, model, "");
    const BakeScene scene(surfaces, std::move(lights.lights), readSky(*package, document, request));
    LightmapBaker baker(request, copies, scene);
    const LightmapPages::Layout layout = baker.pack();
    std::vector<LightmapFile::Page> pages;
    for (std::size_t page = 0; page < layout.pages.size(); ++page) {
        pages.push_back(baker.bakePage(layout, page));
    }

    GltfFileWriter original(*package, request.model);
    GltfRepacker::File file = LightmapFile::write(document, original.getJson(), {.meshes = copies.getMeshes(), .nodes = copies.getNodes(), .layout = layout, .pages = pages, .lights = lights.nodes});
    Result result{.lights = lights.nodes.size(), .texels = baker.texels, .pages = layout.pages, .skipped = {copies.getSkipped().begin(), copies.getSkipped().end()}};
    for (const LightmapCopies::Node& node : copies.getNodes()) {
        result.copies += node.copies.size();
    }

    result.bytes = GltfRepacker::save(std::move(file), request.app / "content" / std::filesystem::path(request.output));
    return result;
}

// The images and the buffers that a ".gltf" file names lie beside it, so the output finds them only in the folder of the model.
void LightmapBaker::checkRequest(const Request& request) {
    const std::filesystem::path model(request.model);
    const std::filesystem::path output(request.output);
    if (output.extension() != ".glb" && output.extension() != ".gltf") {
        throw std::invalid_argument(std::format("The output \"{}\" is no glTF file. Name a \".glb\" or a \".gltf\" file.", request.output));
    }

    if (output.lexically_normal().parent_path() != model.lexically_normal().parent_path()) {
        throw std::invalid_argument(std::format("The output \"{}\" lies in another folder than the model \"{}\", whose files it names. Write it beside the model.", request.output, request.model));
    }

    if (output.lexically_normal() == model.lexically_normal()) {
        throw std::invalid_argument(std::format("The output \"{}\" is the model itself, which the next bake reads again. Name another file beside it.", request.output));
    }

    if (!request.sky.empty() && request.skyColor) {
        throw std::invalid_argument("A bake takes one sky. Give \"--sky\" or \"--sky-color\".");
    }
}

void LightmapBaker::checkSource(const gltf::Document& document) {
    if (std::ranges::find(document.extensionsUsed, gltf::FormatNames::kLightmap) != document.extensionsUsed.end()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" holds lightmaps already, and the lights that they hold are gone from it. Bake the model that it was baked from.", document.file));
    }
}

// The light of a profile that stands beside another light of its node hangs on a node of its own after those of the file, under the node that places it.
LightmapBaker::Lights LightmapBaker::collectLights(const gltf::Document& document, const graphics3d::ModelData3D& model, const StillNodes& still, const Request& request) {
    std::vector<bool> kept(document.nodes.size());
    for (const std::string& name : request.realTime) {
        const std::size_t node = gltf::NodeNames::find(document.nodes, name, document.file);
        if (!document.nodes[node].light && !document.nodes[node].profileLight) {
            throw std::invalid_argument(std::format("The node \"{}\" of the glTF file \"{}\" holds no light. Name the nodes of the lights that stay out of the lightmaps.", name, document.file));
        }

        kept[node] = true;
    }

    Lights lights;
    for (std::size_t index = 0; index < model.nodes.size(); ++index) {
        const graphics3d::ModelData3D::Node& node = model.nodes[index];
        const std::size_t source = index < document.nodes.size() ? index : *node.parent;
        const std::optional<std::size_t> own = document.nodes[source].light;
        if (!node.light || !still.isStill(index) || kept[source] || (own && still.changesLight(*own))) {
            continue;
        }

        lighting3d::Light3D light = *node.light;
        const math::Mat4& matrix = still.getMatrix(index);
        light.position = matrix.getTranslation();
        light.direction = matrix.applyVector({0.0F, 0.0F, -1.0F});
        light.widthAxis = matrix.applyVector({1.0F, 0.0F, 0.0F});
        light.sourceRadius = light.type == lighting3d::Light3D::Type::Directional ? light.sourceRadius : request.options.lightRadius;
        if (light.direction == math::Vec3{} || light.widthAxis == math::Vec3{}) {
            continue;
        }

        lights.lights.push_back({.name = document.nodes[source].name, .light = lighting3d::Light3D::check(light)});
        if (lights.nodes.empty() || lights.nodes.back() != source) {
            lights.nodes.push_back(source);
        }
    }

    std::ranges::sort(lights.nodes);
    const auto repeated = std::ranges::unique(lights.nodes);
    lights.nodes.erase(repeated.begin(), repeated.end());
    return lights;
}

BakedSky LightmapBaker::readSky(const io::Package& package, const gltf::Document& document, const Request& request) {
    const float intensity = request.options.skyIntensity;
    if (request.skyColor) {
        const math::Color color = request.skyColor->getLinear();
        return BakedSky(math::Vec3{color.r, color.g, color.b} * intensity);
    }

    if (!request.sky.empty()) {
        return {readPanorama(package, request.sky), math::Vec3{intensity, intensity, intensity}};
    }

    const std::optional<std::size_t> found = graphics3d::GltfEnvironment3D::findLight(document);
    if (!found) {
        return BakedSky(math::Vec3{});
    }

    const gltf::ImageLight& light = document.imageLights[*found];
    const graphics::ImageDecoders decoders;
    std::array<BakedSky::Image, 6> faces;
    for (std::size_t face = 0; face < faces.size(); ++face) {
        faces[face] = makeImage(light.specularImageSize, light.specularImageSize, graphics3d::GltfEnvironment3D::readFaceLight(document, decoders, light.specularImages.front()[face], light.specularImageSize));
    }

    const float strength = light.intensity * intensity;
    return {faces, light.rotation, math::Vec3{strength, strength, strength}};
}

// An image of colors holds the light of its colors in the curve of sRGB.
BakedSky::Image LightmapBaker::readPanorama(const io::Package& package, const std::string& path) {
    const std::vector<std::uint8_t> bytes = package.readAsset(path);
    graphics::ImageDecoder::Decoded decoded = graphics::ImageDecoders{}.decodePixels(bytes, graphics::Image::kMaxSide, path);
    if (decoded.light.empty()) {
        decoded.width = decoded.image.getWidth();
        decoded.height = decoded.image.getHeight();
        for (int row = 0; row < decoded.height; ++row) {
            for (int column = 0; column < decoded.width; ++column) {
                const math::Color color = decoded.image.getPixel(column, row).getLinear();
                decoded.light.insert(decoded.light.end(), {color.r, color.g, color.b, 1.0F});
            }
        }
    }

    if (decoded.width != decoded.height * 2) {
        throw std::invalid_argument(std::format("The sky \"{}\" is {} by {} pixels, but a panorama is twice as wide as it is high.", path, decoded.width, decoded.height));
    }

    return makeImage(decoded.width, decoded.height, decoded.light);
}

BakedSky::Image LightmapBaker::makeImage(int width, int height, const std::vector<float>& light) {
    BakedSky::Image image{.width = width, .height = height};
    image.light.reserve(light.size() / 4);
    for (std::size_t pixel = 0; pixel < light.size(); pixel += 4) {
        image.light.push_back({light[pixel], light[pixel + 1], light[pixel + 2]});
    }

    return image;
}

// The points of a texel share its samples, so a texel at the edge of a chart, which holds fewer points, takes as long as any other and is as clean.
LightmapBaker::LightmapBaker(const Request& bakeRequest, const LightmapCopies& bakeCopies, const BakeScene& scene) : request(bakeRequest), copies(bakeCopies) {
    for (std::uint32_t points = 1; points <= LightmapTexels::kPoints; ++points) {
        tracers.emplace_back(scene, request.options.samples / points, static_cast<int>(request.options.bounces));
    }

    for (const LightmapCopies::Node& node : copies.getNodes()) {
        for (const LightmapCopies::Copy& copy : node.copies) {
            texels += static_cast<std::size_t>(copy.size.width) * static_cast<std::size_t>(copy.size.height);
        }
    }
}

LightmapPages::Layout LightmapBaker::pack() const {
    std::vector<LightmapPages::Group> groups;
    for (const LightmapCopies::Node& node : copies.getNodes()) {
        LightmapPages::Group& group = groups.emplace_back();
        for (const LightmapCopies::Copy& copy : node.copies) {
            group.regions.push_back(copy.size);
        }
    }

    std::size_t tooLarge = 0;
    const int size = static_cast<int>(request.options.size);
    std::optional<LightmapPages::Layout> layout = LightmapPages::pack(groups, size, tooLarge);
    if (!layout) {
        throw std::invalid_argument(std::format("The {} copies of the mesh of node {} of the model \"{}\" do not fit one page of {} texels on a side, which they share since they draw together. Raise \"--size\", lower \"--density\" or split the copies over several nodes.", groups[tooLarge].regions.size(), copies.getNodes()[tooLarge].source, request.model, size));
    }

    return std::move(*layout);
}

LightmapFile::Page LightmapBaker::bakePage(const LightmapPages::Layout& layout, std::size_t page) {
    const LightmapPages::Size size = layout.pages[page];
    std::vector<float> light(static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height) * 4);
    std::uint32_t seed = 0;
    for (std::size_t index = 0; index < copies.getNodes().size(); ++index) {
        const LightmapCopies::Node& node = copies.getNodes()[index];
        for (std::size_t copy = 0; copy < node.copies.size(); ++copy, ++seed) {
            if (layout.groupPages[index] != page || node.copies[copy].size.width == 0) {
                continue;
            }

            const LightmapRegion region = bakeRegion(copies.getMeshes()[node.mesh], node.copies[copy], seed);
            place(region, layout.places[index][copy], size, light);
            report(region.light.size());
        }
    }

    const float brightest = *std::ranges::max_element(light);
    const float range = brightest > 0.0F ? brightest : 1.0F;
    const graphics::Image image = graphics3d::MeshTools3D::encodeLightmap({.width = size.width, .height = size.height, .texels = light}, range);
    return {.image = image.encodePng(), .range = range};
}

// Each thread takes whole rows, and the samples of a texel depend on its place alone, so the light is the same for any count of threads.
LightmapRegion LightmapBaker::bakeRegion(const LightmapCopies::Mesh& mesh, const LightmapCopies::Copy& copy, std::uint32_t seed) const {
    const LightmapTexels surface(mesh.data, copy.matrix, copy.size.width, copy.size.height);
    const std::size_t count = static_cast<std::size_t>(copy.size.width) * static_cast<std::size_t>(copy.size.height);
    LightmapRegion region{.width = copy.size.width, .height = copy.size.height, .light = std::vector<math::Vec3>(count), .variance = std::vector<float>(count), .normals = std::vector<math::Vec3>(count), .charts = std::vector<std::uint32_t>(count, LightmapTexels::kNoChart), .counts = std::vector<std::uint8_t>(count)};
    const std::uint32_t own = SampleSequence::mix(seed, 0);
    const unsigned threads = request.options.threads == 0 ? EncoderThreads::getCount() : request.options.threads;
    std::atomic<int> next = 0;
    // clang-format off
    EncoderThreads::run(std::min(threads, static_cast<unsigned>(region.height)), [&](unsigned) {
        std::array<LightmapTexels::Surface, LightmapTexels::kPoints> points{};
        for (int row = next++; row < region.height; row = next++) {
            const std::size_t first = static_cast<std::size_t>(row) * static_cast<std::size_t>(region.width);
            for (std::size_t texel = first; texel < first + static_cast<std::size_t>(region.width); ++texel) {
                const std::size_t found = surface.collect(texel, points);
                region.charts[texel] = surface.getChart(texel);
                if (found == 0) {
                    continue;
                }

                const auto share = 1.0F / static_cast<float>(found);
                const std::uint32_t start = SampleSequence::mix(own, static_cast<std::uint32_t>(texel));
                float inside = 0.0F;
                for (std::size_t point = 0; point < found; ++point) {
                    const LightTracer::Gathered gathered = tracers[found - 1].gather(points[point].point, points[point].normal, points[point].flat, SampleSequence::mix(start, static_cast<std::uint32_t>(point)));
                    region.light[texel] = region.light[texel] + gathered.light * share;
                    region.variance[texel] += gathered.variance * share * share;
                    region.normals[texel] = region.normals[texel] + points[point].normal * share;
                    inside += gathered.inside * share;
                }

                const float length = region.normals[texel].getLength();
                region.normals[texel] = length > 0.0F ? region.normals[texel] / length : points[0].normal;
                region.counts[texel] = inside < kInside ? 1 : 0;
            }
        }
    });
    // clang-format on

    LightmapFilter::smooth(region, threads);
    LightmapFilter::fill(region);
    std::vector<float> light;
    light.reserve(count * 4);
    for (const math::Vec3& texel : region.light) {
        light.insert(light.end(), {texel.x, texel.y, texel.z, 1.0F});
    }

    graphics3d::MeshTools3D::stitchLightmap(mesh.data, {.width = region.width, .height = region.height, .texels = light}, {});
    for (std::size_t texel = 0; texel < count; ++texel) {
        region.light[texel] = {std::max(light[texel * 4], 0.0F), std::max(light[texel * 4 + 1], 0.0F), std::max(light[texel * 4 + 2], 0.0F)};
    }

    return region;
}

void LightmapBaker::place(const LightmapRegion& region, LightmapPages::Place place, LightmapPages::Size size, std::vector<float>& page) {
    static constexpr int kBorder = LightmapPages::kBorder;
    for (int row = -kBorder; row < region.height + kBorder; ++row) {
        for (int column = -kBorder; column < region.width + kBorder; ++column) {
            const std::size_t source = static_cast<std::size_t>(std::clamp(row, 0, region.height - 1)) * static_cast<std::size_t>(region.width) + static_cast<std::size_t>(std::clamp(column, 0, region.width - 1));
            const std::size_t target = (static_cast<std::size_t>(place.y + row) * static_cast<std::size_t>(size.width) + static_cast<std::size_t>(place.x + column)) * 4;
            page[target] = region.light[source].x;
            page[target + 1] = region.light[source].y;
            page[target + 2] = region.light[source].z;
        }
    }
}

void LightmapBaker::report(std::size_t finished) {
    done += finished;
    const int now = static_cast<int>(done * 100 / texels);
    if (now > percent && request.progress) {
        percent = now;
        request.progress(percent);
    }
}

} // namespace haylen::tools::model
