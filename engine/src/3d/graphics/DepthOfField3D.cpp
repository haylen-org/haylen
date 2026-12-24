#include "haylen/3d/graphics/DepthOfField3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "3d/graphics/CameraEffect3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the four images of half the size of a view that it keeps for each slot: the light with the blur of each pixel, which then holds the filled light behind the front, the gathered light behind the front, the gathered front with the share that it covers and the filled front, with a layer for each eye of a view of two eyes.
struct DepthOfField3D::State {
    struct Images {
        std::array<graphics::GpuObject<gpu::Device::Image>, 4> images{};
        int width = 0;
        int height = 0;
        int views = 0;
    };

    // The blocks of the programs, laid out under the std140 rules, whose rows `camera3d.glsl` describes. The block of the blur holds the numbers of each eye, of which the program of one view reads the first.
    struct BlurBlock {
        CameraEffect3D::Rows rows;
        std::array<float, 4> focus{};
        std::array<float, 4> transitions{};
        std::array<float, 4> lens{};
        std::array<float, 4> band{};
        std::array<float, 4> images{};
        std::array<ViewEffect3D::Reconstruction, gpu::Device::kMultiviewViews> reconstructions{};
    };

    struct GatherBlock {
        std::array<float, 4> settings{};
    };

    // The images of half the size keep light far above white and the signed blur, so they take half floats.
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba16Float;
    static constexpr std::size_t kBlurImage = 0;
    static constexpr std::size_t kGatheredBackImage = 1;
    static constexpr std::size_t kGatheredFrontImage = 2;
    static constexpr std::size_t kFilledFrontImage = 3;
    static constexpr float kMillimeters = 0.001F;

    State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

    [[nodiscard]] Images& prepareImages(std::size_t view, int width, int height, int views);
    [[nodiscard]] static BlurBlock makeBlurBlock(const Frame& frame, const Options& drawn, float most);
    [[nodiscard]] gpu::Device::Pipeline getLayersPipeline(graphics::Shader& program, std::uint64_t index, std::string_view name, int views);
    void blur(const Frame& frame, const Options& drawn, graphics::Shader& program, gpu::Device::Image source, gpu::Device::Image target);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Images> images;
};

void DepthOfField3D::Options::check() const {
    const bool distances = std::isfinite(focusDistance) && focusDistance > 0.0F && std::isfinite(nearTransition) && nearTransition > 0.0F && std::isfinite(farTransition) && farTransition > 0.0F;
    if (!distances) {
        throw std::invalid_argument("The focus distance and the transitions of a depth of field must be finite numbers of meters above 0.");
    }

    if (!(std::isfinite(focusRange) && focusRange >= 0.0F)) {
        throw std::invalid_argument("The focus range of a depth of field must be a finite number of meters of at least 0.");
    }

    if (!(std::isfinite(maxBlur) && maxBlur >= 0.0F && maxBlur <= 0.05F)) {
        throw std::invalid_argument("The most blur of a depth of field must be a share from 0 to 0.05 of the height of the image.");
    }

    if (blades != 0 && (blades < 3 || blades > 16)) {
        throw std::invalid_argument("The blades of a depth of field must be 0 for a round aperture or from 3 to 16.");
    }

    const bool band = std::isfinite(bandCenter) && bandCenter >= 0.0F && bandCenter <= 1.0F && std::isfinite(bandWidth) && bandWidth >= 0.0F && bandWidth <= 1.0F && std::isfinite(bandTransition) && bandTransition > 0.0F && bandTransition <= 1.0F;
    if (!band) {
        throw std::invalid_argument("The band center and width of a depth of field must be shares from 0 to 1 of the height of the image, and its transition a share above 0 and of at most 1.");
    }
}

// A slot keeps its images while the view keeps its size and its count of views.
DepthOfField3D::State::Images& DepthOfField3D::State::prepareImages(std::size_t view, int width, int height, int views) {
    if (view >= images.size()) {
        images.resize(view + 1);
    }

    Images& kept = images[view];
    if (kept.images[0].isValid() && kept.width == width && kept.height == height && kept.views == views) {
        return kept;
    }

    kept.width = width;
    kept.height = height;
    kept.views = views;
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    for (graphics::GpuObject<gpu::Device::Image>& image : kept.images) {
        image = device.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = kFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-dof3d"});
    }

    return kept;
}

