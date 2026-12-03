#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TilePlace3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs and pipelines of the effect, the denoiser of the horizons and the image of half the size that it keeps for each slot of a view.
struct AmbientOcclusion3D::State {
    // The image of half the size of a view, which keeps its size and format while the view and the method do.
    struct Half {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;
    };

    // The block of the programs, laid out under the std140 rules: the numbers that place the pixels of the view, the rows of the turn of the world into the space of the camera, the settings, the size of the image of half the size and the frame that turns the slices of the horizons.
    struct Block {
        ViewEffect3D::Reconstruction reconstruction;
        std::array<float, 4> viewX{};
        std::array<float, 4> viewY{};
        std::array<float, 4> viewZ{};
        std::array<float, 4> settings{};
        std::array<float, 4> halfSize{};
        std::array<float, 4> noise{};
    };

    // The programs of the effect, in the order of their keys.
    static constexpr std::array<std::string_view, 3> kPrograms{"occlusion3d", "occlusion3d_horizons", "occlusion3d_blur"};
    static constexpr std::size_t kHemisphereProgram = 0;
    static constexpr std::size_t kHorizonsProgram = 1;
    static constexpr std::size_t kBlurProgram = 2;

    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kHalfSlot = 2;

    // The turns of the slices of the horizons repeat after this many frames.
    static constexpr std::uint64_t kNoiseFrames = 64;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader();
    [[nodiscard]] const Half& prepareHalf(std::size_t view, int width, int height, gpu::Device::PixelFormat format);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(std::size_t program, gpu::Device::PixelFormat format, gpu::Device::ColorMask mask);
    [[nodiscard]] Denoiser3D& getDenoiser();

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    std::optional<Denoiser3D> denoiser;
    Options options;
    std::vector<Half> halves;
};

AmbientOcclusion3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

// The programs are made the first time a view runs the effect, and their stages start compiling on the queue of preparations where the device compiles a program when it is made.
void AmbientOcclusion3D::State::loadShader() {
    if (shader) {
        return;
    }

    shader = graphics::Shader::parse(core::EmbeddedFiles::getOcclusion3DShader());
    shader->prepare(device);
}

void AmbientOcclusion3D::Options::check() const {
    if (!(std::isfinite(radius) && radius > 0.0F)) {
        throw std::invalid_argument("The radius of ambient occlusion must be a number of meters above 0.");
    }

    if (!(std::isfinite(intensity) && intensity >= 0.0F)) {
        throw std::invalid_argument("The intensity of ambient occlusion must be a number of 0 or more.");
    }

    if (!(bias >= 0.0F && bias < 1.0F)) {
        throw std::invalid_argument("The bias of ambient occlusion must be a share of its radius from 0 up to 1.");
    }

    Denoiser3D::Options{.history = history}.check();
}

// The image of half the size covers every pixel of the view, so a view of an odd size takes one more row or column.
const AmbientOcclusion3D::State::Half& AmbientOcclusion3D::State::prepareHalf(std::size_t view, int width, int height, gpu::Device::PixelFormat format) {
    if (view >= halves.size()) {
        halves.resize(view + 1);
    }

    Half& half = halves[view];
    const int halfWidth = (width + 1) / 2;
    const int halfHeight = (height + 1) / 2;
    if (half.image.isValid() && half.width == halfWidth && half.height == halfHeight && half.format == format) {
        return half;
    }

    half.image = device.own(device.getGpu().makeImage({.width = halfWidth, .height = halfHeight, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-occlusion3d-half"}));
    half.width = halfWidth;
    half.height = halfHeight;
    half.format = format;
    return half;
}

gpu::Device::Pipeline AmbientOcclusion3D::State::getPipeline(std::size_t program, gpu::Device::PixelFormat format, gpu::Device::ColorMask mask) {
    return ScreenPass3D::getPipeline(device, *shader, program, kPrograms[program], format, mask);
}

// The denoiser of the horizons is made the first time a view measures them, and gathers their history alone, since the blur of the effect follows it and a second blur would wash out the creases.
Denoiser3D& AmbientOcclusion3D::State::getDenoiser() {
    if (!denoiser) {
        denoiser.emplace(device, ViewEffect3D::kLightFormat, Denoiser3D::Options{.history = options.history, .spatialPasses = 0});
    }

    return *denoiser;
}

AmbientOcclusion3D::AmbientOcclusion3D(graphics::Device& device) : AmbientOcclusion3D(device, Options{}) {}

AmbientOcclusion3D::AmbientOcclusion3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

AmbientOcclusion3D::~AmbientOcclusion3D() = default;

const AmbientOcclusion3D::Options& AmbientOcclusion3D::getOptions() const noexcept {
    return state->options;
}

void AmbientOcclusion3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
    if (state->denoiser) {
        state->denoiser->setOptions({.history = value.history, .spatialPasses = 0});
    }
}

// The horizons gather their history in half floats, which the device must draw into and filter.
AmbientOcclusion3D::Method AmbientOcclusion3D::getMethod(Tier3D tier, const gpu::Device::Capabilities& capabilities) const noexcept {
    const Method wanted = state->options.method.value_or(tier == Tier3D::Modern ? Method::Horizons : Method::Hemisphere);
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kLightFormat);
    if (wanted == Method::Horizons && !(support.render && support.filter)) {
        return Method::Hemisphere;
    }

    return wanted;
}

ViewEffect3D::Support AmbientOcclusion3D::getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    const Method wanted = state->options.method.value_or(tier == Tier3D::Modern ? Method::Horizons : Method::Hemisphere);
    if (getMethod(tier, capabilities) != wanted) {
        return {.state = Support::State::Fallback, .reason = "This device draws into or filters no images of half floats, which the horizons of ambient occlusion gather their samples in, so the occlusion measures by points spread through the hemisphere."};
    }

    return {};
}

