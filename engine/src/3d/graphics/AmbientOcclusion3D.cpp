#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect.hpp"

namespace haylen::graphics3d {

// The programs and pipelines of the effect, and the image of half the size that it keeps for each slot of a view.
struct AmbientOcclusion3D::State {
    // The image of half the size of a view, which keeps its size while the view does.
    struct Half {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::R8;
    };

    // The block of both programs, laid out under the std140 rules: the numbers that place the pixels of the view, the rows of the turn of the world into the space of the camera, the settings and the size of the image of half the size.
    struct Block {
        ViewEffect3D::Reconstruction reconstruction;
        std::array<float, 4> viewX{};
        std::array<float, 4> viewY{};
        std::array<float, 4> viewZ{};
        std::array<float, 4> settings{};
        std::array<float, 4> halfSize{};
    };

    // The turn block of the vertex stage that covers the viewport, which an image of a view never turns.
    struct TurnBlock {
        std::array<float, 4> turn{1.0F, 0.0F, 0.0F, 1.0F};
    };

    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kHalfSlot = 2;

    State(graphics::Device& graphics, core::JobSystem& workers, const Options& settings);

    void loadShader();
    [[nodiscard]] const Half& prepareHalf(std::size_t view, int width, int height, gpu::Device::PixelFormat format);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(std::string_view program, gpu::Device::PixelFormat format);
    void drawPass(graphics::FrameComposer& composer, gpu::Device::Image destination, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, const Block& block, std::string_view label);

    graphics::Device& device;
    core::JobSystem& jobs;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Half> halves;
};

AmbientOcclusion3D::State::State(graphics::Device& graphics, core::JobSystem& workers, const Options& settings) : device(graphics), jobs(workers), options(settings) {}

// The programs are made the first time a view runs the effect, and their stages start compiling on the I/O pool where the device compiles a program when it is made.
void AmbientOcclusion3D::State::loadShader() {
    if (shader) {
        return;
    }

    shader = graphics::Shader::parse(core::EmbeddedFiles::getOcclusion3DShader());
    shader->prepare(device, jobs);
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

// The pipelines live with the program, one for each program and format of the image it writes.
gpu::Device::Pipeline AmbientOcclusion3D::State::getPipeline(std::string_view program, gpu::Device::PixelFormat format) {
    const std::uint64_t key = (program == "occlusion3d_blur" ? 1U : 0U) | (static_cast<std::uint64_t>(format) << 8U);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format};
    const graphics::Shader::Program& made = shader->getProgram(device, program);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = device.own(device.getGpu().makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .label = "haylen-occlusion3d"}));
    return shader->keepPipeline(key, std::move(pipeline));
}

void AmbientOcclusion3D::State::drawPass(graphics::FrameComposer& composer, gpu::Device::Image destination, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, const Block& block, std::string_view label) {
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = destination, .load = gpu::Device::Load::DontCare};
    composer.beginPass({.colors = std::span(&color, 1), .label = label});

    const math::Rect pixels{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(pipeline);
    gpu.applyBindings(bindings);

    const TurnBlock turn;
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    gpu.draw(0, 3, 1);
    composer.endPass();
}

AmbientOcclusion3D::AmbientOcclusion3D(graphics::Device& device, core::JobSystem& jobs) : AmbientOcclusion3D(device, jobs, Options{}) {}

AmbientOcclusion3D::AmbientOcclusion3D(graphics::Device& device, core::JobSystem& jobs, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, jobs, options);
}

AmbientOcclusion3D::~AmbientOcclusion3D() = default;

const AmbientOcclusion3D::Options& AmbientOcclusion3D::getOptions() const noexcept {
    return state->options;
}

void AmbientOcclusion3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

// The occlusion takes two passes: one at half the size of the view, which reads the depth and the normals of the G-buffer, and one at its size, which blurs the first into the occlusion image of the view.
bool AmbientOcclusion3D::render(const Surfaces& surfaces) {
    State& current = *state;
    current.loadShader();
    const State::Half& half = current.prepareHalf(surfaces.view, surfaces.width, surfaces.height, surfaces.occlusionFormat);
    const Options& options = current.options;
    const std::array<float, 16>& view = surfaces.viewMatrix.values;
    const State::Block block{
        .reconstruction = surfaces.reconstruction,
        .viewX = {view[0], view[4], view[8], 0.0F},
        .viewY = {view[1], view[5], view[9], 0.0F},
        .viewZ = {view[2], view[6], view[10], 0.0F},
        .settings = {options.radius, options.intensity, options.bias, surfaces.farDepth},
        .halfSize = {static_cast<float>(half.width), static_cast<float>(half.height), 0.0F, 0.0F},
    };

    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings measure;
    measure.textures[State::kDepthSlot] = surfaces.depth;
    measure.samplers[State::kDepthSlot] = nearest;
    measure.textures[State::kNormalsSlot] = surfaces.normals;
    measure.samplers[State::kNormalsSlot] = nearest;
    current.drawPass(surfaces.composer, half.image.get(), half.width, half.height, current.getPipeline("occlusion3d", half.format), measure, block, "haylen-occlusion3d-pass");

    gpu::Device::Bindings blur;
    blur.textures[State::kDepthSlot] = surfaces.depth;
    blur.samplers[State::kDepthSlot] = nearest;
    blur.textures[State::kHalfSlot] = half.image.get();
    blur.samplers[State::kHalfSlot] = nearest;
    current.drawPass(surfaces.composer, surfaces.occlusion, surfaces.width, surfaces.height, current.getPipeline("occlusion3d_blur", surfaces.occlusionFormat), blur, block, "haylen-occlusion3d-blur-pass");
    return true;
}

} // namespace haylen::graphics3d
