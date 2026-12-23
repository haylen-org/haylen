#include "haylen/3d/graphics/Afterimage3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The program of the effect and the images that it keeps for each slot of a view: two images of the light, which take turns, one with the trail of the frame before while the other takes that of the frame, and two of the added light of a view that keeps it.
struct Afterimage3D::State {
    using Images = std::array<graphics::GpuObject<gpu::Device::Image>, 2>;

    struct Trail {
        Images light;
        Images added;
        std::size_t index = 0;
        int width = 0;
        int height = 0;
        std::size_t eyes = 0;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba16Float;
        std::uint64_t frame = 0;
        float stillTime = 0.0F;
    };

    // The times of the persistence after which nothing of a trail is left on a screen.
    static constexpr float kFadeTimes = 4.0F;

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    [[nodiscard]] bool prepare(const Frame& frame, Trail& trail);
    void makeImages(const Frame& frame, Images& images);
    void fade(const Frame& frame, const Images& images, std::size_t index, gpu::Device::Image light, float share, std::string_view label);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Trail> trails;
};

void Afterimage3D::Options::check() const {
    if (!(persistence > 0.0F && persistence <= 10.0F)) {
        throw std::invalid_argument("The persistence of an afterimage must be above 0 and at most 10 seconds.");
    }
}

void Afterimage3D::State::makeImages(const Frame& frame, Images& images) {
    const auto views = static_cast<int>(frame.eyes.size());
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (graphics::GpuObject<gpu::Device::Image>& image : images) {
        image = device.own(device.getGpu().makeImage({.type = type, .width = frame.width, .height = frame.height, .layers = views, .format = frame.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-afterimage3d"}));
    }
}

// The images follow the size, the format and the eyes of the view, and tell whether they hold the trail of the frame before.
bool Afterimage3D::State::prepare(const Frame& frame, Trail& trail) {
    const bool adds = frame.additive.isValid();
    const bool kept = trail.width == frame.width && trail.height == frame.height && trail.eyes == frame.eyes.size() && trail.format == frame.format && trail.added[0].isValid() == adds;
    if (!kept) {
        makeImages(frame, trail.light);
        trail.added = {};
        if (adds) {
            makeImages(frame, trail.added);
        }

        trail.width = frame.width;
        trail.height = frame.height;
        trail.eyes = frame.eyes.size();
        trail.format = frame.format;
    }

    const bool holds = kept && frame.history && trail.frame + 1 == frame.frame;
    trail.frame = frame.frame;
    return holds;
}

void Afterimage3D::State::fade(const Frame& frame, const Images& images, std::size_t index, gpu::Device::Image light, float share, std::string_view label) {
    const std::array<float, 4> trail{share, 0.0F, 0.0F, 0.0F};
    const auto views = static_cast<int>(frame.eyes.size());

    gpu::Device::Bindings bindings;
    bindings.textures[0] = light;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    bindings.textures[1] = images[index ^ 1U].get();
    bindings.samplers[1] = bindings.samplers[0];
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(device, *shader, 0, "afterimage3d", {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = images[index].get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, output, frame.width, frame.height, pipeline, bindings, std::as_bytes(std::span(&trail, 1)), label, views);
}

Afterimage3D::Afterimage3D(graphics::Device& device) : Afterimage3D(device, Options{}) {}

Afterimage3D::Afterimage3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

Afterimage3D::~Afterimage3D() = default;

const Afterimage3D::Options& Afterimage3D::getOptions() const noexcept {
    return state->options;
}

void Afterimage3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support Afterimage3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Needs Afterimage3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

PostEffect3D::Stage Afterimage3D::getStage() const noexcept {
    return Stage::Display;
}

void Afterimage3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> Afterimage3D::getTileChanges(int, const PostSettings3D&) const {
    return {};
}

// A view without the frame before draws its light into the image of the trail alone, and a view that holds still settles once the trail is gone.
Afterimage3D::Result Afterimage3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (frame.reducedMotion) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    if (!current.shader) {
        current.shader = frame.shaders.get("afterimage3d");
        current.shader->prepare(current.device);
    }

    if (frame.view >= current.trails.size()) {
        current.trails.resize(frame.view + 1);
    }

    State::Trail& trail = current.trails[frame.view];
    const bool holds = current.prepare(frame, trail);
    const float share = holds ? std::pow(0.1F, frame.seconds / options.persistence) : 0.0F;
    trail.stillTime = !holds ? options.persistence * State::kFadeTimes : frame.stillFrames == 0 ? 0.0F : trail.stillTime + frame.seconds;
    trail.index ^= 1U;
    current.fade(frame, trail.light, trail.index, frame.light, share, "haylen-afterimage3d-pass");
    if (frame.additive.isValid()) {
        current.fade(frame, trail.added, trail.index, frame.additive, share, "haylen-afterimage3d-added-pass");
    }

    return {.light = trail.light[trail.index].get(), .additive = frame.additive.isValid() ? trail.added[trail.index].get() : gpu::Device::Image{}, .settling = trail.stillTime < options.persistence * State::kFadeTimes};
}

} // namespace haylen::graphics3d
