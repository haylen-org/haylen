#include "haylen/3d/graphics/LensFlares3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/ScreenPass3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect.hpp"

namespace haylen::graphics3d {

// The programs of the effect and the image of the flares that it keeps for each slot of a view.
struct LensFlares3D::State {
    struct Flares {
        graphics::GpuObject<gpu::Device::Image> image;
        int width = 0;
        int height = 0;
    };

    // The block of the vertex stage of `flare3d`, laid out under the std140 rules, whose rows `flare3d.glsl` describes.
    struct ElementBlock {
        std::array<float, 4> light{};
        std::array<float, 4> lightColor{};
        std::array<float, 4> element{};
        std::array<float, 4> occlusion{};
        ViewEffect3D::Reconstruction reconstruction;
    };

    // The block of `flare3d_combine`.
    struct CombineBlock {
        std::array<float, 4> settings{};
    };

    static constexpr std::size_t kImageSlot = 0;
    static constexpr std::size_t kDepthSlot = 1;
    static constexpr std::size_t kLightSlot = 0;
    static constexpr std::size_t kFlaresSlot = 1;
    static constexpr int kElementBlock = 1;
    static constexpr int kVerticesOfAnElement = 6;

    // The flares add light far above white, so their image takes half floats.
    static constexpr gpu::Device::PixelFormat kFlareFormat = gpu::Device::PixelFormat::Rgba16Float;

    State(graphics::Device& graphics, const Options& settings);

