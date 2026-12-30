#include "3d/graphics/ViewOutput3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

#include "3d/graphics/ToneVariants3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::graphics3d {

// The present shader takes its package the first time a view runs effects of the display.
void ViewOutput3D::preparePresentShader() {
    if (presentShader) {
        return;
    }

    presentShader = shared.shaders.get("present3d");
    presentShader->prepare(shared.device);
}

// The pipelines live with their program, one for each kind of destination, format and count of samples, and write every channel of an image and the colors of a swapchain that shows no transparency.
gpu::Device::Pipeline ViewOutput3D::getCoverPipeline(graphics::Shader& shader, std::string_view name, const graphics::FramePass& pass) {
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (swapchain ? 1U : 0U) | (pass.transparent ? 2U : 0U) | (pass.colorOnly ? 8U : 0U) | (static_cast<std::uint64_t>(pass.color) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U);
    if (const gpu::Device::Pipeline kept = shader.findPipeline(key); kept.isValid()) {
        return kept;
    }

    const gpu::Device::ColorTarget color{.format = pass.color, .writeMask = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All};
    const graphics::Shader::Program& program = shader.getProgram(shared.device, name);
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .colorOnly = pass.colorOnly, .label = "haylen-cover3d"});
    return shader.keepPipeline(key, std::move(made));
}

// A camera whose grading changes nothing keeps its colors out of the grading of the output, and the base look of AgX out of its look.
ViewOutput3D::OutputBlock ViewOutput3D::makeOutputBlock(const ViewState3D& view) {
    const Camera3D& camera = view.camera;
    const Camera3D::Grading& grading = camera.post.grading;
    const bool graded = !grading.isNeutral();
    const AgxLookValues& look = kAgxLooks[static_cast<std::size_t>(camera.post.agxLook)];

    OutputBlock block{.settings = {static_cast<float>(view.lines), static_cast<float>(view.parity), graded ? 1.0F : 0.0F, 0.0F}, .area = {view.area.x, view.area.y, view.area.width, view.area.height}};
    block.gradeBlue[3] = camera.post.whitePoint;
    block.lookSlope = {look.slope.x, look.slope.y, look.slope.z, look.saturation};
    block.lookPower = {look.power.x, look.power.y, look.power.z, camera.post.agxLook == Camera3D::AgxLook::Base ? 0.0F : 1.0F};
    block.lut[3] = view.compresses ? 1.0F : 0.0F;
    const ViewState3D::OutputSpace space = ViewState3D::getOutputSpace(view.wideGamut ? graphics::Texture::ColorSpace::DisplayP3 : camera.outputColorSpace);
    for (std::size_t row = 0; row < 3; ++row) {
        const math::Vec3 to = space.toOutput.getRow(row);
        const math::Vec3 from = space.fromOutput.getRow(row);
        block.toOutput[row] = {to.x, to.y, to.z, 0.0F};
        block.fromOutput[row] = {from.x, from.y, from.z, 0.0F};
    }

    const bool encodes = camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const float encoding = view.wideGamut ? 2.0F : 1.0F;
    block.outputSpace = {space.luminance.x, space.luminance.y, space.luminance.z, encodes ? encoding : 0.0F};
    block.toneSettings = {camera.post.toneSettings.x, camera.post.toneSettings.y, camera.post.toneSettings.z, camera.post.toneSettings.w};
    block.display = {view.peak, view.wideGamut ? 1.0F : 0.0F, static_cast<float>(std::max(view.eyeLayer, 0)), 0.0F};
    if (!graded) {
        return block;
    }

    const math::Mat3 light = grading.getLightMatrix();
    const math::Vec3 red = light.getRow(0);
    const math::Vec3 green = light.getRow(1);
    const math::Vec3 blue = light.getRow(2);
    block.gradeRed = {red.x, red.y, red.z, grading.contrast};
    block.gradeGreen = {green.x, green.y, green.z, grading.brightness};
    block.gradeBlue = {blue.x, blue.y, blue.z, camera.post.whitePoint};
    block.lift = {grading.lift.x, grading.lift.y, grading.lift.z, 0.0F};
    block.inverseGamma = {1.0F / grading.gamma.x, 1.0F / grading.gamma.y, 1.0F / grading.gamma.z, 0.0F};
    block.gain = {grading.gain.x, grading.gain.y, grading.gain.z, 0.0F};
    if (grading.lut.isValid()) {
        const auto steps = static_cast<float>(grading.lut.getWidth());
        block.lut = {(steps - 1.0F) / steps, 0.5F / steps, grading.lutStrength, block.lut[3]};
    }

    return block;
}