// The physical mode measures the circle that a point blurs into on the sensor from the focal length and the width of the aperture, both in meters, and the height of the sensor.
DepthOfField3D::State::BlurBlock DepthOfField3D::State::makeBlurBlock(const Frame& frame, const Options& drawn, float most) {
    BlurBlock block{.rows = CameraEffect3D::getRows(frame)};
    for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
        block.reconstructions[eye] = frame.eyes[eye].reconstruction;
    }

    switch (drawn.mode) {
    case Mode::Distance:
        block.focus = {0.0F, drawn.focusDistance, drawn.focusRange, 0.0F};
        block.transitions = {drawn.nearTransition, drawn.farTransition, most, 0.0F};
        break;
    case Mode::Physical: {
        if (!frame.camera.physical) {
            throw std::invalid_argument("A depth of field of the mode \"physical\" draws only through a camera with \"physical\" settings.");
        }

        const Camera3D::Physical& physical = *frame.camera.physical;
        const float focalLength = physical.focalLength * kMillimeters;
        block.focus = {1.0F, std::max(drawn.focusDistance, focalLength * 1.001F), 0.0F, 0.0F};
        block.transitions = {0.0F, 0.0F, most, 0.0F};
        block.lens = {focalLength, focalLength / physical.aperture, physical.sensor.y * kMillimeters, 0.0F};
        break;
    }
    case Mode::TiltShift:
        block.focus = {2.0F, 0.0F, drawn.bandWidth, 0.0F};
        block.transitions = {drawn.bandTransition, 0.0F, most, 0.0F};
        block.band = {drawn.bandCenter, 0.0F, 0.0F, 0.0F};
        break;
    }

    return block;
}

// The pipeline of a program that writes what lies behind the front of a pixel and the front itself into two images, which the shader keeps under the index of the program and the count of views.
gpu::Device::Pipeline DepthOfField3D::State::getLayersPipeline(graphics::Shader& program, std::uint64_t index, std::string_view name, int views) {
    const std::uint64_t key = index | (static_cast<std::uint64_t>(views) << 24U);
    if (const gpu::Device::Pipeline found = program.findPipeline(key); found.isValid()) {
        return found;
    }

    constexpr std::array<gpu::Device::ColorTarget, 2> kColors{{{.format = kFormat}, {.format = kFormat}}};
    const graphics::Shader::Program& made = program.getProgram(device, ScreenPass3D::getVariant(program, name, {}, views), views);
    return program.keepPipeline(key, device.makePipeline({.program = made.program.get(), .colors = kColors, .label = name}));
}

