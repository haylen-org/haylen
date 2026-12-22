#include "3d/graphics/ScreenShadows3D.hpp"

#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

std::optional<gpu::Device::PixelFormat> ScreenShadows3D::findFormat(const gpu::Device::Capabilities& capabilities) noexcept {
    for (const gpu::Device::PixelFormat candidate : {gpu::Device::PixelFormat::Depth32FloatStencil8, gpu::Device::PixelFormat::Depth24Stencil8}) {
        if (capabilities.getFormat(candidate).render) {
            return candidate;
        }
    }

    return std::nullopt;
}

// The plane takes every point `p` to where the line from the light through `p` meets it: the product of the plane and the light on the diagonal less the light times the plane, so a point on the plane stays where it is.
math::Mat4 ScreenShadows3D::getFlattening(const math::Plane3D& plane, math::Vec4 light) noexcept {
    const math::Vec4 coefficients = plane.getCoefficients();
    const std::array<float, 4> planeValues{coefficients.x, coefficients.y, coefficients.z, coefficients.w};
    const std::array<float, 4> lightValues{light.x, light.y, light.z, light.w};
    const float product = (coefficients.x * light.x) + (coefficients.y * light.y) + (coefficients.z * light.z) + (coefficients.w * light.w);
    math::Mat4 flattening;
    for (std::size_t column = 0; column < 4; ++column) {
        for (std::size_t row = 0; row < 4; ++row) {
            const float diagonal = row == column ? product : 0.0F;
            flattening.values[(column * 4) + row] = diagonal - (lightValues[row] * planeValues[column]);
        }
    }

    return flattening;
}

void ScreenShadows3D::prepare(graphics::Device& device, int viewWidth, int viewHeight, gpu::Device::PixelFormat stencilFormat) {
    if (image.isValid() && width == viewWidth && height == viewHeight && format == stencilFormat) {
        return;
    }

    width = viewWidth;
    height = viewHeight;
    format = stencilFormat;
    image = device.own(device.getGpu().makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-screenshadows3d-stencil"}));
}

void ScreenShadows3D::release() noexcept {
    image = {};
    width = 0;
    height = 0;
}

void ScreenShadows3D::fill(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target, gpu::Device::ColorMask channels) const {
    const std::uint64_t key = getKey(Kind::Fill, static_cast<std::uint64_t>(channels));
    gpu::Device::Pipeline pipeline = shader.findPipeline(key);
    if (!pipeline.isValid()) {
        const gpu::Device::ColorTarget color{.format = ViewEffect3D::kOcclusionFormat, .writeMask = channels};
        const graphics::Shader::Program& program = shader.getProgram(device, "screenshadows3d");
        pipeline = shader.keepPipeline(key, device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .label = "haylen-screenshadows3d-fill"})));
    }

    const gpu::Device::ColorAttachment color{.image = target.occlusion, .load = gpu::Device::Load::Keep};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-screenshadows3d-fill-pass"});
    const MarkBlock block{.reconstruction = target.reconstruction, .settings = {1.0F, 0.0F, target.farDepth, 0.0F}};
    drawScreen(device, pipeline, target, &block);
    composer.endPass();
}

void ScreenShadows3D::copyDepth(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target) const {
    const gpu::Device::Pipeline pipeline = getDepthPipeline(device, shader);
    const gpu::Device::DepthStencilAttachment depth{.image = image.get(), .depthLoad = gpu::Device::Load::DontCare, .depthStore = gpu::Device::Store::Store, .stencilLoad = gpu::Device::Load::DontCare, .stencilStore = gpu::Device::Store::Discard};
    composer.beginPass({.depthStencil = depth, .label = "haylen-screenshadows3d-depth-pass"});
    drawScreen(device, pipeline, target, nullptr);
    composer.endPass();
}

gpu::Device::DepthStencilAttachment ScreenShadows3D::getMarkAttachment() const noexcept {
    return {.image = image.get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store, .stencilLoad = gpu::Device::Load::Clear, .stencilStore = gpu::Device::Store::Store, .clearStencil = 0};
}

