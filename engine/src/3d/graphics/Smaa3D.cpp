#include "haylen/3d/graphics/Smaa3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs of the method and the images of the edges and of the weights that it keeps for each slot of a view.
struct Smaa3D::State {
    struct Images {
        graphics::GpuObject<gpu::Device::Image> edges;
        graphics::GpuObject<gpu::Device::Image> weights;
        int width = 0;
        int height = 0;
        int views = 0;
    };

    // The blocks of `smaa3d_edges` and `smaa3d_weights`, laid out under the std140 rules, whose rows `smaa3d.glsl` describes.
    struct Block {
        std::array<float, 4> settings{};
    };

    static constexpr std::array<std::string_view, 3> kPrograms{"smaa3d_edges", "smaa3d_weights", "smaa3d_blend"};
    static constexpr std::size_t kLightSlot = 0;
    static constexpr std::size_t kWeightsSlot = 1;

    // The edges and the shares of the blend lie between 0 and 1, which 8 bits hold.
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba8;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] Images& prepareImages(std::size_t view, int width, int height, int views);
    [[nodiscard]] static int getReachedSteps(int steps, int reach) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Images> slots;
};

Smaa3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

void Smaa3D::Options::check() const {
    if (!(std::isfinite(threshold) && threshold >= 0.0F && threshold <= 1.0F && std::isfinite(cornerRounding) && cornerRounding >= 0.0F && cornerRounding <= 1.0F)) {
        throw std::invalid_argument("The threshold and the corner rounding of subpixel morphological antialiasing must be numbers from 0 to 1.");
    }

    if (!(std::isfinite(localContrast) && localContrast >= 1.0F)) {
        throw std::invalid_argument("The local contrast of subpixel morphological antialiasing must be a finite number of at least 1.");
    }

    if (searchSteps < 1 || searchSteps > kMaxSearchSteps) {
        throw std::invalid_argument(std::format("The search steps of subpixel morphological antialiasing must be from 1 to {}.", kMaxSearchSteps));
    }

    if (diagonalSteps < 0 || diagonalSteps > kMaxDiagonalSteps) {
        throw std::invalid_argument(std::format("The diagonal steps of subpixel morphological antialiasing must be from 0 to {}.", kMaxDiagonalSteps));
    }
}

void Smaa3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("smaa3d");
    shader->prepare(device);
}

// A slot keeps its images while the view keeps its size and its count of views, and a view of two eyes keeps arrays of a layer for each eye.
Smaa3D::State::Images& Smaa3D::State::prepareImages(std::size_t view, int width, int height, int views) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Images& images = slots[view];
    if (images.edges.isValid() && images.width == width && images.height == height && images.views == views) {
        return images;
    }

    gpu::Device& gpu = device.getGpu();
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    images.edges = device.own(gpu.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-smaa3d-edges"}));
    images.weights = device.own(gpu.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-smaa3d-weights"}));
    images.width = width;
    images.height = height;
    images.views = views;
    return images;
}

Smaa3D::Smaa3D(graphics::Device& device) : Smaa3D(device, Options{}) {}

Smaa3D::Smaa3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

Smaa3D::~Smaa3D() = default;

const Smaa3D::Options& Smaa3D::getOptions() const noexcept {
    return state->options;
}

void Smaa3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

Antialiasing3D::Support Smaa3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

Antialiasing3D::Needs Smaa3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

math::Vec2 Smaa3D::getJitter(std::uint64_t) const {
    return {};
}

// A search reads two pixels past its last step, where it looks for the edges that cross its end, and a reach of 0 bounds nothing.
int Smaa3D::State::getReachedSteps(int steps, int reach) noexcept {
    return reach > 0 ? std::min(steps, std::max(reach - 2, 0)) : steps;
}

std::vector<std::string> Smaa3D::getTileChanges(int reach) const {
    const Options& options = state->options;
    std::vector<std::string> changes;
    const int steps = State::getReachedSteps(options.searchSteps, reach);
    if (steps != options.searchSteps) {
        changes.push_back(std::format("Subpixel morphological antialiasing follows each edge at most {} pixels each way.", steps));
    }

    const int diagonal = State::getReachedSteps(options.diagonalSteps, reach);
    if (diagonal != options.diagonalSteps) {
        changes.push_back(std::format("Subpixel morphological antialiasing follows each run of stairs at most {} pixels each way.", diagonal));
    }

    return changes;
}

// The edges of the light, the weights of each edge and the blend of the light by its weights each take a pass of their own, the last into the output image of the view, and the added light of a view that keeps it blends by the same weights into the output of that light. A view of two eyes draws each pass for both eyes at once.
Antialiasing3D::Result Smaa3D::render(const Frame& frame) {
    State& current = *state;
    current.loadShader(frame.shaders);
    const int views = frame.getViews();
    const State::Images& images = current.prepareImages(frame.view, frame.width, frame.height, views);
    const Options& options = current.options;
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});

    const State::Block edging{.settings = {options.threshold, options.localContrast, frame.compresses ? 1.0F : 0.0F, 0.0F}};
    gpu::Device::Bindings light;
    light.textures[State::kLightSlot] = frame.light;
    light.samplers[State::kLightSlot] = nearest;
    const gpu::Device::Pipeline edges = ScreenPass3D::getPipeline(current.device, *current.shader, 0, State::kPrograms[0], {}, State::kFormat, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment edgesColor{.image = images.edges.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, edgesColor, frame.width, frame.height, edges, light, std::as_bytes(std::span(&edging, 1)), "haylen-smaa3d-edges-pass", views);

    const State::Block weighing{.settings = {static_cast<float>(State::getReachedSteps(options.searchSteps, frame.tile.reach)), options.cornerRounding, static_cast<float>(State::getReachedSteps(options.diagonalSteps, frame.tile.reach)), 0.0F}};
    gpu::Device::Bindings edgeBindings;
    edgeBindings.textures[State::kLightSlot] = images.edges.get();
    edgeBindings.samplers[State::kLightSlot] = nearest;
    const gpu::Device::Pipeline weights = ScreenPass3D::getPipeline(current.device, *current.shader, 1, State::kPrograms[1], {}, State::kFormat, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment weightsColor{.image = images.weights.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, weightsColor, frame.width, frame.height, weights, edgeBindings, std::as_bytes(std::span(&weighing, 1)), "haylen-smaa3d-weights-pass", views);

    gpu::Device::Bindings blending = light;
    blending.textures[State::kWeightsSlot] = images.weights.get();
    blending.samplers[State::kWeightsSlot] = nearest;
    const gpu::Device::Pipeline blend = ScreenPass3D::getPipeline(current.device, *current.shader, 2, State::kPrograms[2], {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, blend, blending, {}, "haylen-smaa3d-blend-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    blending.textures[State::kLightSlot] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, blend, blending, {}, "haylen-smaa3d-blend-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
