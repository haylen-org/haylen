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
    struct Shares {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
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

    static constexpr std::array<std::string_view, 2> kPrograms{"contact3d", "contact3d_apply"};
    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kNormalsSlot = 1;
    static constexpr std::size_t kSharesSlot = 2;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader(const Shaders3D& shaders);
    [[nodiscard]] bool gathers() const noexcept;
    [[nodiscard]] const Shares& prepareShares(std::size_t view, int width, int height);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    std::optional<Denoiser3D> denoiser;
    Options options;
    std::vector<Shares> shares;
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

const ContactShadows3D::State::Shares& ContactShadows3D::State::prepareShares(std::size_t view, int width, int height) {
    if (view >= shares.size()) {
        shares.resize(view + 1);
    }

    Shares& slot = shares[view];
    if (slot.image.isValid() && slot.width == width && slot.height == height) {
        return slot;
    }

    const gpu::Device::PixelFormat format = gathers() ? kLightFormat : kOcclusionFormat;
    slot.image = device.own(device.getGpu().makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-contact3d"}));
    slot.width = width;
    slot.height = height;
    return slot;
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

// The rays march at the size of the view into the image of shares, which the denoiser gathers over the frames, and a pass writes the shares into the green, blue and alpha channels of the occlusion image, keeping its red channel. A view without lights that ask for contact shadows writes full light there, and the rays of a view whose denoiser keeps its result march nowhere.
bool ContactShadows3D::render(const Surfaces& surfaces) {
    State& current = *state;
    current.loadShader(surfaces.shaders);
    const State::Shares& image = current.prepareShares(surfaces.view, surfaces.width, surfaces.height);
    const bool gathers = current.gathers() && surfaces.motion.isValid();
    const std::array<float, 16>& view = surfaces.viewMatrix.values;
    const std::size_t count = std::min<std::size_t>(surfaces.contactLights.size(), 3);
    const std::array<float, 3> tilePlace = TilePlace3D::locate(surfaces.tile, 1);
    State::Block block{
        .reconstruction = surfaces.reconstruction,
        .viewX = {view[0], view[4], view[8], 0.0F},
        .viewY = {view[1], view[5], view[9], 0.0F},
        .viewZ = {view[2], view[6], view[10], 0.0F},
        .settings = {current.options.length, current.options.thickness, static_cast<float>(count), surfaces.farDepth},
        .noise = {gathers ? static_cast<float>(surfaces.frame % ViewEffect3D::kNoiseFrames) : 0.0F, tilePlace[0], tilePlace[1], tilePlace[2]},
    };

    for (std::size_t index = 0; index < count; ++index) {
        const ContactLight& light = surfaces.contactLights[index];
        const math::Vec3 place = light.positional ? light.position : light.direction;
        block.lights[static_cast<std::size_t>(light.channel - 1)] = {place.x, place.y, place.z, light.positional ? 1.0F : 0.0F};
    }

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
    const gpu::Device::Pipeline marching = ScreenPass3D::getPipeline(current.device, *current.shader, 0, State::kPrograms[0], format, gpu::Device::ColorMask::All);
    if (!gathers || !current.denoiser->keeps(surfaces)) {
        ScreenPass3D::draw(current.device, surfaces.composer, marched, surfaces.width, surfaces.height, marching, march, std::as_bytes(std::span(&block, 1)), "haylen-contact3d-pass");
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
    const gpu::Device::Pipeline applying = ScreenPass3D::getPipeline(current.device, *current.shader, 1, State::kPrograms[1], kOcclusionFormat, outputs.occlusion);
    ScreenPass3D::draw(current.device, surfaces.composer, occlusion, surfaces.width, surfaces.height, applying, apply, std::as_bytes(std::span(&block, 1)), "haylen-contact3d-apply-pass");
    return gathers && current.denoiser->isSettling(surfaces);
}

} // namespace haylen::graphics3d