gpu::Device::Pipeline ScreenShadows3D::getVolumePipeline(graphics::Device& device, graphics::Shader& shader, bool logarithmicDepth, bool reversedDepth) const {
    const std::uint64_t key = getKey(Kind::Volume, (logarithmicDepth ? 1U : 0U) | (reversedDepth ? 2U : 0U));
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    std::string name = "screenshadows3d_volume";
    if (logarithmicDepth) {
        constexpr std::array<std::string_view, 1> kLogarithmic{"logdepth"};
        const std::optional<std::string> variant = shader.findVariant(name, kLogarithmic);
        if (!variant) {
            throw std::logic_error("The shader package \"screenshadows3d\" holds no variant of the shadow volumes for logarithmic depth.");
        }

        name = *variant;
    }

    const gpu::Device::VertexBufferLayout layout{.stride = Mesh3D::kShadowVolumeStride};
    std::array<gpu::Device::VertexAttribute, 2> attributes{};
    std::size_t attributeCount = 0;
    for (const auto& [input, offset] : {std::pair<std::string_view, int>{"volume_position", 0}, std::pair<std::string_view, int>{"volume_normal", kNormalOffset}}) {
        if (const std::optional<int> location = shader.findAttribute(device, name, input)) {
            attributes[attributeCount] = {.location = *location, .offset = offset, .format = gpu::Device::VertexFormat::Float3};
            ++attributeCount;
        }
    }

    // A back face behind the surface of a pixel counts up and a front face behind it counts down, which holds wherever the camera stands, inside a volume too.
    using Operation = gpu::Device::StencilOperation;
    const gpu::Device::DepthStencil depthStencil{
        .format = format,
        .depthCompare = reversedDepth ? gpu::Device::CompareFunction::Greater : gpu::Device::CompareFunction::Less,
        .depthWrite = false,
        .stencilEnabled = true,
        .stencilFront = {.compare = gpu::Device::CompareFunction::Always, .depthFail = Operation::DecrementWrap},
        .stencilBack = {.compare = gpu::Device::CompareFunction::Always, .depthFail = Operation::IncrementWrap},
    };
    const graphics::Shader::Program& program = shader.getProgram(device, name);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({
        .program = program.program.get(),
        .buffers = std::span(&layout, 1),
        .attributes = std::span(attributes.data(), attributeCount),
        .indexType = gpu::Device::IndexType::Uint32,
        .depthStencil = depthStencil,
        .cullMode = gpu::Device::CullMode::None,
        .frontFace = gpu::Device::FrontFace::CounterClockwise,
        .label = "haylen-screenshadows3d-volume",
    }));
    return shader.keepPipeline(key, std::move(made));
}

void ScreenShadows3D::apply(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target, gpu::Device::ColorMask channel, const std::optional<std::array<float, 4>>& plane) const {
    const gpu::Device::Pipeline pipeline = getApplyPipeline(device, shader, channel);
    const gpu::Device::ColorAttachment color{.image = target.occlusion, .load = gpu::Device::Load::Keep};
    const gpu::Device::DepthStencilAttachment stencil{.image = image.get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store, .stencilLoad = gpu::Device::Load::Keep, .stencilStore = gpu::Device::Store::Discard};
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = stencil, .label = "haylen-screenshadows3d-apply-pass"});
    const MarkBlock block{.reconstruction = target.reconstruction, .plane = plane.value_or(std::array<float, 4>{}), .settings = {0.0F, plane ? 1.0F : 0.0F, target.farDepth, 0.0F}};
    device.getGpu().applyStencilReference(0);
    drawScreen(device, pipeline, target, &block);
    composer.endPass();
}

std::uint64_t ScreenShadows3D::getKey(Kind kind, std::uint64_t detail) const noexcept {
    return kPipelineKey | static_cast<std::uint64_t>(kind) | (detail << 8U) | (static_cast<std::uint64_t>(format) << 24U);
}

gpu::Device::Pipeline ScreenShadows3D::getDepthPipeline(graphics::Device& device, graphics::Shader& shader) const {
    const std::uint64_t key = getKey(Kind::Depth, 0);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const graphics::Shader::Program& program = shader.getProgram(device, "screenshadows3d_depth");
    const gpu::Device::DepthStencil depthStencil{.format = format, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = true};
    return shader.keepPipeline(key, device.own(device.getGpu().makePipeline({.program = program.program.get(), .depthStencil = depthStencil, .label = "haylen-screenshadows3d-depth"})));
}

gpu::Device::Pipeline ScreenShadows3D::getApplyPipeline(graphics::Device& device, graphics::Shader& shader, gpu::Device::ColorMask channel) const {
    const std::uint64_t key = getKey(Kind::Apply, static_cast<std::uint64_t>(channel));
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    // The pixels whose count is not 0 take the shadow, with the reference of the stencil at 0.
    const gpu::Device::StencilFace marked{.compare = gpu::Device::CompareFunction::NotEqual};
    const gpu::Device::DepthStencil depthStencil{.format = format, .depthCompare = gpu::Device::CompareFunction::Always, .stencilEnabled = true, .stencilFront = marked, .stencilBack = marked, .stencilWriteMask = 0};
    const gpu::Device::ColorTarget color{.format = ViewEffect3D::kOcclusionFormat, .writeMask = channel};
    const graphics::Shader::Program& program = shader.getProgram(device, "screenshadows3d");
    return shader.keepPipeline(key, device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .label = "haylen-screenshadows3d-apply"})));
}

// The images of the shadows are never turned, so the turn of the vertex stage is the identity.
void ScreenShadows3D::drawScreen(graphics::Device& device, gpu::Device::Pipeline pipeline, const Target& target, const MarkBlock* block) const {
    gpu::Device& gpu = device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(target.width), static_cast<float>(target.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[kDepthSlot] = target.depth;
    bindings.samplers[kDepthSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    if (block != nullptr) {
        gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(block, 1)));
    }

    gpu.draw(0, 3, 1);
}

} // namespace haylen::graphics3d
