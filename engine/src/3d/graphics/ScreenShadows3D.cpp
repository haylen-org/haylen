#include "3d/graphics/ScreenShadows3D.hpp"

#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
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

// A bent caster answers by the sphere around its pose, a batch whose copies the GPU writes by the sphere around them, and every other one by the corner of the box of its mesh that lies farthest along the normal of the plane.
bool ScreenShadows3D::reachesOver(const math::Plane3D& plane, const RenderWorld3D::Instances& instances, std::size_t place) noexcept {
    const math::Sphere3D& bounds = instances.bounds[place];
    if (plane.getSignedDistance(bounds.center) + bounds.radius <= kPlaneTolerance) {
        return false;
    }

    const RenderWorld3D::Batch& batch = instances.batches[place];
    if (!instances.palettes[place].empty() || !instances.morphWeights[place].empty() || batch.written) {
        return true;
    }

    const math::Box3D& box = instances.meshes[place].getBox();
    const math::Vec3 half = box.getHalfExtents();
    // clang-format off
    const auto reaches = [&](const math::Mat4& model) {
        const auto along = [&](math::Vec3 axis) { return std::abs(math::Vec3::dot(plane.normal, model.applyVector(axis))); };
        const float reach = along({half.x, 0.0F, 0.0F}) + along({0.0F, half.y, 0.0F}) + along({0.0F, 0.0F, half.z});
        return plane.getSignedDistance(model.apply(box.getCenter())) + reach > kPlaneTolerance;
    };
    // clang-format on

    const math::Mat4& transform = instances.transforms[place];
    if (!batch.batched) {
        return reaches(transform);
    }

    for (std::size_t copy = 0; copy < batch.copies.transforms.size(); ++copy) {
        if (batch.copies.isVisible(copy) && reaches(transform * batch.copies.transforms[copy])) {
            return true;
        }
    }

    return false;
}

void ScreenShadows3D::prepare(graphics::Device& device, int viewWidth, int viewHeight, gpu::Device::PixelFormat stencilFormat, int eyes) {
    if (image.isValid() && width == viewWidth && height == viewHeight && format == stencilFormat && views == eyes) {
        return;
    }

    width = viewWidth;
    height = viewHeight;
    format = stencilFormat;
    views = eyes;
    const gpu::Device::TextureType type = views > 1 ? gpu::Device::TextureType::Array : gpu::Device::TextureType::Flat;
    image = device.makeImage({.type = type, .width = width, .height = height, .layers = views, .format = format, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-screenshadows3d-stencil"});
}

void ScreenShadows3D::release() noexcept {
    image = {};
    width = 0;
    height = 0;
    views = 1;
}

void ScreenShadows3D::fill(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target, gpu::Device::ColorMask channels) const {
    const std::uint64_t key = getKey(Kind::Fill, static_cast<std::uint64_t>(channels));
    gpu::Device::Pipeline pipeline = shader.findPipeline(key);
    graphics::PipelineWaits& waits = composer.getPipelineWaits();
    if (!waits.serves(pipeline)) {
        const gpu::Device::ColorTarget color{.format = ViewEffect3D::kOcclusionFormat, .writeMask = channels};
        const graphics::Shader::Program& program = shader.getProgram(device, getVariant(shader, "screenshadows3d", false), views);
        pipeline = shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .compileQueue = waits.getQueue(), .label = "haylen-screenshadows3d-fill"}));
    }

    const gpu::Device::ColorAttachment color{.image = target.occlusion, .load = gpu::Device::Load::Keep};
    composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-screenshadows3d-fill-pass", .views = views});
    if (!waits.waitsFor(pipeline)) {
        drawMarks(device, pipeline, target, 1.0F, {});
    }

    composer.endPass();
}

