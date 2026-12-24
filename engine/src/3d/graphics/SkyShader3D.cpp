#include "3d/graphics/SkyShader3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

void SkyShader3D::check(const graphics::Shader& shader) {
    for (const graphics::Shader::Block& block : shader.getBlocks()) {
        if (Parameters3D::findPlace(block)) {
            throw std::invalid_argument(std::format("The sky shader \"{}\" reads the parameters of the block \"{}\", which only the shaders of surfaces and of views take. Declare the values in a uniform block of its own and set them on the environment.", shader.getName(), block.name));
        }
    }
}

bool SkyShader3D::readsTime(const graphics::Shader& shader) {
    return shader.readsUniform("haylen_sky_time");
}

bool SkyShader3D::readsBodies(const graphics::Shader& shader) {
    return shader.readsUniform("haylen_sky_sun_toward") || shader.readsUniform("haylen_sky_sun_light") || shader.readsUniform("haylen_sky_moon_toward") || shader.readsUniform("haylen_sky_moon_light");
}

bool SkyShader3D::declaresMotion(const graphics::Shader& shader, int views) {
    return shader.hasProgram(getMotionProgramName(views));
}

gpu::Device::PipelineState SkyShader3D::getFaceState(const graphics::Shader& shader, gpu::Device::PixelFormat format) {
    return shader.isProgramReady(device, "sky3d_bake") ? device.getGpu().getPipelineState(getFacePipeline(shader, format)) : gpu::Device::PipelineState::Compiling;
}

gpu::Device::PipelineState SkyShader3D::getState(const graphics::Shader& shader, const Target& target, int views) {
    return shader.isProgramReady(device, getProgramName(views)) ? device.getGpu().getPipelineState(getPipeline(shader, target, views)) : gpu::Device::PipelineState::Compiling;
}

gpu::Device::PipelineState SkyShader3D::getMotionState(const graphics::Shader& shader, gpu::Device::PixelFormat depthFormat, bool reversedDepth, int views) {
    if (!declaresMotion(shader, views)) {
        return gpu::Device::PipelineState::Ready;
    }

    return shader.isProgramReady(device, getMotionProgramName(views)) ? device.getGpu().getPipelineState(getMotionPipeline(shader, depthFormat, reversedDepth, views)) : gpu::Device::PipelineState::Compiling;
}

void SkyShader3D::draw(const graphics::Shader& shader, const graphics::ShaderValues& values, const Moment& moment, const View& view, const Target& target) {
    const int views = static_cast<int>(view.toWorld.size());
    SkyBlock block = makeBlock(moment, view.light);
    std::ranges::copy(view.toWorld.front().values, block.toWorld.begin());
    block.place = view.place;
    block.settings[1] = view.compresses ? 1.0F : 0.0F;
    block.settings[2] = view.unsignedLight ? 1.0F : 0.0F;

    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(getPipeline(shader, target, views));
    const float farDepth = target.reversedDepth ? 0.0F : 1.0F;
    if (views == 1) {
        const FarBlock vertex{.far = {farDepth, 0.0F, 0.0F, 0.0F}};
        gpu.applyUniforms(kVertexBlock, std::as_bytes(std::span(&vertex, 1)));
    } else {
        EyesBlock vertex{.far = {farDepth, 0.0F, 0.0F, 0.0F}};
        for (std::size_t eye = 0; eye < vertex.toWorld.size(); ++eye) {
            vertex.toWorld[eye] = view.toWorld[eye].values;
        }

        gpu.applyUniforms(kVertexBlock, std::as_bytes(std::span(&vertex, 1)));
    }

    drawTriangle(shader, values, shader.getProgram(device, getProgramName(views), views), block);
}

void SkyShader3D::drawFace(const graphics::Shader& shader, const graphics::ShaderValues& values, const Moment& moment, int face, int side, float light, gpu::Device::PixelFormat format) {
    SkyBlock block = makeBlock(moment, light);
    block.settings[3] = static_cast<float>(face);
    block.side = static_cast<float>(side);

    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(getFacePipeline(shader, format));
    const FarBlock vertex{};
    gpu.applyUniforms(kVertexBlock, std::as_bytes(std::span(&vertex, 1)));
    drawTriangle(shader, values, shader.getProgram(device, "sky3d_bake"), block);
}

