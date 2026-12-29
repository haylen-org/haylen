#include "haylen/3d/graphics/MotionBlur3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/CameraEffect3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the images of the tiles that it keeps for each slot of a view: the longest move of the pixels of each tile in each row of the motion image, that of each tile and that of the tiles around each one, with a layer for each eye of a view of two eyes.
struct MotionBlur3D::State {
    struct Tiles {
        std::array<graphics::GpuObject<gpu::Device::Image>, 3> images{};
        int columns = 0;
        int height = 0;
        int side = 0;
        int views = 0;
    };

    // The blocks of the programs, laid out under the std140 rules, whose rows `camera3d.glsl` describes. The block of the blur holds the numbers of each eye, of which the program of one view reads the first.
    struct TilesBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> motion{};
    };

    struct SpreadBlock {
        std::array<float, 4> settings{};
    };

    struct Block {
        CameraEffect3D::Rows rows;
        std::array<float, 4> settings{};
        std::array<float, 4> motion{};
        std::array<float, 4> tiles{};
        std::array<ViewEffect3D::Reconstruction, gpu::Device::kMultiviewViews> reconstructions{};
    };

    // The tiles keep moves of a fraction of a pixel, so they take the half floats of the motion image.
    static constexpr gpu::Device::PixelFormat kTilesFormat = ViewEffect3D::kMotionFormat;
    static constexpr std::size_t kAcrossImage = 0;
    static constexpr std::size_t kDownImage = 1;
    static constexpr std::size_t kSpreadImage = 2;

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    [[nodiscard]] Tiles& prepareTiles(std::size_t view, int width, int height, int side, int views);
    [[nodiscard]] gpu::Device::Image measureTiles(const Frame& frame, graphics::Shader& program, float intensity, float bounded, int side);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Tiles> tiles;
};

void MotionBlur3D::Options::check() const {
    if (!(std::isfinite(intensity) && intensity >= 0.0F && intensity <= 1.0F)) {
        throw std::invalid_argument("The intensity of a motion blur must be a share from 0 to 1 of the motion of a frame.");
    }

    if (!(std::isfinite(maxLength) && maxLength >= 0.0F && maxLength <= 0.25F)) {
        throw std::invalid_argument("The most length of a motion blur must be a share from 0 to 0.25 of the height of the image.");
    }

    if (samples < 4 || samples > 32) {
        throw std::invalid_argument("The samples of a motion blur must be from 4 to 32.");
    }
}

// A slot keeps its images while the motion image, the side of its tiles and its count of views stay.
MotionBlur3D::State::Tiles& MotionBlur3D::State::prepareTiles(std::size_t view, int width, int height, int side, int views) {
    if (view >= tiles.size()) {
        tiles.resize(view + 1);
    }

    Tiles& kept = tiles[view];
    const int columns = (width + side - 1) / side;
    if (kept.images[0].isValid() && kept.columns == columns && kept.height == height && kept.side == side && kept.views == views) {
        return kept;
    }

    kept.columns = columns;
    kept.height = height;
    kept.side = side;
    kept.views = views;
    const int rows = (height + side - 1) / side;
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (std::size_t index = 0; index < kept.images.size(); ++index) {
        kept.images[index] = device.makeImage({.type = type, .width = columns, .height = index == kAcrossImage ? height : rows, .layers = views, .format = kTilesFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-motion3d-tiles"});
    }

    return kept;
}

// The tiles take the motion image in two passes, first across and then down, so they read each of its pixels once whatever their side, and a third pass gives each tile what moves in the tiles around it.
gpu::Device::Image MotionBlur3D::State::measureTiles(const Frame& frame, graphics::Shader& program, float intensity, float bounded, int side) {
    const std::array<float, 4>& size = frame.eyes.front().reconstruction.size;
    const int width = static_cast<int>(size[0]);
    const int height = static_cast<int>(size[1]);
    const int views = CameraEffect3D::getViews(frame);
    const Tiles& kept = prepareTiles(frame.view, width, height, side, views);
    const int rows = (height + side - 1) / side;
    const auto lastColumn = static_cast<float>(kept.columns - 1);
    const std::array<TilesBlock, 2> blocks{{
        {.settings = {intensity, bounded, static_cast<float>(side), 0.0F}, .motion = {static_cast<float>(frame.width) / size[0], static_cast<float>(frame.height) / size[1], size[0] - 1.0F, size[1] - 1.0F}},
        {.settings = {intensity, bounded, static_cast<float>(side), 1.0F}, .motion = {1.0F, 1.0F, lastColumn, size[1] - 1.0F}},
    }};

    const gpu::Device::Pipeline measuring = ScreenPass3D::getPipeline(frame.composer, program, "motion3d_tiles", {}, kTilesFormat, gpu::Device::ColorMask::All, views);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.motion;
    bindings.samplers[0] = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const gpu::Device::ColorAttachment across{.image = kept.images[kAcrossImage].get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, across, kept.columns, height, measuring, bindings, std::as_bytes(std::span(&blocks[0], 1)), "haylen-motion3d-across-pass", views);

    bindings.textures[0] = kept.images[kAcrossImage].get();
    const gpu::Device::ColorAttachment down{.image = kept.images[kDownImage].get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, down, kept.columns, rows, measuring, bindings, std::as_bytes(std::span(&blocks[1], 1)), "haylen-motion3d-down-pass", views);

    const SpreadBlock spread{.settings = {lastColumn, static_cast<float>(rows - 1), 0.0F, 0.0F}};
    bindings.textures[0] = kept.images[kDownImage].get();
    const gpu::Device::ColorAttachment around{.image = kept.images[kSpreadImage].get(), .load = gpu::Device::Load::DontCare};
    const gpu::Device::Pipeline spreading = ScreenPass3D::getPipeline(frame.composer, program, "motion3d_spread", {}, kTilesFormat, gpu::Device::ColorMask::All, views);
    ScreenPass3D::draw(device, frame.composer, around, kept.columns, rows, spreading, bindings, std::as_bytes(std::span(&spread, 1)), "haylen-motion3d-spread-pass", views);
    return kept.images[kSpreadImage].get();
}

MotionBlur3D::MotionBlur3D(graphics::Device& device) : MotionBlur3D(device, Options{}) {}

MotionBlur3D::MotionBlur3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

MotionBlur3D::~MotionBlur3D() = default;

const MotionBlur3D::Options& MotionBlur3D::getOptions() const noexcept {
    return state->options;
}

void MotionBlur3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support MotionBlur3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    if (!capabilities.getFormat(ViewEffect3D::kMotionFormat).render) {
        return {.state = Support::State::Unsupported, .reason = "This device draws into no images of half floats, which hold the motion that a motion blur follows, so views show what moves sharp."};
    }

    return {};
}

PostEffect3D::Needs MotionBlur3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.depth = true, .motion = true};
}

