#include "model/LightmapBaker.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/gltf/FormatNames3D.hpp"
#include "3d/gltf/NodeNames3D.hpp"
#include "3d/graphics/GltfEnvironment3D.hpp"
#include "3d/graphics/LightmapFilter3D.hpp"
#include "graphics/HdrImage.hpp"
#include "graphics/KtxTexture.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/io/Path.hpp"
#include "model/EncoderThreads.hpp"
#include "model/ExrConverter.hpp"
#include "model/GltfFileWriter.hpp"
#include "model/ModelSurfaces.hpp"
#include "model/ProbeRooms.hpp"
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
    type.field<&Options::directional>("directional", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the bake keeps where the light of each texel comes from, by which normal maps shade it."});
    type.field<&Options::bicubic>("bicubic", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the materials read the lightmaps through a cubic filter, which rounds the edges of large texels."});
    type.field<&Options::lightProbes>("lightProbes", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the bake makes light probes, which light what moves through the scene."});
    type.field<&Options::probeSpacing>("probeSpacing", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.1, .max = 100.0, .step = 0.1}, .unit = "meters", .hint = "The most meters between two light probes."});
    type.field<&Options::reflectionProbes>("reflectionProbes", {.flags = {.serialize = true, .inspect = true}, .hint = "Whether the bake makes reflection probes, which smooth surfaces mirror."});
    type.field<&Options::probeResolution>("probeResolution", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 16.0, .max = 512.0, .step = 1.0}, .unit = "pixels", .hint = "The side of a face of a reflection probe, a power of 2."});
    type.field<&Options::threads>("threads", {.flags = {.serialize = true, .inspect = true}, .range = core::TypeDescriptor::Range{.min = 0.0, .max = 1024.0, .step = 1.0}, .unit = "threads", .hint = "The threads that the bake runs on, every processor of the machine with 0."});
    type.defaults();
}

LightmapBaker::Result LightmapBaker::bake(const Request& request) {
    checkRequest(request);
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(request.app);
    const gltf::GltfDocument3D document = gltf::GltfReader3D::read(*package, request.model);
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
    const bool takesProbes = request.options.lightProbes || request.options.reflectionProbes;
    const std::vector<ProbeRooms::Room> rooms = takesProbes ? ProbeRooms::find(document, model, still, scene, request.rooms) : std::vector<ProbeRooms::Room>{};
    const ProbeBaker probeBaker(scene, rooms, getProbeOptions(request.options), document.file);
    LightmapBaker baker(request, copies, scene, lights.mixed);
    const LightmapPages::Layout layout = baker.pack();
    baker.work = baker.texels + probeBaker.getWork();
    std::vector<LightmapFile::Page> pages;
    for (std::size_t page = 0; page < layout.pages.size(); ++page) {
        pages.push_back(baker.bakePage(layout, page));
    }

    ProbeBaker::Result probes = probeBaker.bake([&baker](std::size_t finished) { baker.report(finished); });
    GltfFileWriter original(*package, request.model);
    LightmapFile::Written written = LightmapFile::write(document, original.getJson(), {.meshes = copies.getMeshes(), .nodes = copies.getNodes(), .layout = layout, .pages = pages, .grids = probes.grids, .reflections = probes.reflections, .lights = lights.nodes, .mixed = lights.mixed, .bicubic = request.options.bicubic});
    Result result{.lights = lights.nodes.size(), .mixed = lights.mixed.size(), .texels = baker.texels, .pages = layout.pages, .skipped = {copies.getSkipped().begin(), copies.getSkipped().end()}, .crowded = {copies.getCrowded().begin(), copies.getCrowded().end()}};
    result.droppedExtensions = std::move(written.droppedExtensions);
    result.grids = std::move(probes.grids);
    result.reflections = std::move(probes.reflections);
    for (const LightmapCopies::Node& node : copies.getNodes()) {
        result.copies += node.copies.size();
    }

    result.bytes = GltfRepacker::save(std::move(written.file), request.app / "content" / std::filesystem::path(request.output));
    return result;
}

