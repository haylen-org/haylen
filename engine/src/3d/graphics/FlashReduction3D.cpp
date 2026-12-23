#include "haylen/3d/graphics/FlashReduction3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the images that it keeps for each slot of a view: the luminance of the frame, and the two images of the limits of its cells, which take turns, one with the limits of the frame before while the other takes those of the frame.
struct FlashReduction3D::State {
    struct History {
        graphics::GpuObject<gpu::Device::Image> measured;
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> limits;
        std::size_t index = 0;
        std::uint64_t frame = 0;
        float stillTime = 0.0F;
    };

    // The block of each program holds one row, which `flash3d.glsl` describes.
    using Row = std::array<float, 4>;

    static constexpr int kMeasuredSide = 64;
    static constexpr int kCells = 16;
    static constexpr gpu::Device::PixelFormat kMeasuredFormat = gpu::Device::PixelFormat::R16Float;
    static constexpr gpu::Device::PixelFormat kLimitFormat = gpu::Device::PixelFormat::Rg16Float;

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    [[nodiscard]] History& prepareHistory(std::size_t view);
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeImage(int side, gpu::Device::PixelFormat format);
    void measure(const Frame& frame, const History& history);
    void limit(const Frame& frame, History& history, float rise, bool fresh);
    void dim(const Frame& frame, const History& history, gpu::Device::Image light, gpu::Device::Image output);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<History> histories;
};

void FlashReduction3D::Options::check() const {
    if (!(std::isfinite(maxRise) && maxRise > 0.0F)) {
        throw std::invalid_argument("The most that a flash reduction lets a part of the view brighten in a second must be a finite number above 0.");
    }
}

FlashReduction3D::State::History& FlashReduction3D::State::prepareHistory(std::size_t view) {
    if (view >= histories.size()) {
        histories.resize(view + 1);
    }

    History& history = histories[view];
    if (!history.measured.isValid()) {
        history.measured = makeImage(kMeasuredSide, kMeasuredFormat);
        for (graphics::GpuObject<gpu::Device::Image>& image : history.limits) {
            image = makeImage(kCells, kLimitFormat);
        }
    }

    return history;
}

graphics::GpuObject<gpu::Device::Image> FlashReduction3D::State::makeImage(int side, gpu::Device::PixelFormat format) {
    return device.own(device.getGpu().makeImage({.width = side, .height = side, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-flash3d"}));
}

void FlashReduction3D::State::measure(const Frame& frame, const History& history) {
    constexpr float kLookup = 1.0F / static_cast<float>(4 * kMeasuredSide);
    constexpr std::array<std::string_view, 1> kLayer{"layer"};
    const bool layers = frame.eyes.size() > 1;
    const std::span<const std::string_view> features = layers ? std::span<const std::string_view>(kLayer) : std::span<const std::string_view>();
    const Row settings{kLookup, kLookup, 0.0F, 0.0F};

    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, layers ? 1 : 0, "flash3d_measure", features, kMeasuredFormat, gpu::Device::ColorMask::All, 1);
    const gpu::Device::ColorAttachment output{.image = history.measured.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, output, kMeasuredSide, kMeasuredSide, pipeline, bindings, std::as_bytes(std::span(&settings, 1)), "haylen-flash3d-measure-pass");
}

void FlashReduction3D::State::limit(const Frame& frame, History& history, float rise, bool fresh) {
    const std::size_t next = history.index ^ 1U;
    const Row settings{rise, fresh ? 1.0F : 0.0F, 0.0F, 0.0F};

    gpu::Device::Bindings bindings;
    bindings.textures[0] = history.measured.get();
    bindings.textures[1] = history.limits[history.index].get();
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, 2, "flash3d_limit", kLimitFormat, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment output{.image = history.limits[next].get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, output, kCells, kCells, pipeline, bindings, std::as_bytes(std::span(&settings, 1)), "haylen-flash3d-limit-pass");
    history.index = next;
}

void FlashReduction3D::State::dim(const Frame& frame, const History& history, gpu::Device::Image light, gpu::Device::Image output) {
    const Row size{1.0F / static_cast<float>(frame.width), 1.0F / static_cast<float>(frame.height), 0.0F, 0.0F};
    const auto views = static_cast<int>(frame.eyes.size());

    gpu::Device::Bindings bindings;
    bindings.textures[0] = light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    bindings.textures[1] = history.limits[history.index].get();
    bindings.samplers[1] = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, 3, "flash3d_dim", {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment target{.image = output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, target, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&size, 1)), "haylen-flash3d-dim-pass", views);
}

FlashReduction3D::FlashReduction3D(graphics::Device& device) : FlashReduction3D(device, Options{}) {}

FlashReduction3D::FlashReduction3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

FlashReduction3D::~FlashReduction3D() = default;

const FlashReduction3D::Options& FlashReduction3D::getOptions() const noexcept {
    return state->options;
}

void FlashReduction3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support FlashReduction3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    if (!capabilities.getFormat(State::kMeasuredFormat).render || !capabilities.getFormat(State::kLimitFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "This device draws into no images of half floats, which hold the brightness that a flash reduction follows, so views show their flashes."};
    }

    return {};
}

PostEffect3D::Needs FlashReduction3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage FlashReduction3D::getStage() const noexcept {
    return Stage::Display;
}

void FlashReduction3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> FlashReduction3D::getTileChanges(int, const PostSettings3D&) const {
    return {};
}

// A view that the effect did not draw in the frame before, such as while it was off, starts from the light it shows. Light that comes up in one frame reaches the white of the display within 1 over the rise seconds, so a view that holds still settles after that time.
FlashReduction3D::Result FlashReduction3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (!frame.reducedMotion && !options.always) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    if (!current.shader) {
        current.shader = frame.shaders.get("flash3d");
        current.shader->prepare(current.device);
    }

    State::History& history = current.prepareHistory(frame.view);
    const bool fresh = !frame.history || history.frame + 1 != frame.frame;
    history.frame = frame.frame;
    history.stillTime = fresh || frame.stillFrames == 0 ? 0.0F : history.stillTime + frame.seconds;
    current.measure(frame, history);
    current.limit(frame, history, options.maxRise * frame.seconds, fresh);
    current.dim(frame, history, frame.light, frame.output);
    if (frame.additive.isValid()) {
        current.dim(frame, history, frame.additive, frame.additiveOutput);
    }

    return {.light = frame.output, .additive = frame.additive.isValid() ? frame.additiveOutput : gpu::Device::Image{}, .settling = !fresh && history.stillTime * options.maxRise < 1.0F};
}

} // namespace haylen::graphics3d
