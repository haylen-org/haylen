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

#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TilePlace3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs and pipelines of the effect, the denoiser of the horizons and the images of half the size that it keeps for each slot of a view.
struct AmbientOcclusion3D::State {
    // The images of half the size of a view, the occlusion and its blur with the depth and the normals that they read, arrays of a layer for each eye of a view of two eyes, which keep their size, formats and count of views while the view and the method do.
    struct Half {
        graphics::GpuObject<gpu::Device::Image> image;
        graphics::GpuObject<gpu::Device::Image> blurred;
        graphics::GpuObject<gpu::Device::Image> depth;
        graphics::GpuObject<gpu::Device::Image> normals;
        int width = 0;
        int height = 0;
        int views = 0;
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

    // The block of the programs for a view of two eyes, laid out under the std140 rules as the variants with `stereo` declare it: the rows of `Block` that each eye has of its own as arrays of two, one for each eye, and then the rows that both eyes share.
    struct StereoBlock {
        std::array<std::array<float, 4>, 2> size{};
        std::array<std::array<float, 4>, 2> projection{};
        std::array<std::array<float, 4>, 2> offsets{};
        std::array<std::array<float, 4>, 2> depth{};
        std::array<std::array<float, 4>, 2> viewX{};
        std::array<std::array<float, 4>, 2> viewY{};
        std::array<std::array<float, 4>, 2> viewZ{};
        std::array<float, 4> settings{};
        std::array<float, 4> halfSize{};
        std::array<float, 4> noise{};
    };

    // The features of the programs of the effect in the order of their keys, where the program of the hemisphere takes none.
    static constexpr std::array<std::string_view, 5> kFeatures{"", "horizons", "blur", "upsample", "halves"};
    static constexpr std::size_t kHemisphereProgram = 0;
    static constexpr std::size_t kHorizonsProgram = 1;
    static constexpr std::size_t kBlurProgram = 2;
    static constexpr std::size_t kUpsampleProgram = 3;
    static constexpr std::size_t kHalvesProgram = 4;

    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kHalfSlot = 2;

    // The upsample reads the depth of half the size where the measuring programs read the normals.
    static constexpr std::size_t kHalfDepthSlot = 1;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] const Half& prepareHalf(std::size_t view, int width, int height, int views, gpu::Device::PixelFormat format);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(graphics::FrameComposer& composer, std::size_t program, gpu::Device::PixelFormat format, gpu::Device::ColorMask mask, int views);
    [[nodiscard]] gpu::Device::Pipeline getHalvesPipeline(graphics::FrameComposer& composer, int views);
    void drawHalves(const Surfaces& surfaces, const Half& half, std::span<const std::byte> settings, int views);
    [[nodiscard]] Denoiser3D& getDenoiser();
    [[nodiscard]] static StereoBlock makeStereoBlock(const Block& block, std::span<const ViewEffect3D::Eye> eyes);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    std::optional<Denoiser3D> denoiser;
    Options options;
    std::vector<Half> halves;
    gpu::Device::PixelFormat depthFormat;

    // The names of the variants of the programs, for one view and for two, which the effect finds the first time a view of that count draws.
    std::array<std::array<std::string, kFeatures.size()>, 2> programs;
};

AmbientOcclusion3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings), depthFormat(DeviceSupport3D(graphics.getGpu().getCapabilities()).getDepthFormat()) {}

// The programs are made the first time a view runs the effect, and their stages start compiling on the queue of preparations where the device compiles a program when it is made.
void AmbientOcclusion3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("occlusion3d");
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