// The images and the buffers that a `.gltf` file names lie beside it, so the output finds them only in the folder of the model.
void LightmapBaker::checkRequest(const Request& request) {
    const std::filesystem::path model(request.model);
    const std::filesystem::path output(request.output);
    const std::string extension = io::Path::lowercaseExtension(request.output);
    if (extension != ".glb" && extension != ".gltf") {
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

    if (!request.rooms.empty() && !request.options.lightProbes && !request.options.reflectionProbes) {
        throw std::invalid_argument("The option \"--room\" names where probes stand, but the bake makes none. Add \"--light-probes\", \"--reflection-probes\" or both.");
    }

    if (!std::has_single_bit(request.options.probeResolution)) {
        throw std::invalid_argument(std::format("The option \"--probe-resolution\" takes a power of 2 from 16 to 512, such as 128, not {}.", request.options.probeResolution));
    }
}

ProbeBaker::Options LightmapBaker::getProbeOptions(const Options& options) noexcept {
    return {.lightProbes = options.lightProbes, .reflections = options.reflectionProbes, .spacing = options.probeSpacing, .resolution = static_cast<int>(options.probeResolution), .samples = options.samples, .bounces = options.bounces, .threads = getThreads(options)};
}

unsigned LightmapBaker::getThreads(const Options& options) noexcept {
    return options.threads == 0 ? EncoderThreads::getCount() : options.threads;
}

void LightmapBaker::checkSource(const gltf::GltfDocument3D& document) {
    if (std::ranges::find(document.extensionsUsed, gltf::FormatNames3D::kLightmap) != document.extensionsUsed.end()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" holds lightmaps already, and the lights that they hold are gone from it. Bake the model that it was baked from.", document.file));
    }
}