    void loadShader();
    [[nodiscard]] Flares& prepareFlares(std::size_t view, int width, int height);
    [[nodiscard]] gpu::Device::Pipeline getElementPipeline();
    [[nodiscard]] static bool isFlaring(const RenderWorld3D::LightOptions& light) noexcept;
    [[nodiscard]] static float findLightAtCamera(const RenderWorld3D::LightOptions& light, math::Vec3 camera);

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
    Options options;
    std::vector<Flares> slots;
};

LensFlares3D::State::State(graphics::Device& graphics, const Options& settings) : device(graphics), options(settings) {}

std::vector<LensFlares3D::Element> LensFlares3D::Options::defaultElements() {
    return {
        {.distance = 0.0F, .size = 0.12F, .color = {1.0F, 0.92F, 0.8F, 1.0F}}, {.distance = 0.4F, .size = 0.03F, .color = {0.35F, 0.5F, 0.9F, 1.0F}}, {.distance = 0.7F, .size = 0.07F, .color = {0.4F, 0.75F, 0.45F, 1.0F}}, {.distance = 1.2F, .size = 0.04F, .color = {0.9F, 0.55F, 0.35F, 1.0F}}, {.distance = 1.5F, .size = 0.11F, .color = {0.35F, 0.45F, 0.8F, 1.0F}}, {.distance = 1.9F, .size = 0.05F, .color = {0.85F, 0.7F, 0.45F, 1.0F}},
    };
}

void LensFlares3D::Options::check() const {
    if (!(std::isfinite(intensity) && intensity >= 0.0F && std::isfinite(occlusionRadius) && occlusionRadius >= 0.0F)) {
        throw std::invalid_argument("The intensity and the occlusion radius of lens flares must be finite numbers of at least 0.");
    }

    if (elements.empty() || elements.size() > kMaxElements) {
        throw std::invalid_argument(std::format("Lens flares take from 1 to {} elements.", kMaxElements));
    }

    for (const Element& element : elements) {
        if (!(std::isfinite(element.distance) && std::isfinite(element.size) && element.size > 0.0F)) {
            throw std::invalid_argument("Each element of lens flares must have a finite distance and a finite size above 0.");
        }

        if (element.image.isValid() && element.image.getType() != gpu::Device::TextureType::Flat) {
            throw std::invalid_argument(std::format("The image of an element of lens flares must be a flat texture, not one of the kind \"{}\".", graphics::Texture::typeName(element.image.getType())));
        }
    }
}

void LensFlares3D::State::loadShader() {
    if (shader) {
        return;
    }

    shader = graphics::Shader::parse(core::EmbeddedFiles::getFlare3DShader());
    shader->prepare(device);
}

LensFlares3D::State::Flares& LensFlares3D::State::prepareFlares(std::size_t view, int width, int height) {
    if (view >= slots.size()) {
        slots.resize(view + 1);
    }

    Flares& flares = slots[view];
    if (flares.image.isValid() && flares.width == width && flares.height == height) {
        return flares;
    }

    flares.image = device.own(device.getGpu().makeImage({.width = width, .height = height, .format = kFlareFormat, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-flare3d"}));
    flares.width = width;
    flares.height = height;
    return flares;
}

// The elements add their light to the image of the flares.
gpu::Device::Pipeline LensFlares3D::State::getElementPipeline() {
    constexpr std::uint64_t kKey = 1ULL << 40U;
    if (const gpu::Device::Pipeline found = shader->findPipeline(kKey); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = kFlareFormat};
    color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    const graphics::Shader::Program& program = shader->getProgram(device, "flare3d");
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-flare3d"}));
    return shader->keepPipeline(kKey, std::move(made));
}

// A visible directional, spot or point light that asks for a flare shows one.
bool LensFlares3D::State::isFlaring(const RenderWorld3D::LightOptions& light) noexcept {
    const bool placed = light.type == RenderWorld3D::LightType::Directional || light.type == RenderWorld3D::LightType::Point || light.type == RenderWorld3D::LightType::Spot;
    return light.lensFlare && light.visible && placed;
}

// The light that reaches the camera from a light: the illuminance of a directional light, and the luminous intensity of a point or spot light over the square of its distance, which fades to 0 at its range, inside the cone of a spot light.
float LensFlares3D::State::findLightAtCamera(const RenderWorld3D::LightOptions& light, math::Vec3 camera) {
    if (light.type == RenderWorld3D::LightType::Directional) {
        return light.intensity;
    }

    const math::Vec3 toward = camera - light.position;
    const float distance = toward.getLength();
    const float window = light.range > 0.0F ? std::pow(std::clamp(1.0F - std::pow(distance / light.range, 4.0F), 0.0F, 1.0F), 2.0F) : 1.0F;
    float reaching = light.intensity * window / std::max(distance * distance, 1e-4F);
    if (light.type == RenderWorld3D::LightType::Spot) {
        const float cosine = math::Vec3::dot(light.direction.getNormalized(), toward / std::max(distance, 1e-6F));
        const float outer = std::cos(light.outerConeAngle);
        const float inner = std::cos(light.innerConeAngle);
        const float cone = std::clamp((cosine - outer) / std::max(inner - outer, 1e-4F), 0.0F, 1.0F);
        reaching *= cone * cone;
    }

    return reaching;
}

LensFlares3D::LensFlares3D(graphics::Device& device) : LensFlares3D(device, Options{}) {}

LensFlares3D::LensFlares3D(graphics::Device& device, const Options& options) {
    options.check();
    state = std::make_unique<State>(device, options);
}

LensFlares3D::~LensFlares3D() = default;

const LensFlares3D::Options& LensFlares3D::getOptions() const noexcept {
    return state->options;
}

void LensFlares3D::setOptions(const Options& value) {
    value.check();
    state->options = value;
}

PostEffect3D::Support LensFlares3D::getSupport(Tier3D, const gpu::Device::Capabilities& capabilities) const {
    const gpu::Device::FormatSupport& support = capabilities.getFormat(State::kFlareFormat);
    if (!(support.render && support.blend)) {
        return {.state = Support::State::Unsupported, .reason = "This device draws or blends no images of half floats, which hold the flares of a lens far above white, so views show their light without them."};
    }

    return {};
}

PostEffect3D::Needs LensFlares3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return {.depth = true};
}

// Each element of the flare of each light that asks for one adds its light to the image of the flares, and the image joins the light of the view in its output. A view without such a light keeps its light as it is.
PostEffect3D::Result LensFlares3D::render(const Frame& frame) {
    State& current = *state;
    if (std::ranges::none_of(frame.lights, &State::isFlaring)) {
        return {.light = frame.light};
    }

    current.loadShader();
    const State::Flares& flares = current.prepareFlares(frame.view, frame.width, frame.height);
    gpu::Device& gpu = current.device.getGpu();
    const gpu::Device::ColorAttachment cleared{.image = flares.image.get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    frame.composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-flare3d-pass"});
    const math::Rect pixels{0.0F, 0.0F, static_cast<float>(frame.width), static_cast<float>(frame.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(current.getElementPipeline());

    const Options& options = current.options;
    const math::Mat4 viewProjection = frame.projection * frame.viewMatrix;
    const math::Vec3 camera = frame.viewMatrix.getAffineInverse().getTranslation();
    const gpu::Device::Sampler nearest = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    const float aspect = static_cast<float>(frame.width) / static_cast<float>(frame.height);
    for (const RenderWorld3D::LightOptions& light : frame.lights) {
        if (!State::isFlaring(light)) {
            continue;
        }

        // A light at infinity lies along the opposite of its direction, and a light with a place at its place.
        const bool directional = light.type == RenderWorld3D::LightType::Directional;
        const math::Vec4 clip = viewProjection * (directional ? math::Vec4::fromVec3(-light.direction, 0.0F) : math::Vec4::fromVec3(light.position, 1.0F));
        if (clip.w <= 1e-6F) {
            continue;
        }

        const float along = directional ? 0.0F : -(frame.viewMatrix * math::Vec4::fromVec3(light.position, 1.0F)).z;
        const math::Color color = light.color.getLinear();
        const float strength = State::findLightAtCamera(light, camera) * frame.exposure * options.intensity;
        for (const Element& element : options.elements) {
            const math::Color tint = element.color.getLinear();
            const graphics::Texture& image = element.image.isValid() ? element.image : current.device.getWhiteTexture();
            const State::ElementBlock block{
                .light = {clip.x / clip.w, clip.y / clip.w, along, 1.0F},
                .lightColor = {color.r * tint.r * strength, color.g * tint.g * strength, color.b * tint.b * strength, 0.0F},
                .element = {element.distance, element.size, aspect, element.image.isValid() ? 1.0F : 0.0F},
                .occlusion = {options.occlusionRadius, frame.farDepth, directional ? 0.0F : 1.0F, 0.0F},
                .reconstruction = frame.reconstruction,
            };
            gpu::Device::Bindings bindings;
            bindings.textures[State::kImageSlot] = image.getResource()->getImage();
            bindings.samplers[State::kImageSlot] = current.device.getSampler(image.getOptions());
            bindings.textures[State::kDepthSlot] = frame.depth;
            bindings.samplers[State::kDepthSlot] = nearest;
            gpu.applyBindings(bindings);
            gpu.applyUniforms(State::kElementBlock, std::as_bytes(std::span(&block, 1)));
            gpu.draw(0, State::kVerticesOfAnElement, 1);
        }
    }

    frame.composer.endPass();

    const State::CombineBlock settings{.settings = {frame.compresses ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F}};
    gpu::Device::Bindings combine;
    combine.textures[State::kLightSlot] = frame.light;
    combine.samplers[State::kLightSlot] = nearest;
    combine.textures[State::kFlaresSlot] = flares.image.get();
    combine.samplers[State::kFlaresSlot] = nearest;
    const gpu::Device::Pipeline combining = ScreenPass3D::getPipeline(current.device, *current.shader, 1, "flare3d_combine", frame.format, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment output{.image = frame.output, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(current.device, frame.composer, output, frame.width, frame.height, combining, combine, std::as_bytes(std::span(&settings, 1)), "haylen-flare3d-combine-pass");
    return {.light = frame.output};
}

} // namespace haylen::graphics3d
