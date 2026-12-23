#include "haylen/3d/graphics/TemporalAntialiasing3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The program of the method and the two images of the history that it keeps for each slot of a view, which take turns: one holds the frame before while the other takes the frame, with the frames that the history weighs as and the frames in a row that it gathered while the view held still. A view that keeps added light keeps a history of that light in two images of its own, which take the same turns, and `addedKept` tells that the frame before wrote it.
struct TemporalAntialiasing3D::State {
    struct History {
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> images;
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> added;
        std::size_t index = 0;
        int width = 0;
        int height = 0;
        int views = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        std::uint64_t gathered = 0;
        std::uint64_t still = 0;
        bool fresh = true;
        bool addedKept = false;
    };

    // The block of the program, laid out under the std140 rules, whose rows `taa3d.glsl` describes.
    struct Block {
        std::array<float, 4> settings{};
        std::array<float, 4> size{};
        std::array<float, 4> source{};
    };

    // The programs of the package `taa3d`: the one of a view whose light keeps its size, and the one that takes the light to the size of its output.
    static constexpr std::array<std::string_view, 2> kPrograms{"taa3d", "taa3d_upscale"};

    static constexpr std::size_t kLightSlot = 0;
    static constexpr std::size_t kHistorySlot = 1;
    static constexpr std::size_t kMotionSlot = 2;
    static constexpr std::size_t kDepthSlot = 3;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] History& prepareHistory(const Frame& frame, bool adds);
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeImage(const Frame& frame, std::string_view label);
    [[nodiscard]] std::uint64_t getGatheringFrames() const noexcept;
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

void TemporalAntialiasing3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("taa3d");
    shader->prepare(device);
}

// A slot keeps its images while the light that it returns keeps its size, its format and its count of views, and new images start the history over. A view with added light whose frame before wrote none starts both histories over, so the two gather the same frames.
TemporalAntialiasing3D::State::History& TemporalAntialiasing3D::State::prepareHistory(const Frame& frame, bool adds) {
    if (frame.view >= histories.size()) {
        histories.resize(frame.view + 1);
    }

    History& history = histories[frame.view];
    const bool sized = history.images[0].isValid() && history.width == frame.outputWidth && history.height == frame.outputHeight && history.format == frame.format && history.views == frame.getViews();
    if (!sized) {
        for (graphics::GpuObject<gpu::Device::Image>& image : history.images) {
            image = makeImage(frame, "haylen-taa3d-history");
        }

        history.added = {};
        history.width = frame.outputWidth;
        history.height = frame.outputHeight;
        history.views = frame.getViews();
        history.format = frame.format;
        history.fresh = true;
    }

    if (adds && !history.added[0].isValid()) {
        for (graphics::GpuObject<gpu::Device::Image>& image : history.added) {
            image = makeImage(frame, "haylen-taa3d-added-history");
        }
    }

    if (adds && !history.addedKept) {
        history.fresh = true;
    }

    history.addedKept = adds;
    return history;
}

// An image of the history of the size and format of the light that the method returns, with a layer for each eye of a view of two eyes.
graphics::GpuObject<gpu::Device::Image> TemporalAntialiasing3D::State::makeImage(const Frame& frame, std::string_view label) {
    const gpu::Device::TextureType type = frame.getViews() > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    return device.makeImage({.type = type, .width = frame.outputWidth, .height = frame.outputHeight, .layers = frame.getViews(), .format = frame.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = label});
}

// A history that keeps the share of the feedback in every frame weighs as much as the feedback over 1 minus the feedback frames, 9 for 0.9, which a view that starts holding still gathers on from.
std::uint64_t TemporalAntialiasing3D::State::getGatheringFrames() const noexcept {
    return static_cast<std::uint64_t>(std::ceil(static_cast<double>(options.feedback) / (1.0 - static_cast<double>(options.feedback))));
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
    return {.motion = true, .jitter = true, .upscales = true};
}

