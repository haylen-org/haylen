#include "haylen/3d/graphics/Bloom3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the chain of images of the glow that it keeps for each slot of a view.
struct Bloom3D::State {
    struct Chain {
        std::array<graphics::GpuObject<gpu::Device::Image>, Options::kMaxLevels> images{};
        std::array<int, Options::kMaxLevels> widths{};
        std::array<int, Options::kMaxLevels> heights{};
        int count = 0;
        int width = 0;
        int height = 0;
        int levels = 0;
        int views = 0;
    };

    // The block of the programs, laid out under the std140 rules, whose rows `bloom3d.glsl` describes.
    struct Block {
        std::array<float, 4> settings{};
        std::array<float, 4> size{};
        std::array<float, 4> glow{};
    };

    // The feature of each program of the effect, in the order of the steps that draw them, none for the program that shrinks the chain.
    static constexpr std::array<std::string_view, 4> kFeatures{"first", "", "up", "combine"};
    static constexpr std::size_t kSourceSlot = 0;
    static constexpr std::size_t kGlowSlot = 1;
    static constexpr std::size_t kDirtSlot = 2;

    // The images of the glow keep light far above white, so they take half floats.
    static constexpr gpu::Device::PixelFormat kGlowFormat = gpu::Device::PixelFormat::Rgba16Float;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] Chain& prepareChain(std::size_t view, int width, int height, int levels, int views);
    [[nodiscard]] const std::string& getProgram(std::size_t step, int views);
    [[nodiscard]] static int getReachedLevels(const Options& settings, int reach) noexcept;
    [[nodiscard]] gpu::Device::Pipeline getSpreadPipeline(int views);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Chain> chains;

    // The names of the programs of each step for passes of one view and of two views, which the effect finds once.
    std::array<std::array<std::string, kFeatures.size()>, 2> programs;
};

Bloom3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

void Bloom3D::Options::check() const {
    const bool shares = std::isfinite(intensity) && intensity >= 0.0F && std::isfinite(threshold) && threshold >= 0.0F && std::isfinite(dirtIntensity) && dirtIntensity >= 0.0F;
    if (!shares) {
        throw std::invalid_argument("The intensity, the threshold and the dirt intensity of a bloom must be finite numbers of at least 0.");
    }

    if (!(std::isfinite(knee) && knee >= 0.0F && knee <= 1.0F)) {
        throw std::invalid_argument("The knee of a bloom must be a share from 0 to 1 of its threshold.");
    }

    if (!(std::isfinite(radius) && radius > 0.0F)) {
        throw std::invalid_argument("The radius of a bloom must be a finite number of pixels above 0.");
    }

    if (levels < 1 || levels > kMaxLevels) {
        throw std::invalid_argument(std::format("The levels of a bloom must be from 1 to {}.", kMaxLevels));
    }

    if (dirt.isValid() && dirt.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The dirt of a bloom must be a flat texture, not one of the kind \"{}\".", graphics::Texture::typeName(dirt.getType())));
    }

    if (dirt.isValid()) {
        dirt.getResource()->requireFilterable("The dirt of a bloom");
    }
}

void Bloom3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("bloom3d");
    shader->prepare(device);
}

// Each level of the chain spreads its glow by the two texels that its shrinking reads and the radius of its spread, in texels of its image, which lie 2, 4, 8 and more pixels of the view apart, so the glow of the first levels reaches (2 + radius) times 2, 6, 14 and more pixels. A reach of 0 bounds nothing, and the first level always stays.
int Bloom3D::State::getReachedLevels(const Options& settings, int reach) noexcept {
    if (reach <= 0) {
        return settings.levels;
    }

    int levels = 1;
    while (levels < settings.levels && (settings.radius + 2.0F) * static_cast<float>((2 << (levels + 1)) - 2) <= static_cast<float>(reach)) {
        ++levels;
    }

    return levels;
}