// The colors of a view reach a swapchain without its alpha unless the pass keeps it, and blend over what lies there unless the view clears to its own colors.
gpu::Device::ColorTarget ViewOutput3D::makeDestinationTarget(const graphics::FramePass& pass, bool over, gpu::Device::ColorMask channels) noexcept {
    using Factor = gpu::Device::BlendFactor;
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const gpu::Device::ColorMask written = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All;
    const auto mask = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(written) & static_cast<std::uint8_t>(channels));
    gpu::Device::ColorTarget color{.format = pass.color, .writeMask = mask};
    if (over) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    }

    return color;
}

// The pipelines of the output live with the shader of each tone mapping, one for each variant, kind of destination, format, sample count, blend and the channels that a view writes. The swapchain of an opaque window keeps an alpha of 1.
gpu::Device::Pipeline ViewOutput3D::getOutputPipeline(const graphics::FramePass& pass, bool over, const graphics::Shader& tone, unsigned variant, gpu::Device::ColorMask channels) {
    return getOutputPipeline(makeDestinationTarget(pass, over, channels), pass, tone, variant, nullptr);
}

gpu::Device::Pipeline ViewOutput3D::getOutputPipeline(const gpu::Device::ColorTarget& color, const graphics::FramePass& pass, const graphics::Shader& tone, unsigned variant, core::SerialQueue* queue) {
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (swapchain ? 1U : 0U) | (color.blend.enabled ? 4U : 0U) | (pass.colorOnly ? 8U : 0U) | (static_cast<std::uint64_t>(color.format) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U) | (static_cast<std::uint64_t>(color.writeMask) << 32U) | (static_cast<std::uint64_t>(variant) << 40U);
    if (const gpu::Device::Pipeline found = tone.findPipeline(key); found.isValid() && (queue != nullptr || shared.device.getGpu().getPipelineState(found) == gpu::Device::PipelineState::Ready)) {
        return found;
    }

    std::array<std::string_view, ToneVariants3D::kOutputFeatures.size()> storage{};
    const std::optional<std::string> name = tone.findVariant(tone.getSourcePrograms().front(), ToneVariants3D::getOutputFeatures(variant, storage));
    const graphics::Shader::Program& program = tone.getProgram(shared.device, name.value());
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .colorOnly = pass.colorOnly, .compileQueue = queue, .label = "haylen-output3d"});
    return tone.keepPipeline(key, std::move(made));
}

// The pass that lands a view in the swapchain takes no pipeline of a queue, so its program starts while the view still waits for its other pipelines, and the frame that shows the view has less left to compile.
void ViewOutput3D::prepareOutput(const ViewState3D& view) {
    if (view.displays) {
        return;
    }

    std::array<std::string_view, ToneVariants3D::kOutputFeatures.size()> storage{};
    const graphics::Shader& tone = view.tone->value;
    const std::optional<std::string> name = tone.findVariant(tone.getSourcePrograms().front(), ToneVariants3D::getOutputFeatures(ToneVariants3D::getOutputVariant(view), storage));
    static_cast<void>(tone.getProgram(shared.device, name.value()));
}