// The points of the sequence of Halton in bases 2 and 3 from its second point, moved around the middle of the pixel, whose cycle fits the frames that a still view gathers whole times. A view that upscales runs through more of them, as many for each pixel of its output as it has for its own pixels at the size of its light.
math::Vec2 TemporalAntialiasing3D::getJitter(std::uint64_t frame, float enlargement) const {
    static_assert(ViewEffect3D::kNoiseFrames % kJitterFrames == 0 && std::has_single_bit(ViewEffect3D::kNoiseFrames) && std::has_single_bit(kJitterFrames));
    const float most = static_cast<float>(ViewEffect3D::kNoiseFrames) / static_cast<float>(kJitterFrames);
    const float outputs = std::clamp(enlargement * enlargement, 1.0F, most);
    const std::uint64_t cycle = kJitterFrames * std::bit_ceil(static_cast<std::uint64_t>(std::ceil(outputs)));
    const std::uint64_t index = frame % cycle + 1;
    return {State::getRadicalInverse(index, 2) - 0.5F, State::getRadicalInverse(index, 3) - 0.5F};
}

// Each tile gathers its own history over its frames and reads the light around each pixel alone.
std::vector<std::string> TemporalAntialiasing3D::getTileChanges(int) const {
    return {};
}

// The light of the frame and the history of the frame before blend into the other image of the history, which the view then shows and which the next frame reads. While the view holds still, the history gathers the plain average of the frames without following motion or clipping, and once it gathered `ViewEffect3D::kNoiseFrames` frames in a row, which hold every offset of the jitter and every pattern of the noise of the effects, the view shows that history while it holds still. The added light of a view that keeps it gathers the same way in a history of its own, and a view of two eyes gathers both eyes at once, with the same jitter, in histories of a layer for each eye. A view that upscales gathers the light of its samples into the pixels of a history of the size of its output, each by how close to the pixel it lies.
Antialiasing3D::Result TemporalAntialiasing3D::render(const Frame& frame) {
    State& current = *state;
    current.loadShader(frame.shaders);
    const bool adds = frame.additive.isValid();
    State::History& history = current.prepareHistory(frame, adds);
    const bool kept = frame.history && !history.fresh;
    const bool holds = kept && frame.stillFrames > 0 && current.options.feedback > 0.0F;
    if (holds && history.still >= ViewEffect3D::kNoiseFrames) {
        ++history.still;
        return {.light = history.images[history.index].get(), .additive = adds ? history.added[history.index].get() : gpu::Device::Image{}, .settling = false};
    }

    float share = 0.0F;
    if (holds) {
        // The history of the frames before the view held still weighs as one of the frames that it gathers.
        history.gathered = history.still == 0 ? 1 : history.gathered;
        share = static_cast<float>(history.gathered) / static_cast<float>(history.gathered + 1);
        history.gathered += 1;
        history.still += 1;
    } else if (kept) {
        share = current.options.feedback;
        history.gathered = current.getGatheringFrames();
        history.still = 0;
    } else {
        history.gathered = 1;
        history.still = 0;
    }

    const std::size_t next = history.index ^ 1U;
    const std::size_t program = frame.upscales() ? 1 : 0;
    const State::Block block{
        .settings = {share, current.options.varianceClip, kept ? 1.0F : 0.0F, frame.farDepth < 0.5F ? 1.0F : 0.0F},
        .size = {static_cast<float>(frame.outputWidth), static_cast<float>(frame.outputHeight), frame.compresses ? 1.0F : 0.0F, holds ? 1.0F : 0.0F},
        .source = {static_cast<float>(frame.width), static_cast<float>(frame.height), frame.jitter.x, frame.jitter.y},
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
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, *current.shader, program, State::kPrograms[program], {}, frame.format, gpu::Device::ColorMask::All, frame.getViews());
    ScreenPass3D::draw(current.device, frame.composer, output, frame.outputWidth, frame.outputHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-taa3d-pass", frame.getViews());
    if (adds) {
        bindings.textures[State::kLightSlot] = frame.additive;
        bindings.textures[State::kHistorySlot] = history.added[history.index].get();
        const gpu::Device::ColorAttachment added{.image = history.added[next].get(), .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(current.device, frame.composer, added, frame.outputWidth, frame.outputHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-taa3d-added-pass", frame.getViews());
    }

    history.index = next;
    history.fresh = false;
    return {.light = history.images[next].get(), .additive = adds ? history.added[next].get() : gpu::Device::Image{}, .settling = history.still < ViewEffect3D::kNoiseFrames};
}

} // namespace haylen::graphics3d