// The light of a profile that stands beside another light of its node hangs on a node of its own after those of the file, under the node that places it.
LightmapBaker::Lights LightmapBaker::collectLights(const gltf::GltfDocument3D& document, const graphics3d::ModelData3D& model, const StillNodes& still, const Request& request) {
    const std::vector<bool> kept = findLights(document, request.realTime);
    const std::vector<bool> named = findLights(document, request.mixed);
    Lights lights;
    for (std::size_t index = 0; index < model.nodes.size(); ++index) {
        const graphics3d::ModelData3D::Node& node = model.nodes[index];
        const std::size_t source = index < document.nodes.size() ? index : *node.parent;
        const std::optional<std::size_t> own = document.nodes[source].light;
        if (!node.light) {
            continue;
        }

        const bool stays = still.isStill(index) && !(own && still.changesLight(*own));
        if (named[source] && (kept[source] || !stays)) {
            const std::string_view reason = kept[source] ? "\"--real-time\" names it too" : "it moves or changes while the app runs, or stands outside the scene of the file";
            throw std::invalid_argument(std::format("The light \"{}\" of the glTF file \"{}\" cannot be mixed, since {}. Leave it out of \"--mixed\".", document.nodes[source].name, document.file, reason));
        }

        if (!stays || kept[source]) {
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

        lights.lights.push_back({.name = document.nodes[source].name, .light = lighting3d::Light3D::check(light), .mixed = named[source]});
        if (named[source]) {
            const auto found = std::ranges::find(lights.mixed, source, &ShadowChannels::Light::node);
            ShadowChannels::Light& mixedLight = found != lights.mixed.end() ? *found : lights.mixed.emplace_back(ShadowChannels::Light{.node = source, .name = document.nodes[source].name});
            mixedLight.lights.push_back(lights.lights.back().light);
            continue;
        }

        if (lights.nodes.empty() || lights.nodes.back() != source) {
            lights.nodes.push_back(source);
        }
    }

    std::ranges::sort(lights.nodes);
    const auto repeated = std::ranges::unique(lights.nodes);
    lights.nodes.erase(repeated.begin(), repeated.end());
    ShadowChannels::assign(lights.mixed, document.file);
    return lights;
}

std::vector<bool> LightmapBaker::findLights(const gltf::GltfDocument3D& document, const std::vector<std::string>& names) {
    std::vector<bool> found(document.nodes.size());
    for (const std::string& name : names) {
        const std::size_t node = gltf::NodeNames3D::find(document.nodes, name, document.file);
        if (!document.nodes[node].light && !document.nodes[node].profileLight) {
            throw std::invalid_argument(std::format("The node \"{}\" of the glTF file \"{}\" holds no light. Name nodes with lights in \"--mixed\" and \"--real-time\".", name, document.file));
        }

        found[node] = true;
    }

    return found;
}

BakedSky LightmapBaker::readSky(const io::Package& package, const gltf::GltfDocument3D& document, const Request& request) {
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

    const gltf::GltfImageLight3D& light = document.imageLights[*found];
    const graphics::ImageDecoders decoders;
    std::array<BakedSky::Image, 6> faces;
    for (std::size_t face = 0; face < faces.size(); ++face) {
        faces[face] = makeImage(light.specularImageSize, light.specularImageSize, graphics3d::GltfEnvironment3D::readFaceLight(document, decoders, light.specularImages.front()[face], light.specularImageSize));
    }

    const float strength = light.intensity * intensity;
    return {faces, light.rotation, math::Vec3{strength, strength, strength}};
}

// An image of colors holds the light of its colors in the curve of sRGB, and the build of the app converts an OpenEXR image, which the decoders of the engine leave alone.
BakedSky::Image LightmapBaker::readPanorama(const io::Package& package, const std::string& path) {
    const std::vector<std::uint8_t> bytes = package.readAsset(path);
    graphics::ImageDecoder::Decoded decoded;
    if (ExrConverter::isExr(bytes)) {
        graphics::HdrImage image = ExrConverter::decode(bytes, graphics::Image::kMaxSide, path);
        decoded.width = image.getWidth();
        decoded.height = image.getHeight();
        decoded.light = std::move(image).takeLight();
    } else if (graphics::KtxTexture::isKtx(bytes)) {
        throw std::invalid_argument(std::format("The sky \"{}\" is a KTX2 texture, whose pixels only the GPU reads. Name the image that the texture was made from, such as a \".hdr\" or an \".exr\" file.", path));
    } else {
        decoded = graphics::ImageDecoders{}.decodePixels(bytes, graphics::Image::kMaxSide, path);
    }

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
LightmapBaker::LightmapBaker(const Request& bakeRequest, const LightmapCopies& bakeCopies, const BakeScene& scene, std::span<const ShadowChannels::Light> mixedLights) : request(bakeRequest), copies(bakeCopies), mixed(mixedLights) {
    for (std::uint32_t points = 1; points <= graphics3d::LightmapTexels3D::kPoints; ++points) {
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
    const std::size_t numbers = static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height) * 4;
    PageTexels filled{.light = std::vector<float>(numbers), .directions = std::vector<std::uint8_t>(request.options.directional ? numbers : 0), .masks = std::vector<std::uint8_t>(mixed.empty() ? 0 : numbers)};
    std::uint32_t seed = 0;
    for (std::size_t index = 0; index < copies.getNodes().size(); ++index) {
        const LightmapCopies::Node& node = copies.getNodes()[index];
        for (std::size_t copy = 0; copy < node.copies.size(); ++copy, ++seed) {
            if (layout.groupPages[index] != page || node.copies[copy].size.width == 0) {
                continue;
            }

            const graphics3d::LightmapRegion3D region = bakeRegion(copies.getMeshes()[node.mesh], node.copies[copy], seed);
            place(region, layout.places[index][copy], size, filled);
            report(region.light.size());
        }
    }

    const float brightest = *std::ranges::max_element(filled.light);
    const float range = brightest > 0.0F ? brightest : 1.0F;
    const graphics::Image image = graphics3d::MeshTools3D::encodeLightmap(size.width, size.height, filled.light, range);
    LightmapFile::Page made{.light = image.encodePng(), .range = range};
    if (request.options.directional) {
        made.directions = graphics::Image(size.width, size.height, std::move(filled.directions)).encodePng();
    }

    if (!mixed.empty()) {
        made.masks = graphics::Image(size.width, size.height, std::move(filled.masks)).encodePng();
    }

    return made;
}

// Each thread takes whole rows, and the samples of a texel depend on its place alone, so the light is the same for any count of threads.
graphics3d::LightmapRegion3D LightmapBaker::bakeRegion(const LightmapCopies::Mesh& mesh, const LightmapCopies::Copy& copy, std::uint32_t seed) const {
    const graphics3d::LightmapTexels3D surface(mesh.data, copy.matrix, copy.size.width, copy.size.height);
    const std::size_t count = static_cast<std::size_t>(copy.size.width) * static_cast<std::size_t>(copy.size.height);
    graphics3d::LightmapRegion3D region{.width = copy.size.width, .height = copy.size.height, .light = std::vector<math::Vec3>(count), .variance = std::vector<float>(count), .normals = std::vector<math::Vec3>(count), .charts = std::vector<std::uint32_t>(count, graphics3d::LightmapTexels3D::kNoChart), .counts = std::vector<std::uint8_t>(count)};
    region.directions.resize(request.options.directional ? count : 0);
    region.masks.resize(mixed.empty() ? 0 : count);
    const std::uint32_t own = SampleSequence::mix(seed, 0);
    const unsigned threads = getThreads(request.options);
    std::atomic<int> next = 0;
    // clang-format off
    EncoderThreads::run(std::min(threads, static_cast<unsigned>(region.height)), [&](unsigned) {
        std::array<graphics3d::LightmapTexels3D::Surface, graphics3d::LightmapTexels3D::kPoints> points{};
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
                    if (request.options.directional) {
                        const math::Vec3 toward{gathered.directions.x, gathered.directions.y, gathered.directions.z};
                        region.directions[texel] += math::Vec4{math::Vec3::dot(toward, points[point].across), math::Vec3::dot(toward, points[point].up), math::Vec3::dot(toward, points[point].normal), gathered.directions.w} * share;
                    }
                }

                if (!mixed.empty()) {
                    region.masks[texel] = getMask({points.data(), found}, start);
                }

                const float length = region.normals[texel].getLength();
                region.normals[texel] = length > 0.0F ? region.normals[texel] / length : points[0].normal;
                region.counts[texel] = inside < LightTracer::kInside ? 1 : 0;
            }
        }
    });
    // clang-format on

    graphics3d::LightmapFilter3D::finish(mesh.data, region, [threads](int rows, graphics3d::LightmapFilter3D::RowFunction row) { EncoderThreads::runEach(threads, rows, row); });
    return region;
}

