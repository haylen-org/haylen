#include "haylen/3d/graphics/Denoiser3D.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs and pipelines of the denoiser and the images it keeps for each slot of a view.
struct Denoiser3D::State {
    // The images of one slot of a view: the history of this frame and of the frame before, which swap every frame, and two images that the passes of the spatial step take turns writing.
    struct Slot {
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> history;
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> passes;
        std::size_t current = 0;
        int width = 0;
        int height = 0;
        std::uint64_t frame = 0;
        bool filled = false;
    };

    // The block of both programs, laid out under the std140 rules, whose rows `denoise3d.glsl` describes.
    struct Block {
        ViewEffect3D::Reconstruction reconstruction;
        ViewEffect3D::Reconstruction previous;
        std::array<float, 4> settings{};
        std::array<float, 4> imageSize{};
        std::array<float, 4> blur{};
    };

    static constexpr std::size_t kNoisySlot = 0;
    static constexpr std::size_t kHistorySlot = 1;
    static constexpr std::size_t kDepthSlot = 2;
    static constexpr std::size_t kNormalsSlot = 3;
    static constexpr std::size_t kMotionSlot = 3;
    static constexpr std::size_t kPreviousDepthSlot = 4;
    static constexpr float kMaxHistory = 0.98F;
    static constexpr int kMaxPasses = 4;

    State(graphics::Device& graphics, gpu::Device::PixelFormat imageFormat, const Options& settings);

    void loadShader();
    [[nodiscard]] Slot& prepareSlot(std::size_t view, int width, int height);
    void drawPass(graphics::FrameComposer& composer, gpu::Device::Image destination, int width, int height, bool spatial, const gpu::Device::Bindings& bindings, const Block& block);

    graphics::Device& device;
    gpu::Device::PixelFormat format;
    Options options;
    std::optional<graphics::Shader> shader;
    std::vector<Slot> slots;
};

Denoiser3D::State::State(graphics::Device& graphics, gpu::Device::PixelFormat imageFormat, const Options& settings) : device(graphics), format(imageFormat), options(settings) {}

void Denoiser3D::Options::check() const {
    if (!(history >= 0.0F && history <= State::kMaxHistory)) {
        throw std::invalid_argument("The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.");
    }

    if (spatialPasses < 0 || spatialPasses > State::kMaxPasses) {
        throw std::invalid_argument("The spatial passes of a denoiser must be a whole number from 0 to 4.");
    }
}

// The programs are made the first time a view needs them, and their stages start compiling on the queue of preparations where the device compiles a program when it is made.
void Denoiser3D::State::loadShader() {
    if (shader) {
        return;
    }

    shader = graphics::Shader::parse(core::EmbeddedFiles::getDenoise3DShader());
    shader->prepare(device);
}

// A slot whose size changed makes its images again and starts its history over.
Denoiser3D::State::Slot& Denoiser3D::State::prepareSlot(std::size_t view, int width, int height) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Slot& slot = slots[view];
    if (slot.history[0].isValid() && slot.width == width && slot.height == height) {
        return slot;
    }

    gpu::Device& gpu = device.getGpu();
    for (std::size_t index = 0; index < 2; ++index) {
        slot.history[index] = device.own(gpu.makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-denoise3d-history"}));
        slot.passes[index] = device.own(gpu.makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-denoise3d-pass"}));
    }

    slot.width = width;
    slot.height = height;
    slot.filled = false;
    return slot;
}

void Denoiser3D::State::drawPass(graphics::FrameComposer& composer, gpu::Device::Image destination, int width, int height, bool spatial, const gpu::Device::Bindings& bindings, const Block& block) {
    const std::string_view program = spatial ? "denoise3d_spatial" : "denoise3d_temporal";
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, spatial ? 1U : 0U, program, format, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment color{.image = destination, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, composer, color, width, height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), spatial ? "haylen-denoise3d-spatial-pass" : "haylen-denoise3d-temporal-pass");
}