void ScreenShadows3D::copyDepth(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target) const {
    graphics::PipelineWaits& waits = composer.getPipelineWaits();
    const gpu::Device::Pipeline pipeline = getDepthPipeline(device, waits, shader);
    const gpu::Device::DepthStencilAttachment depth{.image = image.get(), .depthLoad = gpu::Device::Load::DontCare, .depthStore = gpu::Device::Store::Store, .stencilLoad = gpu::Device::Load::DontCare, .stencilStore = gpu::Device::Store::Discard};
    composer.beginPass({.depthStencil = depth, .label = "haylen-screenshadows3d-depth-pass", .views = views});
    if (!waits.waitsFor(pipeline)) {
        place(device, pipeline, target);
        device.getGpu().draw(0, 3, 1);
    }

    composer.endPass();
}

// A step of a depth image of 24 bits covers the square of the distance over the near plane in a perspective, and the same length everywhere in an orthographic view, whose points all have the fourth number 1.
std::array<float, 2> ScreenShadows3D::getInset(const DepthSteps& steps) noexcept {
    constexpr float kPixelShare = 0.25F;
    constexpr float kSteps = 4.0F / 16777216.0F;
    const float pixel = 2.0F / (std::abs(steps.projection.values[5]) * static_cast<float>(steps.height));
    const bool perspective = steps.projection.values[15] == 0.0F;
    const float coarse = perspective ? 1.0F / steps.nearPlane : steps.farPlane - steps.nearPlane;
    return {pixel * kPixelShare, steps.fine ? 0.0F : coarse * kSteps};
}

gpu::Device::DepthStencilAttachment ScreenShadows3D::getMarkAttachment() const noexcept {
    return {.image = image.get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store, .stencilLoad = gpu::Device::Load::Clear, .stencilStore = gpu::Device::Store::Store, .clearStencil = 0};
}

gpu::Device::Pipeline ScreenShadows3D::getVolumePipeline(graphics::Device& device, graphics::PipelineWaits& waits, graphics::Shader& shader, bool logarithmicDepth, bool reversedDepth, bool mirrored) const {
    const std::uint64_t key = getKey(Kind::Volume, (logarithmicDepth ? 1U : 0U) | (reversedDepth ? 2U : 0U) | (mirrored ? 4U : 0U));
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); waits.serves(found)) {
        return found;
    }

    const std::string name = getVariant(shader, "screenshadows3d_volume", logarithmicDepth);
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
    const graphics::Shader::Program& program = shader.getProgram(device, name, views);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(&layout, 1),
        .attributes = std::span(attributes.data(), attributeCount),
        .indexType = gpu::Device::IndexType::Uint32,
        .depthStencil = depthStencil,
        .cullMode = gpu::Device::CullMode::None,
        .frontFace = mirrored ? gpu::Device::FrontFace::Clockwise : gpu::Device::FrontFace::CounterClockwise,
        .compileQueue = waits.getQueue(),
        .label = "haylen-screenshadows3d-volume",
    });
    return shader.keepPipeline(key, std::move(made));
}

void ScreenShadows3D::apply(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target, gpu::Device::ColorMask channel, std::span<const std::array<float, 4>> planes) const {
    graphics::PipelineWaits& waits = composer.getPipelineWaits();
    const gpu::Device::Pipeline pipeline = getApplyPipeline(device, waits, shader, channel);
    const gpu::Device::ColorAttachment color{.image = target.occlusion, .load = gpu::Device::Load::Keep};
    const gpu::Device::DepthStencilAttachment stencil{.image = image.get(), .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store, .stencilLoad = gpu::Device::Load::Keep, .stencilStore = gpu::Device::Store::Discard};
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = stencil, .label = "haylen-screenshadows3d-apply-pass", .views = views});
    if (!waits.waitsFor(pipeline)) {
        device.getGpu().applyStencilReference(0);
        drawMarks(device, pipeline, target, 0.0F, planes);
    }

    composer.endPass();
}

int ScreenShadows3D::getEyes() const noexcept {
    return views;
}

std::uint64_t ScreenShadows3D::getKey(Kind kind, std::uint64_t detail) const noexcept {
    return kPipelineKey | static_cast<std::uint64_t>(kind) | (detail << 8U) | (static_cast<std::uint64_t>(format) << 24U) | (static_cast<std::uint64_t>(views) << 32U);
}