PostEffect3D::Stage MotionBlur3D::getStage() const noexcept {
    return Stage::Lens;
}

void MotionBlur3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool MotionBlur3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, state->options);
    return chosen.intensity > 0.0F && chosen.maxLength > 0.0F;
}

std::vector<std::string> MotionBlur3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The motion blur spreads a pixel over at most {} pixels.", reach * 2)};
}

// A pixel reads the light on both sides of it along half a motion each, so the bound of a tile of a capture holds for each half, and what moves by the most reaches no further than the tiles around its own. A view of two eyes blurs both eyes at once, each along its own motion.
MotionBlur3D::Result MotionBlur3D::render(const Frame& frame) {
    State& current = *state;
    const Options& options = pickOptions(frame.settings, current.options);
    if (frame.reducedMotion || options.intensity == 0.0F || options.maxLength == 0.0F) {
        return {.light = frame.light, .additive = frame.additive, .settling = false};
    }

    graphics::Shader& shader = CameraEffect3D::loadShader(current.device, frame.shaders, current.shader);
    const float longest = options.maxLength * static_cast<float>(frame.tile.height);
    const float bounded = frame.tile.reach > 0 ? std::min(longest, static_cast<float>(frame.tile.reach) * 2.0F) : longest;
    const std::array<float, 4>& size = frame.eyes.front().reconstruction.size;
    const float across = size[0] / static_cast<float>(frame.width);
    const float down = size[1] / static_cast<float>(frame.height);
    const int side = static_cast<int>(std::ceil(bounded * 0.5F * std::max(across, down))) + 1;
    const gpu::Device::Image tiles = current.measureTiles(frame, shader, options.intensity, bounded, side);

    State::Block block{.rows = CameraEffect3D::getRows(frame), .settings = {options.intensity, bounded, static_cast<float>(options.samples), frame.farDepth}, .motion = {across, down, 1.0F / across, 1.0F / down}, .tiles = {static_cast<float>(side), 0.0F, 0.0F, 0.0F}};
    for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
        block.reconstructions[eye] = frame.eyes[eye].reconstruction;
    }

    const std::size_t unused = (gpu::Device::kMultiviewViews - frame.eyes.size()) * sizeof(ViewEffect3D::Reconstruction);
    const std::span<const std::byte> settings = std::as_bytes(std::span(&block, 1)).first(sizeof(State::Block) - unused);
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    gpu::Device::Bindings bindings;
    bindings.textures[0] = frame.light;
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    bindings.textures[1] = frame.motion;
    bindings.samplers[1] = nearest;
    bindings.textures[2] = tiles;
    bindings.samplers[2] = nearest;
    bindings.textures[3] = frame.depth;
    bindings.samplers[3] = nearest;
    const int views = CameraEffect3D::getViews(frame);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(frame.composer, shader, "motion3d", {}, frame.format, gpu::Device::ColorMask::All, views);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, pipeline, bindings, settings, "haylen-motion3d-pass", views);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    bindings.textures[0] = frame.additive;
    const gpu::Device::ColorAttachment added{.image = frame.additiveOutput, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, added, frame.width, frame.height, pipeline, bindings, settings, "haylen-motion3d-added-pass", views);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