// The image of half the size covers every pixel of the view, so a view of an odd size takes one more row or column, and a view of two eyes keeps a layer of it for each eye.
const AmbientOcclusion3D::State::Half& AmbientOcclusion3D::State::prepareHalf(std::size_t view, int width, int height, int views, gpu::Device::PixelFormat format) {
    if (view >= halves.size()) {
        halves.resize(view + 1);
    }

    Half& half = halves[view];
    const int halfWidth = (width + 1) / 2;
    const int halfHeight = (height + 1) / 2;
    if (half.image.isValid() && half.width == halfWidth && half.height == halfHeight && half.views == views && half.format == format) {
        return half;
    }

    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    half.image = device.makeImage({.type = type, .width = halfWidth, .height = halfHeight, .layers = views, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-occlusion3d-half"});
    half.blurred = device.makeImage({.type = type, .width = halfWidth, .height = halfHeight, .layers = views, .format = kOcclusionFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-occlusion3d-half-blurred"});
    half.depth = device.makeImage({.type = type, .width = halfWidth, .height = halfHeight, .layers = views, .format = depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-occlusion3d-half-depth"});
    half.normals = device.makeImage({.type = type, .width = halfWidth, .height = halfHeight, .layers = views, .format = kNormalsFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-occlusion3d-half-normals"});
    half.width = halfWidth;
    half.height = halfHeight;
    half.views = views;
    half.format = format;
    return half;
}

gpu::Device::Pipeline AmbientOcclusion3D::State::getPipeline(graphics::FrameComposer& composer, std::size_t program, gpu::Device::PixelFormat format, gpu::Device::ColorMask mask, int views) {
    std::string& name = programs[static_cast<std::size_t>(views - 1)][program];
    if (name.empty()) {
        const std::span<const std::string_view> features = std::span(kFeatures).subspan(program, program == kHemisphereProgram ? 0U : 1U);
        name = ScreenPass3D::getVariant(*shader, "occlusion3d", features, views);
    }

    return ScreenPass3D::getPipeline(composer, *shader, name, format, mask, views);
}

// The rows that each eye has of its own take the numbers and the turn of its camera, and the rows that the eyes share stay those of the block of one view.
AmbientOcclusion3D::State::StereoBlock AmbientOcclusion3D::State::makeStereoBlock(const Block& block, std::span<const ViewEffect3D::Eye> eyes) {
    StereoBlock stereo{.settings = block.settings, .halfSize = block.halfSize, .noise = block.noise};
    for (std::size_t eye = 0; eye < eyes.size(); ++eye) {
        const ViewEffect3D::Reconstruction& numbers = eyes[eye].reconstruction;
        const std::array<float, 16>& view = eyes[eye].viewMatrix.values;
        stereo.size[eye] = numbers.size;
        stereo.projection[eye] = numbers.projection;
        stereo.offsets[eye] = numbers.offsets;
        stereo.depth[eye] = numbers.depth;
        stereo.viewX[eye] = {view[0], view[4], view[8], 0.0F};
        stereo.viewY[eye] = {view[1], view[5], view[9], 0.0F};
        stereo.viewZ[eye] = {view[2], view[6], view[10], 0.0F};
    }

    return stereo;
}

// The pass of the halves writes its depth besides its color, which no other pass of the effect does.
gpu::Device::Pipeline AmbientOcclusion3D::State::getHalvesPipeline(graphics::FrameComposer& composer, int views) {
    std::string& name = programs[static_cast<std::size_t>(views - 1)][kHalvesProgram];
    if (name.empty()) {
        name = ScreenPass3D::getVariant(*shader, "occlusion3d", std::span(kFeatures).subspan(kHalvesProgram, 1), views);
    }

    const std::uint64_t key = shader->getProgramNumber(name);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); composer.getPipelineWaits().serves(found)) {
        return found;
    }

    const graphics::Shader::Program& made = shader->getProgram(device, name, views);
    const gpu::Device::ColorTarget color{.format = kNormalsFormat};
    const gpu::Device::DepthStencil depthStencil{.format = depthFormat, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = true};
    return shader->keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .compileQueue = composer.getPipelineWaits().getQueue(), .label = "haylen-occlusion3d-halves"}));
}

// Every program after it reads the depth and the normals of half the size, whose texels lie close together in the memory of the GPU, where the lookups of the full images spread over it.
void AmbientOcclusion3D::State::drawHalves(const Surfaces& surfaces, const Half& half, std::span<const std::byte> settings, int views) {
    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings bindings;
    bindings.textures[kDepthSlot] = surfaces.depth;
    bindings.samplers[kDepthSlot] = nearest;
    bindings.textures[kNormalsSlot] = surfaces.normals;
    bindings.samplers[kNormalsSlot] = nearest;

    const gpu::Device::ColorAttachment normals{.image = half.normals.get(), .load = gpu::Device::Load::DontCare};
    const gpu::Device::DepthStencilAttachment depth{.image = half.depth.get(), .depthLoad = gpu::Device::Load::DontCare, .depthStore = gpu::Device::Store::Store};
    ScreenPass3D::drawDepth(device, surfaces.composer, normals, depth, half.width, half.height, getHalvesPipeline(surfaces.composer, views), bindings, settings, "haylen-occlusion3d-halves-pass", views);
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
bool AmbientOcclusion3D::changesView() const {
    return state->options.intensity > 0.0F;
}

std::vector<std::string> AmbientOcclusion3D::getTileChanges(int reach) const {
    return {std::format("Ambient occlusion reads the surfaces at most {} pixels around each pixel, so its radius ends there where it covers more pixels.", reach)};
}

// The occlusion takes a pass that copies the depth and the normals of the G-buffer at half the size of the view, a pass at that size, which measures from them, the denoiser for the horizons, a pass that blurs the result at that size, and a pass at the size of the view, which brings it into the red channel of the occlusion image and keeps its other channels. The horizons of a view whose denoiser keeps its result measure nothing. A view of two eyes draws every pass as a pass of two views, each eye in its layer through its own numbers and turn.
bool AmbientOcclusion3D::render(const Surfaces& surfaces) {
    State& current = *state;
    current.loadShader(surfaces.shaders);
    const Method method = getMethod(surfaces.tier, current.device.getGpu().getCapabilities());
    const bool horizons = method == Method::Horizons;
    const gpu::Device::PixelFormat halfFormat = horizons ? kLightFormat : kOcclusionFormat;
    const int views = static_cast<int>(surfaces.eyes.size());
    const State::Half& half = current.prepareHalf(surfaces.view, surfaces.width, surfaces.height, views, halfFormat);
    const Options& options = current.options;
    const ViewEffect3D::Eye& first = surfaces.eyes.front();
    const std::array<float, 16>& view = first.viewMatrix.values;
    const bool turns = horizons && surfaces.motion.isValid();
    const std::array<float, 3> place = TilePlace3D::locate(surfaces.tile, 2);
    const ViewTile3D& tile = surfaces.tile;
    const float quarter = 0.25F * static_cast<float>(std::max(tile.width, tile.height));
    const float horizonReach = tile.reach > 0 ? std::min(quarter, static_cast<float>(tile.reach)) : quarter;
    const State::Block block{
        .reconstruction = first.reconstruction,
        .viewX = {view[0], view[4], view[8], 0.0F},
        .viewY = {view[1], view[5], view[9], 0.0F},
        .viewZ = {view[2], view[6], view[10], 0.0F},
        .settings = {options.radius, options.intensity, options.bias, surfaces.farDepth},
        .halfSize = {static_cast<float>(half.width), static_cast<float>(half.height), horizonReach, static_cast<float>(tile.reach)},
        .noise = {turns ? static_cast<float>(surfaces.frame % ViewEffect3D::kNoiseFrames) : 0.0F, place[0], place[1], 0.0F},
    };
    const State::StereoBlock stereo = views > 1 ? State::makeStereoBlock(block, surfaces.eyes) : State::StereoBlock{};
    const std::span<const std::byte> settings = views > 1 ? std::as_bytes(std::span(&stereo, 1)) : std::as_bytes(std::span(&block, 1));

    current.drawHalves(surfaces, half, settings, views);
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings measure;
    measure.textures[State::kDepthSlot] = half.depth.get();
    measure.samplers[State::kDepthSlot] = nearest;
    measure.textures[State::kNormalsSlot] = half.normals.get();
    measure.samplers[State::kNormalsSlot] = nearest;
    const std::size_t program = horizons ? State::kHorizonsProgram : State::kHemisphereProgram;
    const gpu::Device::ColorAttachment measured{.image = half.image.get(), .load = gpu::Device::Load::DontCare};
    if (!horizons || !current.getDenoiser().keeps(surfaces)) {
        ScreenPass3D::draw(current.device, surfaces.composer, measured, half.width, half.height, current.getPipeline(surfaces.composer, program, half.format, gpu::Device::ColorMask::All, views), measure, settings, "haylen-occlusion3d-pass", views);
    }

    const gpu::Device::Image gathered = horizons ? current.getDenoiser().denoise(surfaces, half.image.get(), half.width, half.height) : half.image.get();
    gpu::Device::Bindings blur;
    blur.textures[State::kDepthSlot] = half.depth.get();
    blur.samplers[State::kDepthSlot] = nearest;
    blur.textures[State::kHalfSlot] = gathered;
    blur.samplers[State::kHalfSlot] = nearest;
    const gpu::Device::ColorAttachment blurred{.image = half.blurred.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, surfaces.composer, blurred, half.width, half.height, current.getPipeline(surfaces.composer, State::kBlurProgram, kOcclusionFormat, gpu::Device::ColorMask::All, views), blur, settings, "haylen-occlusion3d-blur-pass", views);

    gpu::Device::Bindings upsample;
    upsample.textures[State::kDepthSlot] = surfaces.depth;
    upsample.samplers[State::kDepthSlot] = nearest;
    upsample.textures[State::kHalfDepthSlot] = half.depth.get();
    upsample.textures[State::kHalfSlot] = half.blurred.get();
    upsample.samplers[State::kHalfSlot] = nearest;
    const gpu::Device::ColorAttachment occlusion = surfaces.openOcclusion();
    ScreenPass3D::draw(current.device, surfaces.composer, occlusion, surfaces.width, surfaces.height, current.getPipeline(surfaces.composer, State::kUpsampleProgram, kOcclusionFormat, gpu::Device::ColorMask::Red, views), upsample, settings, "haylen-occlusion3d-upsample-pass", views);
    return horizons && current.denoiser->isSettling(surfaces);
}

} // namespace haylen::graphics3d
