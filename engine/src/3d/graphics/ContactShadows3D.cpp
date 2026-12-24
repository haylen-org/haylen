#include "haylen/3d/graphics/ContactShadows3D.hpp"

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
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/TilePlace3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The programs of the effect, its denoiser and the image of the shares of light that it keeps for each slot of a view.
struct ContactShadows3D::State {
    // The image of the shares of a view, an array of a layer for each eye of a view of two eyes, which keeps its size and count of views while the view does.
    struct Shares {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
        int views = 0;
    };

    // The block of both programs, laid out under the std140 rules, whose rows `contact3d.glsl` describes.
    struct Block {
        ViewEffect3D::Reconstruction reconstruction;
        std::array<float, 4> viewX{};
        std::array<float, 4> viewY{};
        std::array<float, 4> viewZ{};
        std::array<float, 4> settings{};
        std::array<float, 4> noise{};
        std::array<std::array<float, 4>, 3> lights{};
    };

    // The block of both programs for a view of two eyes, laid out under the std140 rules as the variants with `stereo` declare it: the rows of `Block` that each eye has of its own as arrays of two, one for each eye, the rows that both eyes share, and the lights of the first eye before those of the second.
    struct StereoBlock {
        std::array<std::array<float, 4>, 2> size{};
        std::array<std::array<float, 4>, 2> projection{};
        std::array<std::array<float, 4>, 2> offsets{};
        std::array<std::array<float, 4>, 2> depth{};
        std::array<std::array<float, 4>, 2> viewX{};
        std::array<std::array<float, 4>, 2> viewY{};
        std::array<std::array<float, 4>, 2> viewZ{};
        std::array<float, 4> settings{};
        std::array<float, 4> noise{};
        std::array<std::array<float, 4>, 6> lights{};
    };

    // The features of the programs of the effect in the order of their keys, where the program that marches takes none.
    static constexpr std::array<std::string_view, 2> kFeatures{"", "apply"};
    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kSharesSlot = 2;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] bool gathers() const noexcept;
    [[nodiscard]] const Shares& prepareShares(std::size_t view, int width, int height, int views);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(graphics::FrameComposer& composer, std::size_t program, gpu::Device::PixelFormat format, gpu::Device::ColorMask mask, int views);
    [[nodiscard]] static std::array<float, 4> placeLight(const ContactLight& light, const math::Mat4& turn);
    [[nodiscard]] static StereoBlock makeStereoBlock(const Block& block, std::span<const ViewEffect3D::Eye> eyes, std::span<const ContactLight> lights);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    std::optional<Denoiser3D> denoiser;
    Options options;
    std::vector<Shares> shares;
    // The names of the variants of the programs, for one view and for two, which the effect finds the first time a view of that count draws.
    std::array<std::array<std::string, kFeatures.size()>, 2> programs;
};

ContactShadows3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

void ContactShadows3D::Options::check() const {
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The length of contact shadows must be a number of meters above 0.");
    }

    if (!(std::isfinite(thickness) && thickness > 0.0F)) {
        throw std::invalid_argument("The thickness of contact shadows must be a number of meters above 0.");
    }

    Denoiser3D::Options{.history = history}.check();
}

void ContactShadows3D::State::loadShader(const Shaders3D& shaders) {
    if (shader) {
        return;
    }

    shader = shaders.get("contact3d");
    shader->prepare(device);
}

// The steps gather over the frames where the device draws into and filters images of half floats, which the history of the denoiser takes.
bool ContactShadows3D::State::gathers() const noexcept {
    const gpu::Device::FormatSupport& support = device.getGpu().getCapabilities().getFormat(kLightFormat);
    return support.render && support.filter;
}

// A view of two eyes keeps a layer of the image of shares for each eye.
const ContactShadows3D::State::Shares& ContactShadows3D::State::prepareShares(std::size_t view, int width, int height, int views) {
    if (view >= shares.size()) {
        shares.resize(view + 1);
    }

    Shares& slot = shares[view];
    if (slot.image.isValid() && slot.width == width && slot.height == height && slot.views == views) {
        return slot;
    }

    const gpu::Device::PixelFormat format = gathers() ? kLightFormat : kOcclusionFormat;
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    slot.image = device.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-contact3d"});
    slot.width = width;
    slot.height = height;
    slot.views = views;
    return slot;
}

