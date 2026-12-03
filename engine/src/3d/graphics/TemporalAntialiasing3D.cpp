#include "haylen/3d/graphics/TemporalAntialiasing3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The program of the method and the two images of the history that it keeps for each slot of a view, which take turns: one holds the frame before while the other takes the frame.
struct TemporalAntialiasing3D::State {
    struct History {
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> images;
        std::size_t index = 0;
        int width = 0;
        int height = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        bool fresh = true;
    };

    // The block of the program, laid out under the std140 rules, whose rows `taa3d.glsl` describes.
    struct Block {
        std::array<float, 4> settings{};
        std::array<float, 4> size{};
    };

    static constexpr std::size_t kLightSlot = 0;
    static constexpr std::size_t kHistorySlot = 1;
    static constexpr std::size_t kMotionSlot = 2;
    static constexpr std::size_t kDepthSlot = 3;

    // The share of a level of 255 under which the history of a view that holds still no longer moves its light.
    static constexpr float kSettledShare = 1.0F / 255.0F;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader();
    [[nodiscard]] History& prepareHistory(std::size_t view, int width, int height, gpu::Device::PixelFormat format);
    [[nodiscard]] std::uint64_t getSettleFrames() const noexcept;
    [[nodiscard]] static float getRadicalInverse(std::uint64_t index, std::uint64_t base) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<History> histories;
};

TemporalAntialiasing3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

void TemporalAntialiasing3D::Options::check() const {
    if (!(std::isfinite(feedback) && feedback >= 0.0F && feedback < 1.0F)) {
        throw std::invalid_argument("The feedback of temporal antialiasing must be a number from 0 up to 1, without 1.");
    }

    if (!(std::isfinite(varianceClip) && varianceClip > 0.0F)) {
        throw std::invalid_argument("The variance clip of temporal antialiasing must be a finite number above 0.");
    }
}

void TemporalAntialiasing3D::State::loadShader() {
    if (shader) {
        return;
    }

    shader = graphics::Shader::parse(core::EmbeddedFiles::getTaa3DShader());
    shader->prepare(device);
}

// A slot keeps its images while the view keeps its size and format, and new images start the history over.
TemporalAntialiasing3D::State::History& TemporalAntialiasing3D::State::prepareHistory(std::size_t view, int width, int height, gpu::Device::PixelFormat format) {
    if (view >= histories.size()) {
        histories.resize(view + 1);
    }

    History& history = histories[view];
    if (history.images[0].isValid() && history.width == width && history.height == height && history.format == format) {
        return history;
    }

    for (graphics::GpuObject<gpu::Device::Image>& image : history.images) {
        image = device.own(device.getGpu().makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-taa3d-history"}));
    }

    history.width = width;
    history.height = height;
    history.format = format;
    history.fresh = true;
    return history;
}

// The light of the first frame of a still view keeps a share of feedback to the power of the frames in the history, so the history settles once that share falls under a level of 255.
std::uint64_t TemporalAntialiasing3D::State::getSettleFrames() const noexcept {
    if (options.feedback <= 0.0F) {
        return 1;
    }

    return static_cast<std::uint64_t>(std::ceil(std::log(kSettledShare) / std::log(options.feedback)));
}

// The digits of the index in the base, mirrored behind the point, which spreads the points of a sequence evenly over 0 to 1.
float TemporalAntialiasing3D::State::getRadicalInverse(std::uint64_t index, std::uint64_t base) noexcept {
    float result = 0.0F;
    float fraction = 1.0F / static_cast<float>(base);
    while (index > 0) {
        result += static_cast<float>(index % base) * fraction;
        index /= base;
        fraction /= static_cast<float>(base);
    }

    return result;
}

TemporalAntialiasing3D::TemporalAntialiasing3D(graphics::Device& device) : TemporalAntialiasing3D(device, Options{}) {}

TemporalAntialiasing3D::TemporalAntialiasing3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

TemporalAntialiasing3D::~TemporalAntialiasing3D() = default;

const TemporalAntialiasing3D::Options& TemporalAntialiasing3D::getOptions() const noexcept {
    return state->options;
}

void TemporalAntialiasing3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

Antialiasing3D::Support TemporalAntialiasing3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    if (!capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "This device draws into no images of half floats, which hold the motion that temporal antialiasing follows, so views smooth their edges with their samples alone."};
    }

    return {};
}

Antialiasing3D::Needs TemporalAntialiasing3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.motion = true, .jitter = true};
}

// The points of the sequence of Halton in bases 2 and 3 from its second point, moved around the middle of the pixel.
math::Vec2 TemporalAntialiasing3D::getJitter(std::uint64_t frame) const {
    const std::uint64_t index = frame % kJitterFrames + 1;
    return {State::getRadicalInverse(index, 2) - 0.5F, State::getRadicalInverse(index, 3) - 0.5F};
}

// Each tile gathers its own history over its frames and reads the light around each pixel alone.
std::vector<std::string> TemporalAntialiasing3D::getTileChanges(int) const {
    return {};
}

// The light of the frame and the history of the frame before blend into the other image of the history, which the view then shows and which the next frame reads.
Antialiasing3D::Result TemporalAntialiasing3D::render(const Frame& frame) {
    State& current = *state;
    current.loadShader();
    State::History& history = current.prepareHistory(frame.view, frame.width, frame.height, frame.format);
    const std::size_t next = history.index ^ 1U;
    const bool kept = frame.history && !history.fresh;
    const State::Block block{
        .settings = {current.options.feedback, current.options.varianceClip, kept ? 1.0F : 0.0F, frame.farDepth < 0.5F ? 1.0F : 0.0F},
        .size = {static_cast<float>(frame.width), static_cast<float>(frame.height), frame.compresses ? 1.0F : 0.0F, 0.0F},
    };

    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings bindings;
    bindings.textures[State::kLightSlot] = frame.light;
    bindings.samplers[State::kLightSlot] = nearest;
    bindings.textures[State::kHistorySlot] = history.images[history.index].get();
    bindings.samplers[State::kHistorySlot] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    bindings.textures[State::kMotionSlot] = frame.motion;
    bindings.samplers[State::kMotionSlot] = nearest;
    bindings.textures[State::kDepthSlot] = frame.depth;
    bindings.samplers[State::kDepthSlot] = nearest;

    const gpu::Device::ColorAttachment output{.image = history.images[next].get(), .load = gpu::Device::Load::DontCare};
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, *current.shader, 0, "taa3d", frame.format, gpu::Device::ColorMask::All);
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-taa3d-pass");
    history.index = next;
    history.fresh = false;
    return {.light = history.images[next].get(), .settling = frame.stillFrames < current.getSettleFrames()};
}

} // namespace haylen::graphics3d