Denoiser3D::Denoiser3D(graphics::Device& device, gpu::Device::PixelFormat format, const Options& options) {
    options.check();
    const gpu::Device::FormatSupport& support = device.getGpu().getCapabilities().getFormat(format);
    if (!support.render || !support.filter) {
        throw std::invalid_argument("A denoiser needs a format that the device draws into and filters.");
    }

    state = std::make_unique<State>(device, format, options);
}

Denoiser3D::~Denoiser3D() = default;

const Denoiser3D::Options& Denoiser3D::getOptions() const noexcept {
    return state->options;
}

void Denoiser3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

// The temporal step writes the history of this frame, which the spatial step then blurs, and a view without motion or a slot that did not draw the frame before takes the image as it is in place of the history.
gpu::Device::Image Denoiser3D::denoise(const ViewEffect3D::Surfaces& surfaces, gpu::Device::Image noisy, int width, int height) {
    State& current = *state;
    current.loadShader();
    State::Slot& slot = current.prepareSlot(surfaces.view, width, height);
    const bool continues = slot.filled && slot.frame + 1 == surfaces.frame && surfaces.history;
    slot.frame = surfaces.frame;
    slot.filled = true;
    slot.current ^= 1U;

    const float scaleX = static_cast<float>(surfaces.width) / static_cast<float>(width);
    const float scaleY = static_cast<float>(surfaces.height) / static_cast<float>(height);
    State::Block block{.reconstruction = surfaces.reconstruction, .previous = surfaces.previousReconstruction, .settings = {current.options.history, surfaces.farDepth, continues ? 1.0F : 0.0F, 1.0F}, .imageSize = {static_cast<float>(width), static_cast<float>(height), scaleX, scaleY}, .blur = {current.options.followsRoughness ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}};

    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    gpu::Device::Image result = noisy;
    if (surfaces.motion.isValid()) {
        gpu::Device::Bindings temporal;
        temporal.textures[State::kNoisySlot] = noisy;
        temporal.samplers[State::kNoisySlot] = nearest;
        temporal.textures[State::kHistorySlot] = slot.history[slot.current ^ 1U].get();
        temporal.samplers[State::kHistorySlot] = linear;
        temporal.textures[State::kDepthSlot] = surfaces.depth;
        temporal.samplers[State::kDepthSlot] = nearest;
        temporal.textures[State::kMotionSlot] = surfaces.motion;
        temporal.samplers[State::kMotionSlot] = nearest;
        temporal.textures[State::kPreviousDepthSlot] = surfaces.previousDepth;
        temporal.samplers[State::kPreviousDepthSlot] = nearest;
        result = slot.history[slot.current].get();
        current.drawPass(surfaces.composer, result, width, height, false, temporal, block);
    }

    for (int pass = 0; pass < current.options.spatialPasses; ++pass) {
        block.settings[3] = static_cast<float>(1 << pass);
        gpu::Device::Bindings spatial;
        spatial.textures[State::kNoisySlot] = result;
        spatial.samplers[State::kNoisySlot] = nearest;
        spatial.textures[State::kDepthSlot] = surfaces.depth;
        spatial.samplers[State::kDepthSlot] = nearest;
        spatial.textures[State::kNormalsSlot] = surfaces.normals;
        spatial.samplers[State::kNormalsSlot] = nearest;
        const gpu::Device::Image written = slot.passes[static_cast<std::size_t>(pass) & 1U].get();
        current.drawPass(surfaces.composer, written, width, height, true, spatial, block);
        result = written;
    }

    return result;
}

// Each frame keeps the share of the history, so what the frames before a view held still left fades below a 255th after the log of 1 / 255 over the log of that share.
bool Denoiser3D::isSettling(const ViewEffect3D::Surfaces& surfaces) const noexcept {
    const float history = state->options.history;
    if (history <= 0.0F || !surfaces.motion.isValid()) {
        return false;
    }

    const auto frames = static_cast<std::uint64_t>(std::ceil(std::log(1.0F / 255.0F) / std::log(history)));
    return surfaces.stillFrames < frames;
}

} // namespace haylen::graphics3d