gpu::Device::Pipeline ContactShadows3D::State::getPipeline(graphics::FrameComposer& composer, std::size_t program, gpu::Device::PixelFormat format, gpu::Device::ColorMask mask, int views) {
    std::string& name = programs[static_cast<std::size_t>(views - 1)][program];
    if (name.empty()) {
        const std::span<const std::string_view> features = std::span(kFeatures).subspan(program, program == 0 ? 0U : 1U);
        name = ScreenPass3D::getVariant(*shader, "contact3d", features, views);
    }

    return ScreenPass3D::getPipeline(composer, *shader, name, format, mask, views);
}

// The row of a light takes the direction its light travels, or its position with 1 in its last number, after the turn from the space of the camera it comes in into the space of the camera of an eye.
std::array<float, 4> ContactShadows3D::State::placeLight(const ContactLight& light, const math::Mat4& turn) {
    if (light.positional) {
        const math::Vec3 position = turn.apply(light.position);
        return {position.x, position.y, position.z, 1.0F};
    }

    const math::Vec3 direction = turn.applyVector(light.direction);
    return {direction.x, direction.y, direction.z, 0.0F};
}

// The rows that each eye has of its own take the numbers, the turn and the lights of its camera, where the lights, which come in the space of the camera of the first eye, go back into the world and then into the space of the camera of the eye, and the rows that the eyes share stay those of the block of one view.
ContactShadows3D::State::StereoBlock ContactShadows3D::State::makeStereoBlock(const Block& block, std::span<const ViewEffect3D::Eye> eyes, std::span<const ContactLight> lights) {
    StereoBlock stereo{.settings = block.settings, .noise = block.noise};
    const math::Mat4 world = eyes.front().viewMatrix.getAffineInverse();
    for (std::size_t eye = 0; eye < eyes.size(); ++eye) {
        const ViewEffect3D::Reconstruction& numbers = eyes[eye].reconstruction;
        const std::array<float, 16>& view = eyes[eye].viewMatrix.values;
        stereo.size[eye] = numbers.size;
        stereo.projection[eye] = numbers.projection;
        stereo.offsets[eye] = numbers.offsets;
        stereo.depth[eye] = numbers.depth;
        stereo.viewX[eye] = {view[0], view[4], view[8], 0.0F};
        stereo.viewY[eye] = {view[1], view[5], view[9], 0.0F};
        stereo.viewZ[eye] = {view[2], view[6], view[10], 0.0F};

        const math::Mat4 turn = eyes[eye].viewMatrix * world;
        for (const ContactLight& light : lights) {
            stereo.lights[eye * 3 + static_cast<std::size_t>(light.channel - 1)] = placeLight(light, turn);
        }
    }

    return stereo;
}

ContactShadows3D::ContactShadows3D(graphics::Device& device) : ContactShadows3D(device, Options{}) {}

ContactShadows3D::ContactShadows3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

ContactShadows3D::~ContactShadows3D() = default;

const ContactShadows3D::Options& ContactShadows3D::getOptions() const noexcept {
    return state->options;
}

void ContactShadows3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
    if (state->denoiser) {
        state->denoiser->setOptions({.history = value.history, .spatialPasses = 0});
    }
}

ViewEffect3D::Support ContactShadows3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kLightFormat);
    if (!(support.render && support.filter)) {
        return {.state = Support::State::Fallback, .reason = "This device draws into or filters no images of half floats, which contact shadows gather their steps in over the frames, so their steps keep their places."};
    }

    return {};
}

ViewEffect3D::Needs ContactShadows3D::getNeeds(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(kLightFormat);
    return {.motion = support.render && support.filter};
}

ViewEffect3D::Outputs ContactShadows3D::getOutputs(Tier3D, const gpu::Device::Capabilities&) const {
    return {.occlusion = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(gpu::Device::ColorMask::Green) | static_cast<std::uint8_t>(gpu::Device::ColorMask::Blue) | static_cast<std::uint8_t>(gpu::Device::ColorMask::Alpha))};
}

std::vector<std::string> ContactShadows3D::getTileChanges(int reach) const {
    return {std::format("Contact shadows march at most {} pixels from each pixel, so a ray whose length covers more pixels ends there.", reach)};
}