// Each image of the chain is half the size of the one before, from half the size of the view, and the chain ends early where an image would shrink under 2 pixels on a side. The images of a view of two eyes are arrays of a layer for each eye. A slot keeps its chain while the view keeps its size, its count of views and the levels.
Bloom3D::State::Chain& Bloom3D::State::prepareChain(std::size_t view, int width, int height, int levels, int views) {
    if (view >= chains.size()) {
        chains.resize(view + 1);
    }

    Chain& chain = chains[view];
    if (chain.count > 0 && chain.width == width && chain.height == height && chain.levels == levels && chain.views == views) {
        return chain;
    }

    chain = {};
    chain.width = width;
    chain.height = height;
    chain.levels = levels;
    chain.views = views;
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    int side = width;
    int other = height;
    for (int level = 0; level < levels; ++level) {
        side = std::max(1, side / 2);
        other = std::max(1, other / 2);
        if (level > 0 && std::min(side, other) < 2) {
            break;
        }

        const auto index = static_cast<std::size_t>(level);
        chain.widths[index] = side;
        chain.heights[index] = other;
        chain.images[index] = device.own(device.getGpu().makeImage({.type = type, .width = side, .height = other, .layers = views, .format = kGlowFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-bloom3d"}));
        ++chain.count;
    }

    return chain;
}

const std::string& Bloom3D::State::getProgram(std::size_t step, int views) {
    std::string& name = programs[views > 1 ? 1 : 0][step];
    if (name.empty()) {
        const std::string_view feature = kFeatures[step];
        const std::span<const std::string_view> features = feature.empty() ? std::span<const std::string_view>() : std::span(&kFeatures[step], 1);
        name = ScreenPass3D::getVariant(*shader, "bloom3d", features, views);
    }

    return name;
}

// The pass that spreads an image over the one before adds to what that image holds, for each count of views.
gpu::Device::Pipeline Bloom3D::State::getSpreadPipeline(int views) {
    const std::uint64_t key = (1ULL << 40U) | (static_cast<std::uint64_t>(views) << 41U);
    if (const gpu::Device::Pipeline found = shader->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = kGlowFormat};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    const graphics::Shader::Program& program = shader->getProgram(device, getProgram(2, views), views);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-bloom3d-up"}));
    return shader->keepPipeline(key, std::move(made));
}

Bloom3D::Bloom3D(graphics::Device& device) : Bloom3D(device, Options{}) {}

Bloom3D::Bloom3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

Bloom3D::~Bloom3D() = default;

const Bloom3D::Options& Bloom3D::getOptions() const noexcept {
    return state->options;
}

void Bloom3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support Bloom3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(State::kGlowFormat);
    if (!(support.render && support.blend && support.filter)) {
        return {.state = Support::State::Unsupported, .reason = "This device draws, blends or filters no images of half floats, which hold the glow of a bloom far above white, so views show their light without it."};
    }

    return {};
}

PostEffect3D::Needs Bloom3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.added = true};
}

PostEffect3D::Stage Bloom3D::getStage() const noexcept {
    return Stage::Lens;
}

void Bloom3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> Bloom3D::getTileChanges(int reach, const PostSettings3D& settings) const {
    const Options& options = pickOptions(settings, state->options);
    const int levels = State::getReachedLevels(options, reach);
    if (levels == options.levels) {
        return {};
    }

    return {std::format("Bloom spreads through its first {} levels of {}, whose glow stays within {} pixels.", levels, options.levels, reach)};
}

