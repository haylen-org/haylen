#include "haylen/3d/graphics/Splats3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/SplatSorter3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::graphics3d {

struct Splats3D::State {
    std::size_t count = 0;
    int degree = 0;
    SplatData3D::ColorSpace colorSpace = SplatData3D::ColorSpace::Srgb;
    int harmonicTexels = 0;
    math::Box3D bounds{};
    std::vector<math::Vec4> centers;
    Images images;
    Mesh3D mesh;
    Material3D material;
};

Splats3D Splats3D::create(graphics::Device& device, const SplatData3D& data) {
    return create(device, data, {});
}

Splats3D Splats3D::create(graphics::Device& device, const SplatData3D& data, const Options& options) {
    data.validate();
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    const std::size_t count = data.size();

    // The three numbers of each coefficient past the first lie one after another in texels of four bytes.
    const auto higher = static_cast<int>(SplatData3D::getCoefficientCount(data.degree)) - 1;
    const int harmonicTexels = (higher * 3 + 3) / 4;
    checkDevice(capabilities, count, harmonicTexels);

    auto made = std::make_shared<State>();
    made->count = count;
    made->degree = data.degree;
    made->colorSpace = data.colorSpace;
    made->harmonicTexels = harmonicTexels;
    made->bounds = data.computeBounds();

    const graphics::Texture::Options read{.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear};
    std::vector<math::Vec4> centers = packCenters(data);
    const int rows = getRows(count);
    centers.resize(static_cast<std::size_t>(rows) * kImageSize);
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(centers))};
    made->images.centers = device.createTexture({.width = kImageSize, .height = rows, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels}, read);
    if (!SplatSorter3D::sorts(capabilities, count)) {
        centers.resize(count);
        made->centers = std::move(centers);
    }

    const std::size_t shapeTexels = getLayerTexels(count * kShapeTexels);
    const std::vector<std::uint16_t> shapes = packShapes(data, shapeTexels);
    made->images.shapes = makeLayers(device, shapeTexels, gpu::Device::PixelFormat::Rgba16Float, std::as_bytes(std::span(shapes)));
    const std::size_t texels = getLayerTexels(count * static_cast<std::size_t>(harmonicTexels));
    const std::vector<std::uint8_t> harmonics = packHarmonics(data, harmonicTexels, texels);
    made->images.harmonics = makeLayers(device, texels, gpu::Device::PixelFormat::Rgba8, std::as_bytes(std::span(harmonics)));

    const std::string label = options.label.empty() ? "splats" : std::string(options.label);
    device.setTextureLabel(made->images.centers, label + "-centers");
    device.setTextureLabel(made->images.shapes, label + "-shapes");
    device.setTextureLabel(made->images.harmonics, label + "-harmonics");
    made->mesh = makeMesh(device, made->bounds, label);
    made->material = makeMaterial();
    return Splats3D(std::move(made));
}

// The order of a cloud and its centers take one texel for each splat of a flat image, so the rows of an image bound the splats of a cloud before the layers of its shapes and harmonics do.
void Splats3D::checkDevice(const gpu::Device::Capabilities& capabilities, std::size_t count, int harmonicTexels) {
    const bool samples = capabilities.getFormat(gpu::Device::PixelFormat::Rgba32Float).sample && capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).sample && capabilities.getFormat(gpu::Device::PixelFormat::R32Float).sample;
    if (!samples) {
        throw std::runtime_error("This device samples no images of floats or of half floats, which hold the splats of a cloud, so it draws no gaussian splats.");
    }

    const std::size_t flat = static_cast<std::size_t>(capabilities.maxImageSize) * kImageSize;
    const std::size_t layered = static_cast<std::size_t>(capabilities.maxArrayLayers) * kImageSize * kImageSize;
    const std::size_t most = std::min(flat, layered / static_cast<std::size_t>(std::max(harmonicTexels, kShapeTexels)));
    if (count > most) {
        throw std::runtime_error(std::format("The cloud holds {} splats, past the {} that the images of this device hold for a cloud of its degree. Split the cloud into smaller clouds.", count, most));
    }
}

std::vector<math::Vec4> Splats3D::packCenters(const SplatData3D& data) {
    std::vector<math::Vec4> centers(data.size());
    for (std::size_t index = 0; index < data.size(); ++index) {
        const math::Vec3 scale = data.scales[index];
        centers[index] = math::Vec4::fromVec3(data.positions[index], std::max({scale.x, scale.y, scale.z}) * SplatData3D::kCutoff);
    }

    return centers;
}

// The first harmonic is the same in every direction, so its share of the color and the half that every color of a cloud adds pack as one color.
std::vector<std::uint16_t> Splats3D::packShapes(const SplatData3D& data, std::size_t texels) {
    constexpr float kFirstHarmonic = 0.28209479177387814F;
    const std::size_t coefficients = SplatData3D::getCoefficientCount(data.degree);
    std::vector<std::uint16_t> packed(texels * 4, 0);
    for (std::size_t index = 0; index < data.size(); ++index) {
        const math::Quat rotation = data.rotations[index].getNormalized();
        const math::Vec3 scale = data.scales[index];
        const math::Vec3 color = data.harmonics[index * coefficients] * kFirstHarmonic + math::Vec3{0.5F, 0.5F, 0.5F};
        const std::array<float, 12> values{rotation.x, rotation.y, rotation.z, rotation.w, scale.x, scale.y, scale.z, getReach(data, index), color.x, color.y, color.z, data.opacities[index]};
        std::ranges::transform(values, packed.begin() + static_cast<std::ptrdiff_t>(index * values.size()), math::HalfFloat::fromFloat);
    }

    return packed;
}