// The rays march at the size of the view into the image of shares, which the denoiser gathers over the frames, and a pass writes the shares into the green, blue and alpha channels of the occlusion image, keeping its red channel. A view without lights that ask for contact shadows writes full light there, and the rays of a view whose denoiser keeps its result march nowhere. A view of two eyes draws every pass as a pass of two views, each eye in its layer through its own numbers, turn and lights.
bool ContactShadows3D::render(const Surfaces& surfaces) {
    State& current = *state;
    current.loadShader(surfaces.shaders);
    const int views = static_cast<int>(surfaces.eyes.size());
    const State::Shares& image = current.prepareShares(surfaces.view, surfaces.width, surfaces.height, views);
    const bool gathers = current.gathers() && surfaces.motion.isValid();
    const ViewEffect3D::Eye& first = surfaces.eyes.front();
    const std::array<float, 16>& view = first.viewMatrix.values;
    const std::size_t count = std::min<std::size_t>(surfaces.contactLights.size(), 3);
    const std::span<const ContactLight> lights = surfaces.contactLights.first(count);
    const std::array<float, 3> tilePlace = TilePlace3D::locate(surfaces.tile, 1);
    State::Block block{
        .reconstruction = first.reconstruction,
        .viewX = {view[0], view[4], view[8], 0.0F},
        .viewY = {view[1], view[5], view[9], 0.0F},
        .viewZ = {view[2], view[6], view[10], 0.0F},
        .settings = {current.options.length, current.options.thickness, static_cast<float>(count), surfaces.farDepth},
        .noise = {gathers ? static_cast<float>(surfaces.frame % ViewEffect3D::kNoiseFrames) : 0.0F, tilePlace[0], tilePlace[1], tilePlace[2]},
    };

    for (const ContactLight& light : lights) {
        const math::Vec3 place = light.positional ? light.position : light.direction;
        block.lights[static_cast<std::size_t>(light.channel - 1)] = {place.x, place.y, place.z, light.positional ? 1.0F : 0.0F};
    }

    const State::StereoBlock stereo = views > 1 ? State::makeStereoBlock(block, surfaces.eyes, lights) : State::StereoBlock{};
    const std::span<const std::byte> settings = views > 1 ? std::as_bytes(std::span(&stereo, 1)) : std::as_bytes(std::span(&block, 1));

    const gpu::Device::PixelFormat format = current.gathers() ? kLightFormat : kOcclusionFormat;
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings march;
    march.textures[State::kDepthSlot] = surfaces.depth;
    march.samplers[State::kDepthSlot] = nearest;
    march.textures[State::kNormalsSlot] = surfaces.normals;
    march.samplers[State::kNormalsSlot] = nearest;
    if (gathers && !current.denoiser) {
        current.denoiser.emplace(current.device, kLightFormat, Denoiser3D::Options{.history = current.options.history, .spatialPasses = 0});
    }

    const gpu::Device::ColorAttachment marched{.image = image.image.get(), .load = gpu::Device::Load::DontCare};
    const gpu::Device::Pipeline marching = current.getPipeline(surfaces.composer, 0, format, gpu::Device::ColorMask::All, views);
    if (!gathers || !current.denoiser->keeps(surfaces)) {
        ScreenPass3D::draw(current.device, surfaces.composer, marched, surfaces.width, surfaces.height, marching, march, settings, "haylen-contact3d-pass", views);
    }

    gpu::Device::Image result = image.image.get();
    if (gathers) {
        result = current.denoiser->denoise(surfaces, result, surfaces.width, surfaces.height);
    }

    gpu::Device::Bindings apply;
    apply.textures[State::kSharesSlot] = result;
    apply.samplers[State::kSharesSlot] = nearest;
    const gpu::Device::ColorAttachment occlusion{.image = surfaces.occlusion, .load = gpu::Device::Load::Keep};
    const ViewEffect3D::Outputs outputs = getOutputs(surfaces.tier, current.device.getGpu().getCapabilities());
    const gpu::Device::Pipeline applying = current.getPipeline(surfaces.composer, 1, kOcclusionFormat, outputs.occlusion, views);
    ScreenPass3D::draw(current.device, surfaces.composer, occlusion, surfaces.width, surfaces.height, applying, apply, settings, "haylen-contact3d-apply-pass", views);
    return gathers && current.denoiser->isSettling(surfaces);
}

} // namespace haylen::graphics3d