bool SkyShader3D::drawMotion(const graphics::Shader& shader, const graphics::ShaderValues& values, const Moment& moment, const Motion& motion, gpu::Device::PixelFormat depthFormat, bool reversedDepth) {
    const int views = static_cast<int>(motion.toWorld.size());
    if (getMotionState(shader, depthFormat, reversedDepth, views) != gpu::Device::PipelineState::Ready) {
        return false;
    }

    SkyBlock block = makeBlock(moment, 1.0F);
    std::ranges::copy(motion.toWorld.front().values, block.toWorld.begin());
    block.place = motion.place;
    block.timeBefore = static_cast<float>(motion.timeBefore);

    // The hook answers with a direction of the sky, which the rotation of this frame takes to the world that the way back starts from.
    const math::Mat4 rotation = math::Mat4::compose({}, moment.rotation, {1.0F, 1.0F, 1.0F});
    const std::array<float, 4> far{reversedDepth ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F};
    const std::array<float, 4> pixels{motion.pixels[0], motion.pixels[1], 0.0F, 0.0F};
    gpu::Device& gpu = device.getGpu();
    gpu.applyPipeline(getMotionPipeline(shader, depthFormat, reversedDepth, views));
    if (views == 1) {
        const MotionBlock vertex{.far = far, .pixels = pixels, .toPrevious = (motion.toPrevious.front() * rotation).values};
        gpu.applyUniforms(kVertexBlock, std::as_bytes(std::span(&vertex, 1)));
    } else {
        MotionEyesBlock vertex{.far = far, .pixels = pixels};
        for (std::size_t eye = 0; eye < vertex.toWorld.size(); ++eye) {
            vertex.toWorld[eye] = motion.toWorld[eye].values;
            vertex.toPrevious[eye] = (motion.toPrevious[eye] * rotation).values;
        }

        gpu.applyUniforms(kVertexBlock, std::as_bytes(std::span(&vertex, 1)));
    }

    drawTriangle(shader, values, shader.getProgram(device, getMotionProgramName(views), views), block);
    return true;
}

// The sky covers every pixel that it draws, so it blends with nothing.
gpu::Device::Pipeline SkyShader3D::getPipeline(const graphics::Shader& shader, const Target& target, int views) {
    const std::uint64_t key = static_cast<std::uint64_t>(target.samples) | (static_cast<std::uint64_t>(target.format) << 8U) | (static_cast<std::uint64_t>(target.depthFormat) << 16U) | (static_cast<std::uint64_t>(views) << 24U) | (target.reversedDepth ? std::uint64_t{1} << 32U : 0U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = target.format};
    const gpu::Device::DepthStencil depthStencil{.format = target.depthFormat, .depthCompare = target.reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = false};
    const graphics::Shader::Program& program = shader.getProgram(device, getProgramName(views), views);
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .depthStencil = depthStencil, .sampleCount = target.samples, .compileQueue = &device.getPipelineQueue(), .label = "haylen-sky-shader3d"}));
}

gpu::Device::Pipeline SkyShader3D::getFacePipeline(const graphics::Shader& shader, gpu::Device::PixelFormat format) {
    const std::uint64_t key = kFaceKey | static_cast<std::uint64_t>(format);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format};
    const graphics::Shader::Program& program = shader.getProgram(device, "sky3d_bake");
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .compileQueue = &device.getPipelineQueue(), .label = "haylen-sky-shader3d-face"}));
}