// The blur of each pixel of the source measures its share of the blur from the depth of the view, gathers at half the size of the view what lies behind the front of each pixel and the front, joins both into even discs and lays them over the source into the target. A view of two eyes draws every pass for both eyes at once, and its blur reads the numbers of each eye from a block that holds both.
void DepthOfField3D::State::blur(const Frame& frame, const Options& drawn, graphics::Shader& program, gpu::Device::Image source, gpu::Device::Image target) {
    const int halfWidth = std::max(1, (frame.width + 1) / 2);
    const int halfHeight = std::max(1, (frame.height + 1) / 2);
    const int views = CameraEffect3D::getViews(frame);
    Images& kept = prepareImages(frame.view, halfWidth, halfHeight, views);
    const float most = CameraEffect3D::bound(drawn.maxBlur * static_cast<float>(frame.tile.height), frame.tile.reach) * 0.5F;
    const gpu::Device::Sampler linear = device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const gpu::Device::Sampler nearest = device.getSampler({.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});

    BlurBlock measure = makeBlurBlock(frame, drawn, most);
    const math::Vec2 move = CameraEffect3D::getJitter(frame);
    measure.images = {0.5F / static_cast<float>(halfWidth), 0.5F / static_cast<float>(halfHeight), move.x, move.y};
    const std::size_t unused = (gpu::Device::kMultiviewViews - frame.eyes.size()) * sizeof(ViewEffect3D::Reconstruction);
    const std::span<const std::byte> measured = std::as_bytes(std::span(&measure, 1)).first(sizeof(BlurBlock) - unused);
    gpu::Device::Bindings measuring;
    measuring.textures[0] = source;
    measuring.samplers[0] = nearest;
    measuring.textures[1] = frame.depth;
    measuring.samplers[1] = nearest;
    const gpu::Device::ColorAttachment blurred{.image = kept.images[kBlurImage].get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, blurred, halfWidth, halfHeight, ScreenPass3D::getPipeline(device, program, 1, "dof3d_coc", {}, kFormat, gpu::Device::ColorMask::All, views), measuring, measured, "haylen-dof3d-blur-pass", views);

    const GatherBlock gather{.settings = {1.0F / static_cast<float>(halfWidth), 1.0F / static_cast<float>(halfHeight), most, static_cast<float>(drawn.blades)}};
    const std::span<const std::byte> settings = std::as_bytes(std::span(&gather, 1));
    gpu::Device::Bindings gathering;
    gathering.textures[0] = kept.images[kBlurImage].get();
    gathering.samplers[0] = nearest;
    const std::array<gpu::Device::ColorAttachment, 2> gathered{{
        {.image = kept.images[kGatheredBackImage].get(), .load = gpu::Device::Load::DontCare},
        {.image = kept.images[kGatheredFrontImage].get(), .load = gpu::Device::Load::DontCare},
    }};
    ScreenPass3D::draw(device, frame.composer, gathered, halfWidth, halfHeight, getLayersPipeline(program, 2, "dof3d_gather", views), gathering, settings, "haylen-dof3d-gather-pass", views);

    // Nothing reads the blur once the gather took it, so its image takes the filled light behind the front.
    gpu::Device::Bindings filling;
    filling.textures[0] = kept.images[kGatheredBackImage].get();
    filling.samplers[0] = linear;
    filling.textures[1] = kept.images[kGatheredFrontImage].get();
    filling.samplers[1] = linear;
    const std::array<gpu::Device::ColorAttachment, 2> filled{{
        {.image = kept.images[kBlurImage].get(), .load = gpu::Device::Load::DontCare},
        {.image = kept.images[kFilledFrontImage].get(), .load = gpu::Device::Load::DontCare},
    }};
    ScreenPass3D::draw(device, frame.composer, filled, halfWidth, halfHeight, getLayersPipeline(program, 3, "dof3d_fill", views), filling, settings, "haylen-dof3d-fill-pass", views);

    gpu::Device::Bindings combining;
    combining.textures[0] = source;
    combining.samplers[0] = nearest;
    combining.textures[1] = frame.depth;
    combining.samplers[1] = nearest;
    combining.textures[2] = kept.images[kBlurImage].get();
    combining.samplers[2] = linear;
    combining.textures[3] = kept.images[kFilledFrontImage].get();
    combining.samplers[3] = linear;
    const gpu::Device::ColorAttachment output{.image = target, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(device, frame.composer, output, frame.width, frame.height, ScreenPass3D::getPipeline(device, program, 4, "dof3d_combine", {}, frame.format, gpu::Device::ColorMask::All, views), combining, measured, "haylen-dof3d-combine-pass", views);
}

DepthOfField3D::DepthOfField3D(graphics::Device& device) : DepthOfField3D(device, Options{}) {}

DepthOfField3D::DepthOfField3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

DepthOfField3D::~DepthOfField3D() = default;

const DepthOfField3D::Options& DepthOfField3D::getOptions() const noexcept {
    return state->options;
}

void DepthOfField3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support DepthOfField3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(State::kFormat);
    if (!(support.render && support.filter)) {
        return {.state = Support::State::Unsupported, .reason = "This device draws or filters no images of half floats, which hold the light and the blur of a depth of field, so views show their light sharp."};
    }

    return {};
}

PostEffect3D::Needs DepthOfField3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.depth = true};
}

PostEffect3D::Stage DepthOfField3D::getStage() const noexcept {
    return Stage::Lens;
}

void DepthOfField3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> DepthOfField3D::getTileChanges(int reach, const PostSettings3D& settings) const {
    if (reach <= 0 || pickOptions(settings, state->options).maxBlur == 0.0F) {
        return {};
    }

    return {std::format("The depth of field blurs a pixel over at most {} pixels.", reach)};
}

// The blur of the pixels of the view gathers at half its size, where the most blur counts half the pixels, and lies over the light of the view, and the added light of a view that keeps it blurs the same way into the output of that light.
DepthOfField3D::Result DepthOfField3D::render(const Frame& frame) {
    State& current = *state;
    graphics::Shader& shader = CameraEffect3D::loadShader(current.device, frame.shaders, current.shader);
    const Options& options = pickOptions(frame.settings, current.options);
    current.blur(frame, options, shader, frame.light, frame.output);
    if (!frame.additive.isValid()) {
        return {.light = frame.output, .settling = false};
    }

    current.blur(frame, options, shader, frame.additive, frame.additiveOutput);
    return {.light = frame.output, .additive = frame.additiveOutput, .settling = false};
}

} // namespace haylen::graphics3d