// The variant of a program for the count of eyes of the view, with logarithmic depth where the volumes of the view take it.
std::string ScreenShadows3D::getVariant(const graphics::Shader& shader, std::string_view program, bool logarithmicDepth) const {
    std::vector<std::string_view> features;
    if (logarithmicDepth) {
        features.emplace_back("logdepth");
    }

    if (views > 1) {
        features.emplace_back("stereo");
    }

    std::optional<std::string> variant = shader.findVariant(program, features);
    if (!variant) {
        throw std::logic_error(std::format("The shader package \"screenshadows3d\" holds no variant of the program \"{}\"{}{}.", program, views > 1 ? " for two eyes" : "", logarithmicDepth ? " with logarithmic depth" : ""));
    }

    return std::move(*variant);
}

gpu::Device::Pipeline ScreenShadows3D::getDepthPipeline(graphics::Device& device, graphics::PipelineWaits& waits, graphics::Shader& shader) const {
    const std::uint64_t key = getKey(Kind::Depth, 0);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); waits.serves(found)) {
        return found;
    }

    const graphics::Shader::Program& program = shader.getProgram(device, getVariant(shader, "screenshadows3d_depth", false), views);
    const gpu::Device::DepthStencil depthStencil{.format = format, .depthCompare = gpu::Device::CompareFunction::Always, .depthWrite = true};
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .depthStencil = depthStencil, .compileQueue = waits.getQueue(), .label = "haylen-screenshadows3d-depth"}));
}

gpu::Device::Pipeline ScreenShadows3D::getApplyPipeline(graphics::Device& device, graphics::PipelineWaits& waits, graphics::Shader& shader, gpu::Device::ColorMask channel) const {
    const std::uint64_t key = getKey(Kind::Apply, static_cast<std::uint64_t>(channel));
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); waits.serves(found)) {
        return found;
    }

    // The pixels whose count is not 0 take the shadow, with the reference of the stencil at 0.
    const gpu::Device::StencilFace marked{.compare = gpu::Device::CompareFunction::NotEqual};
    const gpu::Device::DepthStencil depthStencil{.format = format, .depthCompare = gpu::Device::CompareFunction::Always, .stencilEnabled = true, .stencilFront = marked, .stencilBack = marked, .stencilWriteMask = 0};
    const gpu::Device::ColorTarget color{.format = ViewEffect3D::kOcclusionFormat, .writeMask = channel};
    const graphics::Shader::Program& program = shader.getProgram(device, getVariant(shader, "screenshadows3d", false), views);
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .compileQueue = waits.getQueue(), .label = "haylen-screenshadows3d-apply"}));
}

// The images of the shadows are never turned, so the turn of the vertex stage is the identity.
void ScreenShadows3D::place(graphics::Device& device, gpu::Device::Pipeline pipeline, const Target& target) const {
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
}

// Writes the value over the image, where the pixel shows the plane of its eye when the shadow falls on a plane, with the numbers of one eye or of each eye in its row.
void ScreenShadows3D::drawMarks(graphics::Device& device, gpu::Device::Pipeline pipeline, const Target& target, float value, std::span<const std::array<float, 4>> planes) const {
    place(device, pipeline, target);
    gpu::Device& gpu = device.getGpu();
    const std::array<float, 4> settings{value, planes.empty() ? 0.0F : 1.0F, target.farDepth, 0.0F};
    if (views > 1) {
        StereoMarkBlock block{.settings = settings};
        for (std::size_t eye = 0; eye < target.eyes.size(); ++eye) {
            const ViewEffect3D::Reconstruction& numbers = target.eyes[eye].reconstruction;
            block.size[eye] = numbers.size;
            block.projection[eye] = numbers.projection;
            block.offsets[eye] = numbers.offsets;
            block.depth[eye] = numbers.depth;
            block.plane[eye] = planes.empty() ? std::array<float, 4>{} : planes[eye];
        }

        gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    } else {
        const MarkBlock block{.reconstruction = target.eyes.front().reconstruction, .plane = planes.empty() ? std::array<float, 4>{} : planes.front(), .settings = settings};
        gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
    }

    gpu.draw(0, 3, 1);
}

} // namespace haylen::graphics3d