// Each number of the higher harmonics takes the byte of its share of the reach of its splat, 128 for 0, so a splat of weak harmonics keeps as many steps as one of strong ones.
std::vector<std::uint8_t> Splats3D::packHarmonics(const SplatData3D& data, int harmonicTexels, std::size_t texels) {
    const std::size_t coefficients = SplatData3D::getCoefficientCount(data.degree);
    std::vector<std::uint8_t> packed(texels * 4, 128);
    for (std::size_t index = 0; index < data.size() && harmonicTexels > 0; ++index) {
        const float reach = getReach(data, index);
        const float steps = reach > 0.0F ? 127.0F / reach : 0.0F;
        std::size_t place = index * static_cast<std::size_t>(harmonicTexels) * 4;
        for (std::size_t coefficient = 1; coefficient < coefficients; ++coefficient) {
            const math::Vec3 value = data.harmonics[index * coefficients + coefficient];
            for (const float channel : {value.x, value.y, value.z}) {
                packed[place++] = static_cast<std::uint8_t>(std::lround(std::clamp(channel * steps, -127.0F, 127.0F)) + 128);
            }
        }
    }

    return packed;
}

// The largest number of the higher harmonics of a splat, as the half float that the images keep it in, so the bytes measure their share of what the shader multiplies them by.
float Splats3D::getReach(const SplatData3D& data, std::size_t splat) {
    const std::size_t coefficients = SplatData3D::getCoefficientCount(data.degree);
    float reach = 0.0F;
    for (std::size_t coefficient = 1; coefficient < coefficients; ++coefficient) {
        const math::Vec3 value = data.harmonics[splat * coefficients + coefficient];
        reach = std::max({reach, std::abs(value.x), std::abs(value.y), std::abs(value.z)});
    }

    return math::HalfFloat::toFloat(math::HalfFloat::fromFloat(reach));
}

graphics::Texture Splats3D::makeLayers(graphics::Device& device, std::size_t texels, gpu::Device::PixelFormat format, std::span<const std::byte> bytes) {
    constexpr std::size_t kLayer = std::size_t{kImageSize} * kImageSize;
    const auto layers = static_cast<int>((texels + kLayer - 1) / kLayer);
    const std::array<std::span<const std::byte>, 1> levels{bytes};
    return device.createTexture({.type = gpu::Device::TextureType::Array, .width = kImageSize, .height = layers > 1 ? kImageSize : getRows(texels), .layers = layers, .format = format, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Linear});
}

// The texels of an image of layers that holds as many: whole rows of one layer, or whole layers.
std::size_t Splats3D::getLayerTexels(std::size_t texels) noexcept {
    constexpr std::size_t kLayer = std::size_t{kImageSize} * kImageSize;
    if (texels <= kLayer) {
        return static_cast<std::size_t>(getRows(texels)) * kImageSize;
    }

    return (texels + kLayer - 1) / kLayer * kLayer;
}

int Splats3D::getRows(std::size_t texels) noexcept {
    return static_cast<int>(std::max<std::size_t>((texels + kImageSize - 1) / kImageSize, 1));
}

// One triangle without an area at the middle of the cloud, which no pass draws.
Mesh3D Splats3D::makeMesh(graphics::Device& device, const math::Box3D& bounds, std::string_view label) {
    MeshData3D data;
    data.positions.assign(3, bounds.getCenter());
    data.indices = {0, 1, 2};
    data.submeshes.push_back({.firstIndex = 0, .indexCount = 3, .material = 0});
    Mesh3D mesh = Mesh3D::create(device, data, {.label = label});
    mesh.setBounds(bounds);
    return mesh;
}

// The splats light nothing and nothing lights them, so the material is unlit, and they blend over the surfaces behind them without hiding what draws after them.
Material3D Splats3D::makeMaterial() {
    Material3D::Options options;
    options.model = Material3D::Model::Unlit;
    options.alphaMode = Material3D::AlphaMode::Blend;
    options.depthWrite = Material3D::DepthWrite::Never;
    return Material3D::create(options);
}

std::size_t Splats3D::size() const {
    return getState().count;
}

int Splats3D::getDegree() const {
    return getState().degree;
}

SplatData3D::ColorSpace Splats3D::getColorSpace() const {
    return getState().colorSpace;
}

const math::Box3D& Splats3D::getBounds() const {
    return getState().bounds;
}

const Mesh3D& Splats3D::getMesh() const {
    return getState().mesh;
}

const Material3D& Splats3D::getMaterial() const {
    return getState().material;
}

const Splats3D::Images& Splats3D::getImages() const {
    return getState().images;
}

int Splats3D::getHarmonicTexels() const {
    return getState().harmonicTexels;
}

std::span<const math::Vec4> Splats3D::getCenters() const {
    return getState().centers;
}

const Splats3D::State& Splats3D::getState() const {
    if (!state) {
        throw std::logic_error("The cloud of splats is empty. Make one from its splats or load a \".spz\" file.");
    }

    return *state;
}

} // namespace haylen::graphics3d