gpu::Device::Pipeline SkyShader3D::getMotionPipeline(const graphics::Shader& shader, gpu::Device::PixelFormat depthFormat, bool reversedDepth, int views) {
    const std::uint64_t key = kMotionKey | static_cast<std::uint64_t>(depthFormat) | (static_cast<std::uint64_t>(views) << 8U) | (reversedDepth ? std::uint64_t{1} << 16U : 0U);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); found.isValid()) {
        return found;
    }

    const std::array<gpu::Device::ColorTarget, 2> colors{{{.format = ViewEffect3D::kNormalsFormat}, {.format = ViewEffect3D::kMotionFormat}}};
    const gpu::Device::DepthStencil depthStencil{.format = depthFormat, .depthCompare = reversedDepth ? gpu::Device::CompareFunction::GreaterEqual : gpu::Device::CompareFunction::LessEqual, .depthWrite = false};
    const graphics::Shader::Program& program = shader.getProgram(device, getMotionProgramName(views), views);
    return shader.keepPipeline(key, device.makePipeline({.program = program.program.get(), .colors = std::span(colors), .depthStencil = depthStencil, .compileQueue = &device.getPipelineQueue(), .label = "haylen-sky-shader3d-motion"}));
}

std::string_view SkyShader3D::getMotionProgramName(int views) noexcept {
    return views == gpu::Device::kMultiviewViews ? "sky3d_stereo_motion" : "sky3d_motion";
}

std::string_view SkyShader3D::getProgramName(int views) noexcept {
    return views == gpu::Device::kMultiviewViews ? "sky3d_stereo" : "sky3d";
}

SkyShader3D::SkyBlock SkyShader3D::makeBlock(const Moment& moment, float light) noexcept {
    const math::Quat toSky{-moment.rotation.x, -moment.rotation.y, -moment.rotation.z, moment.rotation.w};
    return {
        .turn = {toSky.x, toSky.y, toSky.z, toSky.w},
        .settings = {light, 0.0F, 0.0F, 0.0F},
        .sunToward = getToward(moment.bodies.sun),
        .sunLight = getLight(moment.bodies.sun),
        .moonToward = getToward(moment.bodies.moon),
        .moonLight = getLight(moment.bodies.moon),
        .time = static_cast<float>(moment.time),
        .lights = moment.lights ? 1.0F : 0.0F,
    };
}

std::array<float, 4> SkyShader3D::getToward(const SkyBodies3D::Body& body) noexcept {
    return {body.toward.x, body.toward.y, body.toward.z, body.edge};
}

std::array<float, 4> SkyShader3D::getLight(const SkyBodies3D::Body& body) noexcept {
    if (!body.shines()) {
        return {};
    }

    const math::Vec3 light = body.getShine();
    return {light.x, light.y, light.z, 0.0F};
}

void SkyShader3D::drawTriangle(const graphics::Shader& shader, const graphics::ShaderValues& values, const graphics::Shader::Program& program, const SkyBlock& block) {
    gpu::Device::Bindings bindings;
    for (const graphics::Shader::TextureSlot& slot : shader.getTextures()) {
        if (std::ranges::find(program.textures, slot.slot) == program.textures.end()) {
            continue;
        }

        const graphics::Texture texture = values.getTextureAt(shader, slot.slot);
        const graphics::Texture& bound = texture.isValid() ? texture : device.getWhiteTexture(slot.type);
        device.requestLevels(bound);
        bindings.textures[static_cast<std::size_t>(slot.slot)] = bound.getResource()->getImage();
        bindings.samplers[static_cast<std::size_t>(slot.slot)] = device.getSampler(bound.getOptions());
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyBindings(bindings);
    gpu.applyUniforms(kSkyBlock, std::as_bytes(std::span(&block, 1)));

    bytes.resize(graphics::ShaderValues::getPackedSize(shader));
    values.pack(shader, bytes);
    std::size_t offset = 0;
    for (const graphics::Shader::Block& own : shader.getBlocks()) {
        if (std::ranges::find(program.blocks, own.slot) != program.blocks.end()) {
            gpu.applyUniforms(own.slot, std::span<const std::byte>(bytes).subspan(offset, own.size));
        }

        offset += own.size;
    }

    gpu.draw(0, 3, 1);
}

} // namespace haylen::graphics3d