// The lights of one channel never shine on one place, so the brightest share is that of the light that does.
math::Vec4 LightmapBaker::getMask(std::span<const graphics3d::LightmapTexels3D::Surface> points, std::uint32_t seed) const {
    std::array<float, ShadowChannels::kChannels> shares{};
    auto number = static_cast<std::uint32_t>(graphics3d::LightmapTexels3D::kPoints);
    for (const ShadowChannels::Light& light : mixed) {
        LightTracer::Reached sum;
        for (const lighting3d::Light3D& source : light.lights) {
            for (const graphics3d::LightmapTexels3D::Surface& point : points) {
                const LightTracer::Reached reached = tracers[points.size() - 1].reach(source, point.point, point.normal, point.flat, SampleSequence::mix(seed, number++));
                sum.light += reached.light;
                sum.whole += reached.whole;
            }
        }

        shares[light.channel] = std::max(shares[light.channel], sum.whole > 0.0F ? sum.light / sum.whole : 0.0F);
    }

    return {shares[0], shares[1], shares[2], shares[3]};
}

void LightmapBaker::place(const graphics3d::LightmapRegion3D& region, LightmapPages::Place place, LightmapPages::Size size, PageTexels& page) {
    static constexpr int kBorder = LightmapPages::kBorder;
    for (int row = -kBorder; row < region.height + kBorder; ++row) {
        for (int column = -kBorder; column < region.width + kBorder; ++column) {
            const std::size_t source = static_cast<std::size_t>(std::clamp(row, 0, region.height - 1)) * static_cast<std::size_t>(region.width) + static_cast<std::size_t>(std::clamp(column, 0, region.width - 1));
            const std::size_t target = (static_cast<std::size_t>(place.y + row) * static_cast<std::size_t>(size.width) + static_cast<std::size_t>(place.x + column)) * 4;
            page.light[target] = region.light[source].x;
            page.light[target + 1] = region.light[source].y;
            page.light[target + 2] = region.light[source].z;
            if (!page.directions.empty()) {
                std::ranges::copy(encodeDirection(region.directions[source]), page.directions.begin() + static_cast<std::ptrdiff_t>(target));
            }

            if (!page.masks.empty()) {
                const math::Vec4 mask = region.masks[source];
                std::ranges::copy(std::array{toByte(mask.x), toByte(mask.y), toByte(mask.z), toByte(mask.w)}, page.masks.begin() + static_cast<std::ptrdiff_t>(target));
            }
        }
    }
}

std::array<std::uint8_t, 4> LightmapBaker::encodeDirection(math::Vec4 directions) noexcept {
    const float scale = directions.w > 0.0F ? 0.5F / directions.w : 0.0F;
    return {toByte(directions.x * scale + 0.5F), toByte(directions.y * scale + 0.5F), toByte(directions.z * scale + 0.5F), 255};
}

std::uint8_t LightmapBaker::toByte(float share) noexcept {
    return static_cast<std::uint8_t>(std::lround(std::clamp(share, 0.0F, 1.0F) * 255.0F));
}

void LightmapBaker::report(std::size_t finished) {
    done += finished;
    const int now = static_cast<int>(done * 100 / work);
    if (now > percent && request.progress) {
        percent = now;
        request.progress(percent);
    }
}

} // namespace haylen::tools::model