// The light shrinks down the chain, each image spreads back over the one before it from the smallest up, and the first image of the chain glows over the light of the view into its output, and over the added light of a view that keeps it into the output of that light. A view of two eyes draws both eyes in each pass of two views.
PostEffect3D::Result Bloom3D::render(const Frame& frame) {
    State& current = *state;
    current.loadShader(frame.shaders);
    const Options& options = pickOptions(frame.settings, current.options);
    const auto views = static_cast<int>(frame.eyes.size());
    State::Chain& chain = current.prepareChain(frame.view, frame.width, frame.height, State::getReachedLevels(options, frame.tile.reach), views);
    const gpu::Device::Sampler linear = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});

    State::Block block{.settings = {options.threshold, options.knee, frame.compresses ? 1.0F : 0.0F, options.radius}};
    gpu::Device::Image source = frame.light;
    int sourceWidth = frame.width;
    int sourceHeight = frame.height;
    for (int level = 0; level < chain.count; ++level) {
        const auto index = static_cast<std::size_t>(level);
        const int width = chain.widths[index];
        const int height = chain.heights[index];
        block.size = {1.0F / static_cast<float>(sourceWidth), 1.0F / static_cast<float>(sourceHeight), 1.0F / static_cast<float>(width), 1.0F / static_cast<float>(height)};
        gpu::Device::Bindings bindings;
        bindings.textures[State::kSourceSlot] = source;
        bindings.samplers[State::kSourceSlot] = linear;
        const std::size_t step = level == 0 ? 0 : 1;
        const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(current.device, *current.shader, step, current.getProgram(step, views), State::kGlowFormat, gpu::Device::ColorMask::All, views);
        const gpu::Device::ColorAttachment color{.image = chain.images[index].get(), .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(current.device, frame.composer, color, width, height, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-bloom3d-down-pass", views);
        source = chain.images[index].get();
        sourceWidth = width;
        sourceHeight = height;
    }

    const gpu::Device::Pipeline spreading = current.getSpreadPipeline(views);
    for (int level = chain.count - 2; level >= 0; --level) {
        const auto index = static_cast<std::size_t>(level);
        const auto smaller = static_cast<std::size_t>(level + 1);
        block.size = {1.0F / static_cast<float>(chain.widths[smaller]), 1.0F / static_cast<float>(chain.heights[smaller]), 1.0F / static_cast<float>(chain.widths[index]), 1.0F / static_cast<float>(chain.heights[index])};
        gpu::Device::Bindings bindings;
        bindings.textures[State::kSourceSlot] = chain.images[smaller].get();
        bindings.samplers[State::kSourceSlot] = linear;
        const gpu::Device::ColorAttachment color{.image = chain.images[index].get(), .load = gpu::Device::Load::Keep};
        ScreenPass3D::draw(current.device, frame.composer, color, chain.widths[index], chain.heights[index], spreading, bindings, std::as_bytes(std::span(&block, 1)), "haylen-bloom3d-up-pass", views);
    }

    const graphics::Texture& dirt = options.dirt.isValid() ? options.dirt : current.device.getWhiteTexture();
    current.device.requestLevels(dirt);
    block.size = {1.0F / static_cast<float>(frame.width), 1.0F / static_cast<float>(frame.height), 1.0F / static_cast<float>(frame.width), 1.0F / static_cast<float>(frame.height)};
    block.glow = {options.intensity, options.dirt.isValid() ? options.dirtIntensity : 0.0F, 0.0F, 0.0F};
    gpu::Device::Bindings bindings;
    bindings.textures[State::kSourceSlot] = frame.light;
    bindings.samplers[State::kSourceSlot] = linear;
    bindings.textures[State::kGlowSlot] = chain.images[0].get();
    bindings.samplers[State::kGlowSlot] = linear;
    bindings.textures[State::kDirtSlot] = dirt.getResource()->getImage();
    bindings.samplers[State::kDirtSlot] = current.device.getSampler(dirt.getOptions());
    const gpu::Device::Pipeline combining = ScreenPass3D::getPipeline(current.device, *current.shader, 3, current.getProgram(3, views), frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, combining, bindings, std::as_bytes(std::span(&block, 1)), "haylen-bloom3d-combine-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    bindings.textures[State::kSourceSlot] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, combining, bindings, std::as_bytes(std::span(&block, 1)), "haylen-bloom3d-combine-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