ViewEffect3D::Needs AmbientOcclusion3D::getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const {
    return {.motion = getMethod(tier, capabilities) == Method::Horizons};
}

ViewEffect3D::Outputs AmbientOcclusion3D::getOutputs(Tier3D, const gpu::Device::Capabilities&) const {
    return {.occlusion = gpu::Device::ColorMask::Red};
}

// The radius of the horizons and the points of the hemisphere stop at the reach of a tile.
std::vector<std::string> AmbientOcclusion3D::getTileChanges(int reach) const {
    return {std::format("Ambient occlusion reads the surfaces at most {} pixels around each pixel, so its radius ends there where it covers more pixels.", reach)};
}

// The occlusion takes a pass at half the size of the view, which reads the depth and the normals of the G-buffer, the denoiser for the horizons, and a pass at the size of the view, which blurs the result into the red channel of the occlusion image and keeps its other channels.
bool AmbientOcclusion3D::render(const Surfaces& surfaces) {
    State& current = *state;
    current.loadShader();
    const Method method = getMethod(surfaces.tier, current.device.getGpu().getCapabilities());
    const bool horizons = method == Method::Horizons;
    const gpu::Device::PixelFormat halfFormat = horizons ? kLightFormat : kOcclusionFormat;
    const State::Half& half = current.prepareHalf(surfaces.view, surfaces.width, surfaces.height, halfFormat);
    const Options& options = current.options;
    const std::array<float, 16>& view = surfaces.viewMatrix.values;
    const bool turns = horizons && surfaces.motion.isValid();
    const std::array<float, 3> place = TilePlace3D::locate(surfaces.tile, surfaces.height, surfaces.reconstruction.size[2] > 0.5F, 2);
    const ViewTile3D& tile = surfaces.tile;
    const float quarter = 0.25F * static_cast<float>(std::max(tile.width, tile.height));
    const float horizonReach = tile.reach > 0 ? std::min(quarter, static_cast<float>(tile.reach)) : quarter;
    const State::Block block{
        .reconstruction = surfaces.reconstruction,
        .viewX = {view[0], view[4], view[8], 0.0F},
        .viewY = {view[1], view[5], view[9], 0.0F},
        .viewZ = {view[2], view[6], view[10], 0.0F},
        .settings = {options.radius, options.intensity, options.bias, surfaces.farDepth},
        .halfSize = {static_cast<float>(half.width), static_cast<float>(half.height), horizonReach, static_cast<float>(tile.reach)},
        .noise = {turns ? static_cast<float>(surfaces.frame % State::kNoiseFrames) : 0.0F, place[0], place[1], 0.0F},
    };

    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings measure;
    measure.textures[State::kDepthSlot] = surfaces.depth;
    measure.samplers[State::kDepthSlot] = nearest;
    measure.textures[State::kNormalsSlot] = surfaces.normals;
    measure.samplers[State::kNormalsSlot] = nearest;
    const std::size_t program = horizons ? State::kHorizonsProgram : State::kHemisphereProgram;
    const gpu::Device::ColorAttachment measured{.image = half.image.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, surfaces.composer, measured, half.width, half.height, current.getPipeline(program, half.format, gpu::Device::ColorMask::All), measure, std::as_bytes(std::span(&block, 1)), "haylen-occlusion3d-pass");

    gpu::Device::Image blurred = half.image.get();
    if (horizons) {
        blurred = current.getDenoiser().denoise(surfaces, blurred, half.width, half.height);
    }

    gpu::Device::Bindings blur;
    blur.textures[State::kDepthSlot] = surfaces.depth;
    blur.samplers[State::kDepthSlot] = nearest;
    blur.textures[State::kHalfSlot] = blurred;
    blur.samplers[State::kHalfSlot] = nearest;
    const gpu::Device::ColorAttachment occlusion{.image = surfaces.occlusion, .load = gpu::Device::Load::Keep};
    ScreenPass3D::draw(current.device, surfaces.composer, occlusion, surfaces.width, surfaces.height, current.getPipeline(State::kBlurProgram, kOcclusionFormat, gpu::Device::ColorMask::Red), blur, std::as_bytes(std::span(&block, 1)), "haylen-occlusion3d-blur-pass");
    return horizons && current.denoiser->isSettling(surfaces);
}

} // namespace haylen::graphics3d