// The copy into a destination keeps its pipelines in the present shader under a bit that the encoding never sets, whose pipelines `ScreenPass3D` keys, and the copy of an eye of a pair that draws both eyes in one pass reads the layer of the eye through the variant `layer`.
gpu::Device::Pipeline ViewOutput3D::getPresentPipeline(const graphics::FramePass& pass, bool over, bool adds, bool layer, gpu::Device::ColorMask channels) {
    const gpu::Device::ColorTarget color = makeDestinationTarget(pass, over, channels);
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (1ULL << 48U) | (adds ? 1ULL << 40U : 0U) | (layer ? 1ULL << 41U : 0U) | (swapchain ? 1U : 0U) | (over ? 4U : 0U) | (pass.colorOnly ? 8U : 0U) | (static_cast<std::uint64_t>(color.format) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U) | (static_cast<std::uint64_t>(color.writeMask) << 32U);
    if (const gpu::Device::Pipeline found = presentShader->findPipeline(key); found.isValid()) {
        return found;
    }

    std::array<std::string_view, 2> features{};
    std::size_t count = 0;
    if (adds) {
        features[count++] = "additive";
    }

    if (layer) {
        features[count++] = "layer";
    }

    const std::string name = presentShader->findVariant("present3d", std::span<const std::string_view>(features.data(), count)).value();
    const graphics::Shader::Program& program = presentShader->getProgram(shared.device, name);
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .colorOnly = pass.colorOnly, .label = "haylen-present3d"});
    return presentShader->keepPipeline(key, std::move(made));
}

// The output draws the light of the view through the grading and the tone mapping of its camera into its area of the destination.
void ViewOutput3D::drawOutput(const ViewState3D& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn) {
    gpu::Device& gpu = shared.device.getGpu();
    gpu.applyPipeline(getOutputPipeline(pass, over, view.tone->value, ToneVariants3D::getOutputVariant(view), view.channels));
    gpu.applyBindings(makeOutputBindings(view));
    const OutputBlock output = makeOutputBlock(view);
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&output, 1)));
    gpu.draw(0, 3, 1);
}

// The output reads the light of the view, the color table of its grading, its automatic exposure, the light that its blended surfaces add to what lies behind it and the light of its surfaces without tone mapping, as its variant has them.
gpu::Device::Bindings ViewOutput3D::makeOutputBindings(const ViewState3D& view) {
    const graphics::Texture& table = view.camera.post.grading.lut;
    shared.device.requestLevels(table);
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (table.isValid()) {
        bindings.textures[1] = table.getResource()->getImage();
        bindings.samplers[1] = table.getResource()->getSampler();
    }

    // The second eye of a pair that draws in one pass of two views takes the exposure that the first measured over both.
    if (view.adapts) {
        const ViewState3D& measured = view.eyeLayer == 1 ? shared.views[*view.partner] : view;
        const graphics::RenderTarget& exposure = measured.lockedExposure.isValid() ? measured.lockedExposure : measured.adapted[measured.adaptedIndex];
        bindings.textures[2] = exposure.getTexture().getResource()->getImage();
        bindings.samplers[2] = bindings.samplers[0];
    }

    if (view.additive.isValid()) {
        bindings.textures[3] = view.additive;
        bindings.samplers[3] = bindings.samplers[0];
    }

    // The light of the surfaces without tone mapping keeps the size of the image of the view, which the effects of the view may scale, so the output filters it.
    if (view.untoned.isValid()) {
        bindings.textures[4] = view.untoned;
        bindings.samplers[4] = shared.linearSampler;
    }

    return bindings;
}

// The colors that the last effect of the display or the output returned reach the area of the view in the destination, encoded there when no effect of the output encoded them, with the added light of a view that keeps it encoded apart from the colors that the surfaces cover.
void ViewOutput3D::presentColors(const ViewState3D& view, const graphics::FramePass& pass, bool over, const TurnBlock& turn) {
    gpu::Device& gpu = shared.device.getGpu();
    preparePresentShader();
    const bool encodes = !view.runsOutput && view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const bool adds = encodes && view.additive.isValid();
    gpu.applyPipeline(getPresentPipeline(pass, over, adds, view.eyeLayer >= 0, view.channels));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (adds) {
        bindings.textures[1] = view.additive;
        bindings.samplers[1] = bindings.samplers[0];
    }

    gpu.applyBindings(bindings);
    const PresentBlock present{.settings = {static_cast<float>(view.lines), static_cast<float>(view.parity), encodes ? 1.0F : 0.0F, 0.0F}, .area = {view.area.x, view.area.y, view.area.width, view.area.height}, .display = {view.peak, view.wideGamut ? 1.0F : 0.0F, static_cast<float>(std::max(view.eyeLayer, 0)), 0.0F}};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(kOutputBlock, std::as_bytes(std::span(&present, 1)));
    gpu.draw(0, 3, 1);
}

} // namespace haylen::graphics3d
