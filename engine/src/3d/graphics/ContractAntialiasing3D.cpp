#include "3d/graphics/ContractAntialiasing3D.hpp"
#include "3d/graphics/ContractEffectImages3D.hpp"

#include <format>
#include <span>

#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

ContractAntialiasing3D::ContractAntialiasing3D(Antialiasing3DClient value) : client(value) {
    const Antialiasing3DClient::Needs asked = client.getNeeds();
    needs = {.motion = asked.motion, .jitter = asked.jitter, .reactive = asked.reactive, .color = asked.color, .upscales = asked.upscales};
}

// A method of a plugin records the commands of the graphics API itself, so it runs wherever the device hands out its native objects.
Antialiasing3D::Support ContractAntialiasing3D::getSupport(Tier3D, const gpu::Device::Capabilities&) const {
    return {};
}

Antialiasing3D::Needs ContractAntialiasing3D::getNeeds(Tier3D, const gpu::Device::Capabilities&) const {
    return needs;
}

math::Vec2 ContractAntialiasing3D::getJitter(std::uint64_t frame, float enlargement) const {
    return client.getJitter(frame, enlargement);
}

void ContractAntialiasing3D::enlarge(const Frame& frame, gpu::Device::Image source, gpu::Device::Image target) {
    graphics::Shader shader = frame.shaders.get("scale3d");
    gpu::Device::Bindings bindings;
    bindings.textures[0] = source;
    bindings.samplers[0] = frame.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const float width = static_cast<float>(frame.width);
    const float height = static_cast<float>(frame.height);
    const ScaleBlock block{.settings = {width / static_cast<float>(frame.outputWidth), height / static_cast<float>(frame.outputHeight), 1.0F, 0.0F}, .size = {1.0F / width, 1.0F / height, frame.compresses ? 1.0F : 0.0F, 0.0F}};
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(frame.composer, shader, "scale3d", {}, frame.format, gpu::Device::ColorMask::All, frame.getViews());
    const gpu::Device::ColorAttachment color{.image = target, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(frame.device, frame.composer, color, frame.outputWidth, frame.outputHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-antialiasing3d-left", frame.getViews());
}

Antialiasing3D::Result ContractAntialiasing3D::keepLight(const Frame& frame) {
    if (!frame.upscales()) {
        return {.light = frame.light, .additive = frame.additive};
    }

    enlarge(frame, frame.light, frame.output);
    if (frame.additive.isValid()) {
        enlarge(frame, frame.additive, frame.additiveOutput);
    }

    return {.light = frame.output, .additive = frame.additiveOutput};
}

Antialiasing3D::Result ContractAntialiasing3D::render(const Frame& frame) {
    if (!client.isPresent()) {
        return keepLight(frame);
    }

    const DepthConvention3D depth = DepthConvention3D::of(frame.device.getGpu().getCapabilities());
    const math::Vec2 size{static_cast<float>(frame.width), static_cast<float>(frame.height)};
    const math::Vec2 outputSize{static_cast<float>(frame.outputWidth), static_cast<float>(frame.outputHeight)};
    const bool stereo = frame.getViews() == 2;
    const math::Mat4 view = stereo ? frame.camera.getEyeViewMatrix(Camera3D::Eye::Left) : frame.camera.getViewMatrix();
    const math::Mat4 projection = stereo ? frame.camera.getEyeProjectionMatrix(Camera3D::Eye::Left, outputSize, depth.depthRange, depth.reversedDepth) : frame.camera.getProjectionMatrix(outputSize, depth.depthRange, depth.reversedDepth);
    ContractEffectImages3D images(frame.images, frame.device.getGpu().getCapabilities());
    const Antialiasing3DClient::Frame sent{
        .view = frame.view,
        .images = images.getClient(),
        .frame = frame.frame,
        .views = static_cast<std::uint32_t>(frame.getViews()),
        .size = size,
        .outputSize = outputSize,
        .compresses = frame.compresses,
        .light = frame.light.id,
        .output = frame.output.id,
        .additive = frame.additive.id,
        .additiveOutput = frame.additiveOutput.id,
        .depth = frame.depth.id,
        .farDepth = frame.farDepth,
        .motion = frame.motion.id,
        .jitter = frame.jitter,
        .previousJitter = frame.previousJitter,
        .viewMatrix = view,
        .projection = projection,
        .history = frame.history,
        .stillFrames = frame.stillFrames,
        .exposure = frame.exposure,
        .autoExposure = frame.autoExposure.id,
        .reactive = frame.reactive.id,
        .color = frame.color.id,
    };

    const Antialiasing3DClient::Result result = client.render(sent);
    return {.light = gpu::Device::Image{result.light}, .additive = gpu::Device::Image{result.additive}, .settling = result.settling};
}

std::vector<std::string> ContractAntialiasing3D::getTileChanges(int reach) const {
    return {std::format("A method of a plugin smooths each tile of a capture as a whole view, so it reads no pixel of the tiles around it within {} pixels of an edge.", reach)};
}

} // namespace haylen::graphics3d
