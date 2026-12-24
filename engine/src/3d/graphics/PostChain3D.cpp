#include "3d/graphics/PostChain3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "3d/graphics/ToneVariants3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void PostChain3D::loadExposure() {
    exposureShader = shared.shaders.get("exposure3d");
    exposureShader->prepare(shared.device);
}

// The images of the steps between the surfaces of a view and its output leave, and the next frame that needs them makes them again.
void PostChain3D::releaseSteps(ViewState3D& view) {
    view.cleared = {};
    view.post = {};
    view.lens = {};
    view.display = {};
    view.antialiased = {};
    view.reactive = {};
    view.colors = {};
    view.scaled = {};
    view.shadingRates = {};
}

// Every effect that the camera names must be connected, and the camera names each one once, since an effect of the screen takes no settings from its camera and would only write the same images again.
void PostChain3D::checkEffects(const Camera3D& camera) const {
    for (const std::string& name : camera.effects) {
        const auto found = extensions.getEffects().find(name);
        if (found == extensions.getEffects().end() || !found->second->isConnected()) {
            throw std::invalid_argument(std::format("No effect of 3D views has the name \"{}\". Add the effect with \"addEffect\" before a camera names it.", name));
        }

        if (std::ranges::count(camera.effects, name) > 1) {
            throw std::invalid_argument(std::format("The camera names the effect \"{}\" of 3D views more than once. An effect of the screen runs once in a view, so name it once in the effects of the camera.", name));
        }
    }
}

// The tone mapping that the camera names must be connected and not blocked, since a view has no other way to show its light.
void PostChain3D::checkToneMapping(const Camera3D& camera) const {
    const auto found = extensions.getToneMappings().find(camera.post.toneMapping);
    if (found == extensions.getToneMappings().end() || !found->second->isConnected()) {
        throw std::invalid_argument(std::format("No tone mapping of 3D views has the name \"{}\". Add the tone mapping with \"addToneMapping\" before a camera names it.", camera.post.toneMapping));
    }

    if (found->second->isBlocked()) {
        throw std::invalid_argument(std::format("The tone mapping of 3D views \"{}\" is blocked. Unblock its connection before a camera names it.", camera.post.toneMapping));
    }
}

// How the effects and the antialiasings run on the device, for the views and the capabilities alike: what each one says for itself, or that it does not run where it reads images of the view that the device cannot give it.
ViewEffect3D::Support PostChain3D::measureEffect(const ViewEffect3D& effect) const {
    ViewEffect3D::Support support = effect.getSupport(shared.deviceSupport.getTier(), shared.device.getGpu().getCapabilities());
    if (support.state != ViewEffect3D::Support::State::Unsupported && !shared.deviceSupport.samplesDepth()) {
        return {.state = ViewEffect3D::Support::State::Unsupported, .reason = "It reads the G-buffer of the view, whose surfaces need their depth, and this device samples no depth image of the format of 3D views."};
    }

    return support;
}

PostEffect3D::Support PostChain3D::measurePostEffect(const PostEffect3D& effect) const {
    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    PostEffect3D::Support support = effect.getSupport(shared.deviceSupport.getTier(), capabilities);
    const PostEffect3D::Needs needs = effect.getNeeds(shared.deviceSupport.getTier(), capabilities);
    const bool readsGBuffer = needs.depth || needs.normals || needs.motion;
    if (support.state != PostEffect3D::Support::State::Unsupported && readsGBuffer && !shared.deviceSupport.samplesDepth()) {
        return {.state = PostEffect3D::Support::State::Unsupported, .reason = "It reads the G-buffer of the view, whose surfaces need their depth, and this device samples no depth image of the format of 3D views."};
    }

    if (support.state != PostEffect3D::Support::State::Unsupported && needs.motion && !shared.deviceSupport.drawsMotion()) {
        return {.state = PostEffect3D::Support::State::Unsupported, .reason = "It reads the motion of the view, and this device draws no image of the format of motion."};
    }

    return support;
}

Antialiasing3D::Support PostChain3D::measureAntialiasing(const Antialiasing3D& antialiasing) const {
    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    Antialiasing3D::Support support = antialiasing.getSupport(shared.deviceSupport.getTier(), capabilities);
    if (support.state == Antialiasing3D::Support::State::Unsupported) {
        return support;
    }

    const Antialiasing3D::Needs needs = antialiasing.getNeeds(shared.deviceSupport.getTier(), capabilities);
    if (needs.motion && !shared.deviceSupport.samplesDepth()) {
        return {.state = Antialiasing3D::Support::State::Unsupported, .reason = "It follows the motion of the surfaces of the view, which needs their depth, and this device samples no depth image of the format of 3D views."};
    }

    if (needs.motion && !shared.deviceSupport.drawsMotion()) {
        return {.state = Antialiasing3D::Support::State::Unsupported, .reason = "It follows the motion of the surfaces of the view, and this device draws no image of the format of motion."};
    }

    const gpu::Device::FormatSupport& mask = capabilities.getFormat(ViewImages3D::kRevealageFormat);
    if (needs.reactive && !(mask.render && mask.blend)) {
        return {.state = Antialiasing3D::Support::State::Unsupported, .reason = "It reads the reactive mask of the view, which its blended surfaces draw into an image of one byte with blending, and this device blends no such image."};
    }

    return support;
}

// The view takes the effects that its camera names in their order, past those whose connection is blocked and those that the device cannot run, as it runs none where it samples no depth image of the views, and gathers what they read and write. The log says once for each effect when it runs another way or not at all on the device.
// The names of the effects come from the camera that the view keeps for the frame, which the debug groups of the effects name.
void PostChain3D::findEffects(ViewState3D& view) {
    view.effects.clear();
    view.effectNames.clear();
    view.needs = {};
    view.outputs = {};
    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    for (const std::string& name : view.camera.effects) {
        const RendererExtensions3D::EffectEntry& entry = *extensions.getEffects().find(name)->second;
        if (entry.blocked) {
            continue;
        }

        const ViewEffect3D& effect = *entry.value;
        const ViewEffect3D::Support support = measureEffect(effect);
        if (support.state != ViewEffect3D::Support::State::Supported) {
            noteSupport(Degradation3D::Kind::Effect, "effect", name, support.state == ViewEffect3D::Support::State::Fallback, support.reason);
        }

        if (support.state == ViewEffect3D::Support::State::Unsupported) {
            continue;
        }

        const ViewEffect3D::Needs needs = effect.getNeeds(shared.deviceSupport.getTier(), capabilities);
        view.needs.motion = view.needs.motion || needs.motion;
        view.needs.previousLight = view.needs.previousLight || needs.previousLight;
        if (needs.voxelSize > 0.0F) {
            const bool closer = needs.voxelSize == view.needs.voxelSize && needs.voxelCenterDistance < view.needs.voxelCenterDistance;
            if (view.needs.voxelSize <= 0.0F || needs.voxelSize < view.needs.voxelSize || closer) {
                view.needs.voxelSize = needs.voxelSize;
                view.needs.voxelCenterDistance = needs.voxelCenterDistance;
            }
        }

        join(view.outputs, effect.getOutputs(shared.deviceSupport.getTier(), capabilities));
        view.effects.push_back(entry.value);
        view.effectNames.push_back(name);
    }
}

void PostChain3D::join(ViewEffect3D::Outputs& outputs, const ViewEffect3D::Outputs& added) noexcept {
    outputs.occlusion = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(outputs.occlusion) | static_cast<std::uint8_t>(added.occlusion));
    outputs.reflections = outputs.reflections || added.reflections;
    outputs.indirect = outputs.indirect || added.indirect;
}

// An effect or an antialiasing that runs another way or not at all on the device joins what the frame draws with less, and the log says so once.
void PostChain3D::noteSupport(Degradation3D::Kind kind, std::string_view subject, std::string_view name, bool runs, std::string_view reason) {
    if (shared.degradations.count(kind, name, 1, reason)) {
        core::Log::warning("The {} of 3D views \"{}\" {} on this device. {}", subject, name, runs ? "runs another way" : "does not run", reason);
    }
}

// The antialiasing that the camera names must be connected, since a view would otherwise show edges that the camera asked to smooth, and it must upscale where the upscaling of the camera asks for it.
void PostChain3D::checkAntialiasing(const Camera3D& camera) const {
    if (camera.antialiasing.empty()) {
        if (camera.upscaling == Camera3D::Upscaling::Temporal) {
            throw std::invalid_argument("The upscaling \"temporal\" of a 3D camera gathers the samples of its antialiasing, and the camera names none. Set its \"antialiasing\" to \"temporal\", or name another upscaling.");
        }

        return;
    }

    const auto found = extensions.getAntialiasings().find(camera.antialiasing);
    if (found == extensions.getAntialiasings().end() || !found->second->isConnected()) {
        throw std::invalid_argument(std::format("No antialiasing of 3D views has the name \"{}\". Add the antialiasing with \"addAntialiasing\" before a camera names it.", camera.antialiasing));
    }

    const bool upscales = !found->second->blocked && found->second->value->getNeeds(shared.deviceSupport.getTier(), shared.device.getGpu().getCapabilities()).upscales;
    if (camera.upscaling == Camera3D::Upscaling::Temporal && !found->second->blocked && !upscales) {
        throw std::invalid_argument(std::format("The antialiasing \"{}\" does not take a 3D view to the size of its area, which the upscaling \"temporal\" of its camera asks for. Name an antialiasing that does, such as \"temporal\", or another upscaling.", camera.antialiasing));
    }
}

// Whether the antialiasing that the camera names gathers samples over frames through a jitter, so a view of the camera that names no samples draws one in each pixel.
bool PostChain3D::gathersSamples(const Camera3D& camera) const {
    if (camera.antialiasing.empty()) {
        return false;
    }

    const RendererExtensions3D::AntialiasingEntry& entry = *extensions.getAntialiasings().find(camera.antialiasing)->second;
    return !entry.blocked && entry.value->getNeeds(shared.deviceSupport.getTier(), shared.device.getGpu().getCapabilities()).jitter;
}

// The view takes the antialiasing that its camera names, unless its connection is blocked, the device cannot run it, or it follows the motion of the G-buffer on a device that samples no depth image of the views. The log says once for each antialiasing when it does not run on the device.
void PostChain3D::findAntialiasing(ViewState3D& view, const Camera3D& camera) {
    view.antialiasing.reset();
    view.antialiasingNeeds = {};
    if (camera.antialiasing.empty()) {
        return;
    }

    const RendererExtensions3D::AntialiasingEntry& entry = *extensions.getAntialiasings().find(camera.antialiasing)->second;
    if (entry.blocked) {
        return;
    }

    const Antialiasing3D::Support support = measureAntialiasing(*entry.value);
    if (support.state != Antialiasing3D::Support::State::Supported) {
        noteSupport(Degradation3D::Kind::Antialiasing, "antialiasing", camera.antialiasing, support.state == Antialiasing3D::Support::State::Fallback, support.reason);
    }

    if (support.state == Antialiasing3D::Support::State::Unsupported) {
        return;
    }

    view.antialiasing = entry.value;
    view.antialiasingNeeds = entry.value->getNeeds(shared.deviceSupport.getTier(), shared.device.getGpu().getCapabilities());
}

// Every effect of the post chain that the camera names must be connected and take the settings that the camera gives it.
void PostChain3D::checkPostEffects(const Camera3D& camera) const {
    for (const Camera3D::PostEffect& effect : camera.post.effects) {
        const auto found = extensions.getPostEffects().find(effect.name);
        if (found == extensions.getPostEffects().end() || !found->second->isConnected()) {
            throw std::invalid_argument(std::format("No effect of the lens of 3D views has the name \"{}\". Add the effect with \"addPostEffect\" before a camera names it.", effect.name));
        }

        try {
            found->second->value->checkSettings(effect.settings);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument(std::format("The camera gives the effect \"{}\" settings that it refuses. {}", effect.name, error.what()));
        }
    }
}

// The view takes the effects that the parts of its world give it and then those of the lens that its camera names in their order, with the names of its own copy of the camera, which last as long as the view, past those whose connection is blocked.
void PostChain3D::findPostEffects(ViewState3D& view, const RenderWorld3D::View& shown) {
    view.postEffects.clear();
    view.postEntries.clear();
    view.partEffects.clear();
    view.partEntries.clear();
    view.postNeeds = {};
    view.displays = false;
    view.runsOutput = false;
    view.masksLight = false;
    view.masksColors = false;

    // The view points at the entries, so all of them stand before the first one joins.
    view.world->gatherEffects(shown, view.partEffects);
    for (const RenderWorld3D::Part::Effect& effect : view.partEffects) {
        view.partEntries.push_back({.name = std::string(effect.name)});
    }

    for (std::size_t index = 0; index < view.partEffects.size(); ++index) {
        takePostEffect(view, view.partEntries[index], view.partEffects[index].value);
    }

    for (const Camera3D::PostEffect& effect : view.camera.post.effects) {
        const RendererExtensions3D::PostEffectEntry& entry = *extensions.getPostEffects().find(effect.name)->second;
        if (!entry.blocked) {
            takePostEffect(view, effect, entry.value);
        }
    }

    // A view whose antialiasing keeps its colors draws its output into the images of its display, which the image of its colors copies.
    view.displays = view.displays || (view.antialiasing && view.antialiasingNeeds.color);
}

// Leaves out an effect that the device cannot run and one that reads the depth of the surfaces on a device that samples no depth image of the views. The log says once for each effect when it does not run as itself.
void PostChain3D::takePostEffect(ViewState3D& view, const Camera3D::PostEffect& effect, const std::shared_ptr<PostEffect3D>& value) {
    PostEffect3D::Support support = measurePostEffect(*value);
    const PostEffect3D::Needs needs = value->getNeeds(shared.deviceSupport.getTier(), shared.device.getGpu().getCapabilities());
    if (support.state != PostEffect3D::Support::State::Unsupported && effect.mask && !shared.deviceSupport.samplesDepth()) {
        support = {.state = PostEffect3D::Support::State::Unsupported, .reason = "The camera gives it a mask, which tells the surfaces in sight by the depth of the view, and this device samples no depth image of the format of 3D views."};
    }

    if (support.state != PostEffect3D::Support::State::Supported) {
        noteSupport(Degradation3D::Kind::PostEffect, "effect of the lens", effect.name, support.state == PostEffect3D::Support::State::Fallback, support.reason);
    }

    if (support.state == PostEffect3D::Support::State::Unsupported) {
        return;
    }

    view.postNeeds.depth = view.postNeeds.depth || needs.depth || effect.mask.has_value();
    view.postNeeds.normals = view.postNeeds.normals || needs.normals;
    view.postNeeds.motion = view.postNeeds.motion || needs.motion;
    view.postNeeds.added = view.postNeeds.added || needs.added;
    view.postNeeds.probeLight = view.postNeeds.probeLight || needs.probeLight;
    const PostEffect3D::Stage stage = value->getStage();
    const bool shown = stage == PostEffect3D::Stage::Display || stage == PostEffect3D::Stage::Output;
    view.displays = view.displays || shown;
    view.runsOutput = view.runsOutput || stage == PostEffect3D::Stage::Output;
    view.masksLight = view.masksLight || (effect.mask && !shown);
    view.masksColors = view.masksColors || (effect.mask && shown);
    view.postEffects.push_back(value);
    view.postEntries.push_back(&effect);
}

// The images that the effects of the scene and the lens write into keep while the light that they draw holds its size and format, and leave with the effects. The two share their images while they draw at one size. A view that keeps the light that only its effects add starts it as an image of its own.
void PostChain3D::preparePostEffects(ViewState3D& view) {
    bool scene = false;
    bool lens = false;
    for (const std::shared_ptr<PostEffect3D>& effect : view.postEffects) {
        scene = scene || effect->getStage() == PostEffect3D::Stage::Scene;
        lens = lens || effect->getStage() == PostEffect3D::Stage::Lens;
    }

    const std::size_t lit = view.masksLight ? 3 : 2;
    const std::size_t plain = scene || (lens && !view.upscales) ? lit : 0;
    const std::size_t enlarged = lens && view.upscales ? lit : 0;
    const std::size_t shown = !view.displays ? 0 : view.masksColors ? 3 : 2;
    const bool startsAdded = view.keepsAdded && !view.blendsAdded;
    keepStepImages(view, view.cleared, {.count = startsAdded ? 1U : 0U, .width = view.width, .height = view.height, .format = view.format}, "haylen-added3d");
    keepStepImages(view, view.post, {.count = plain, .adds = view.keepsAdded, .width = view.width, .height = view.height, .format = view.format}, "haylen-post3d", "haylen-post3d-added");
    keepStepImages(view, view.lens, {.count = enlarged, .adds = view.keepsAdded, .width = view.lightWidth, .height = view.lightHeight, .format = view.format}, "haylen-post3d", "haylen-post3d-added");
    keepStepImages(view, view.display, {.count = shown, .adds = view.keepsAdded, .width = view.areaWidth, .height = view.areaHeight, .format = shared.deviceSupport.getColorFormat()}, "haylen-display3d", "haylen-display3d-added");
}

// The images of a step stay while they are what the step asks for, which it returns, and a step that asks for none keeps none.
bool PostChain3D::keepStepImages(const ViewState3D& view, ViewState3D::StepImages& images, const ViewState3D::StepImages::Shape& asked, std::string_view label, std::string_view addedLabel) {
    const ViewState3D::StepImages::Shape shape = asked.count == 0 ? ViewState3D::StepImages::Shape{} : asked;
    if (images.shape == shape) {
        return true;
    }

    images = {.shape = shape};
    for (std::size_t index = 0; index < shape.count; ++index) {
        images.light[index] = shared.makeStepImage(view, shape.width, shape.height, shape.format, label);
        if (shape.adds) {
            images.added[index] = shared.makeStepImage(view, shape.width, shape.height, shape.format, addedLabel);
        }
    }

    return false;
}

// The colors of a view whose antialiasing keeps them land in an image of their own as the composite lands them on a clear destination, encoded for the display where no effect of the output encoded them, before any canvas or GUI draws over the view.
void PostChain3D::keepColors(const ViewState3D& view) {
    if (!view.colors.isValid()) {
        return;
    }

    viewOutput.preparePresentShader();
    const bool encodes = !view.runsOutput && view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    const bool adds = encodes && view.additive.isValid();
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (adds) {
        bindings.textures[1] = view.additive;
        bindings.samplers[1] = bindings.samplers[0];
    }

    constexpr std::array<std::string_view, 1> kAdditive{"additive"};
    const std::span<const std::string_view> features = adds ? std::span<const std::string_view>(kAdditive) : std::span<const std::string_view>();
    const int passViews = ViewState3D::getViews(view);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *viewOutput.getPresentShader(), "present3d", features, shared.deviceSupport.getColorFormat(), gpu::Device::ColorMask::All, passViews);
    const ViewOutput3D::PresentBlock block{.settings = {0.0F, 0.0F, encodes ? 1.0F : 0.0F, 0.0F}, .area = {0.0F, 0.0F, static_cast<float>(view.areaWidth), static_cast<float>(view.areaHeight)}, .display = {view.peak, view.wideGamut ? 1.0F : 0.0F, 0.0F, 0.0F}};
    const gpu::Device::ColorAttachment colors{.image = view.colors.get(), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, colors, view.areaWidth, view.areaHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), "haylen-colors3d-pass", passViews);
    ++shared.stats.passes;
}

// A view with effects of the display draws its output into the first image of its display as linear colors of the display, which its effects of the display take, then encodes them into the other image for its effects of the output, and the composite copies the colors that the last effect returned into the destination. A view that keeps added light draws it alone into the images of its added light too, which the effects take as they take the added light of the lens, so the encoding and the copy take it apart from the colors that the surfaces cover. A view of two eyes tones the light of each eye into its layer, and its effects and its encoding draw both eyes at once in passes of two views.
void PostChain3D::drawDisplay(ViewState3D& view) {
    if (!view.displays) {
        return;
    }

    const int passViews = ViewState3D::getViews(view);
    const gpu::Device::Bindings bindings = viewOutput.makeOutputBindings(view);
    ViewOutput3D::OutputBlock block = ViewOutput3D::makeOutputBlock(view);
    block.settings = {0.0F, 0.0F, block.settings[2], 1.0F};
    block.area = {0.0F, 0.0F, static_cast<float>(view.areaWidth), static_cast<float>(view.areaHeight)};
    const gpu::Device::ColorTarget target{.format = shared.deviceSupport.getColorFormat(), .writeMask = gpu::Device::ColorMask::All};
    const gpu::Device::Pipeline tone = viewOutput.getOutputPipeline(target, 1, false, view.tone->value, ToneVariants3D::getOutputVariant(view), shared.pipelineWaits.getQueue());
    const bool adds = view.additive.isValid();
    for (int layer = 0; layer < passViews; ++layer) {
        block.settings[3] = 1.0F;
        block.display[2] = static_cast<float>(layer);
        const gpu::Device::ColorAttachment shown{.image = view.display.light[0].get(), .layer = layer, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(shared.device, shared.composer, shown, view.areaWidth, view.areaHeight, tone, bindings, std::as_bytes(std::span(&block, 1)), "haylen-display3d-pass");
        if (adds) {
            block.settings[3] = 2.0F;
            const gpu::Device::ColorAttachment added{.image = view.display.added[0].get(), .layer = layer, .load = gpu::Device::Load::DontCare};
            ScreenPass3D::draw(shared.device, shared.composer, added, view.areaWidth, view.areaHeight, tone, bindings, std::as_bytes(std::span(&block, 1)), "haylen-display3d-added-pass");
        }
    }

    view.light = view.display.light[0].get();
    if (adds) {
        view.additive = view.display.added[0].get();
    }

    runPostEffects(view, PostEffect3D::Stage::Display);
    if (!view.runsOutput) {
        return;
    }

    viewOutput.preparePresentShader();
    const bool encodes = view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear;
    ViewOutput3D::PresentBlock present{.settings = {0.0F, 0.0F, encodes ? 1.0F : 0.0F, 0.0F}, .area = block.area, .display = block.display};
    gpu::Device::Bindings colors;
    colors.textures[0] = view.light;
    colors.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    if (adds) {
        colors.textures[1] = view.additive;
        colors.samplers[1] = colors.samplers[0];
    }

    constexpr std::array<std::string_view, 1> kAdditive{"additive"};
    const std::span<const std::string_view> features = adds ? std::span<const std::string_view>(kAdditive) : std::span<const std::string_view>();
    const gpu::Device::Image other = view.light == view.display.light[0].get() ? view.display.light[1].get() : view.display.light[0].get();
    const gpu::Device::Pipeline encoding = ScreenPass3D::getPipeline(shared.composer, *viewOutput.getPresentShader(), "present3d", features, shared.deviceSupport.getColorFormat(), gpu::Device::ColorMask::All, passViews);
    const gpu::Device::ColorAttachment encoded{.image = other, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, encoded, view.areaWidth, view.areaHeight, encoding, colors, std::as_bytes(std::span(&present, 1)), "haylen-encode3d-pass", passViews);
    view.light = other;
    if (adds) {
        present.settings[3] = 1.0F;
        colors.textures[0] = view.additive;
        const gpu::Device::Image otherAdded = view.additive == view.display.added[0].get() ? view.display.added[1].get() : view.display.added[0].get();
        const gpu::Device::Pipeline plain = ScreenPass3D::getPipeline(shared.composer, *viewOutput.getPresentShader(), "present3d", {}, shared.deviceSupport.getColorFormat(), gpu::Device::ColorMask::All, passViews);
        const gpu::Device::ColorAttachment encodedAdded{.image = otherAdded, .load = gpu::Device::Load::DontCare};
        ScreenPass3D::draw(shared.device, shared.composer, encodedAdded, view.areaWidth, view.areaHeight, plain, colors, std::as_bytes(std::span(&present, 1)), "haylen-encode3d-added-pass", passViews);
        view.additive = otherAdded;
    }

    runPostEffects(view, PostEffect3D::Stage::Output);
}

// The grids of light probes light the surfaces on the GPU alone, so an effect that needs their light at the camera reads it from a pixel. The point lies on the near plane, in the clusters of the lights as the surfaces do.
void PostChain3D::drawEyeLight(ViewState3D& view) {
    view.litByProbes = view.postNeeds.probeLight && !view.lightProbeGrids.empty() && EnvironmentBaker3D::canBake(shared.device.getGpu().getCapabilities());
    if (!view.litByProbes) {
        return;
    }

    constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba16Float;
    if (!view.eyeLight.isValid()) {
        view.eyeLight = shared.device.createRenderTarget(1, 1, {.filter = graphics::Texture::Filter::Nearest, .colorSpace = graphics::Texture::ColorSpace::Linear}, {.colors = {kFormat}, .announcesLoss = false});
    }

    if (!eyeLightShader) {
        eyeLightShader = shared.shaders.get("eyelight3d");
    }

    const float nearDepth = math::Mat4::getDepthEnds(shared.depth.depthRange, shared.depth.reversedDepth).first;
    const math::Mat4 toWorld = view.grouped ? view.planningViewProjection.getInverse() : view.inverseViewProjection;
    const math::Vec4 middle = toWorld * math::Vec4{0.0F, 0.0F, nearDepth, 1.0F};
    const std::array<float, 4> lens{middle.x / middle.w, middle.y / middle.w, middle.z / middle.w, 0.0F};

    gpu::Device::Bindings bindings;
    bindings.uniformBuffers[SurfaceSlots3D::kLightsBlock] = {.buffer = view.lightsBuffer.getGpuBuffer()};
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        bindings.storageBuffers[SurfaceSlots3D::kLightRecordsStorage] = view.lightRecordsBuffer.getGpuBuffer();
        bindings.storageBuffers[SurfaceSlots3D::kClusterWordsStorage] = view.clusterBuffer.getGpuBuffer();
    } else {
        bindings.textures[SurfaceSlots3D::kLightDataSlot] = view.lightImage.get();
        bindings.samplers[SurfaceSlots3D::kLightSamplerSlot] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }

    bindings.textures[SurfaceSlots3D::kLightLayersSlot] = lightLayers.getImage();
    bindings.samplers[SurfaceSlots3D::kLinearSamplerSlot] = shared.linearSampler;
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *eyeLightShader, "eyelight3d", kFormat, gpu::Device::ColorMask::All);
    const gpu::Device::ColorAttachment color{.image = view.eyeLight.getColorAttachment(0), .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, color, 1, 1, pipeline, bindings, std::as_bytes(std::span(lens)), "haylen-eyelight3d-pass");
    ++shared.stats.passes;
    ++shared.stats.drawCalls;
}

// The effects of the lens before one that the camera gives the same name, each of which keeps images of its own.
std::size_t PostChain3D::countEarlier(const ViewState3D& view, std::size_t index) {
    const auto& entries = view.postEntries;
    const auto place = entries.begin() + static_cast<std::ptrdiff_t>(index);
    return static_cast<std::size_t>(std::count_if(entries.begin(), place, [&place](const auto* entry) { return entry->name == (*place)->name; }));
}

// Each effect of the stage runs on the light that the one before returned and writes into the image of the two that does not hold it, and the next step of the view reads the light of the last. The effects of the scene place points through the projection with the jitter of the frame, which their light holds, and those of the lens through the projection without it.
void PostChain3D::runPostEffects(ViewState3D& view, PostEffect3D::Stage stage) {
    const bool scene = stage == PostEffect3D::Stage::Scene;
    const bool shown = stage == PostEffect3D::Stage::Display || stage == PostEffect3D::Stage::Output;
    const ViewState3D::StepImages& images = ViewState3D::getStageImages(view, stage);
    const bool resized = images.shape.width != view.width || images.shape.height != view.height;
    const bool holds = scene ? view.history : shown ? view.continues : view.lightHolds;
    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> storage{};
    const std::span<const ViewEffect3D::Eye> eyes = shared.makeEyes(view, !scene, storage);
    for (std::size_t index = 0; index < view.postEffects.size(); ++index) {
        if (view.postEffects[index]->getStage() != stage) {
            continue;
        }

        const gpu::Device::Image output = images.light[0].get() == view.light ? images.light[1].get() : images.light[0].get();
        const gpu::Device::Image additiveOutput = !view.keepsAdded ? gpu::Device::Image{} : images.added[0].get() == view.additive ? images.added[1].get() : images.added[0].get();
        const PostEffect3D::Frame input{
            .device = shared.device,
            .composer = shared.composer,
            .shaders = shared.shaders,
            .camera = view.camera,
            .name = view.postEntries[index]->name,
            .settings = view.postEntries[index]->settings,
            .tier = shared.deviceSupport.getTier(),
            .view = view.slot,
            .images = EffectImages3D(shared.device, view.effectImages, {.kind = EffectImages3D::Kind::PostEffect, .name = view.postEntries[index]->name, .place = countEarlier(view, index), .continues = holds}),
            .frame = ViewState3D::getEffectFrame(view),
            .width = images.shape.width,
            .height = images.shape.height,
            .pixelsPerPoint = resized ? shared.pixelsPerPoint : shared.getViewPixelsPerPoint(view),
            .format = images.shape.format,
            .compresses = !shown && view.compresses,
            .exposure = shown ? 1.0F : view.exposure,
            .light = view.light,
            .output = output,
            .additive = view.additive,
            .additiveOutput = additiveOutput,
            .eyes = eyes,
            .lights = ViewState3D::getLights(view),
            .skyIlluminance = ViewState3D::getSkyIlluminance(view),
            .probeLight = view.litByProbes ? view.eyeLight.getTexture() : graphics::Texture{},
            .depth = ViewState3D::drawsGBuffer(view) ? view.surfaceDepths[view.depthIndex].get() : gpu::Device::Image{},
            .farDepth = shared.depth.reversedDepth ? 0.0F : 1.0F,
            .normals = view.surfaceNormals.get(),
            .motion = view.motion.get(),
            .history = holds,
            .stillFrames = view.stillFrames,
            .seconds = shared.frameSeconds,
            .tile = resized ? view.areaTile : view.tile,
            .reducedMotion = shared.reducedMotion,
            .parameters = shared.parameters,
        };
        shared.composer.pushDebugGroup(view.postEntries[index]->name);
        const PostEffect3D::Result result = view.postEffects[index]->render(input);
        shared.composer.popDebugGroup();
        if (view.keepsAdded && !result.additive.isValid()) {
            throw std::invalid_argument(std::format("The effect of the lens of 3D views \"{}\" returned no image of the light that a view whose camera clears only its depth adds to what lies behind it. Return that image with the light of the effect.", view.postEntries[index]->name));
        }

        const bool masked = view.postMaskOfEffect[index] != MaskDrawer3D::kNoMask;
        view.light = masked ? maskDrawer.mixPostMask(view, index, images.light, input.light, result.light) : result.light;
        view.additive = masked && view.keepsAdded ? maskDrawer.mixPostMask(view, index, images.added, input.additive, result.additive) : result.additive;
        view.settling = view.settling || result.settling;
        ++shared.stats.effects;
    }
}

// The filters that take the light of a view to the size of its area: the filter of its upscaling, or the average of the pixels that each pixel of the area spans for a view larger than its area, and then the sharpening of a camera whose upscaling asks for it. The light that an antialiasing took to the size of the area only sharpens. A view larger than its area averages its detail down, so it never sharpens.
PostChain3D::Scaling PostChain3D::planScaling(const ViewState3D& view) {
    Scaling scaling;
    const bool larger = view.width > view.areaWidth || view.height > view.areaHeight;
    if (larger) {
        scaling.filters[scaling.count++] = ViewImages3D::ScaleFilter::Average;
        return scaling;
    }

    const Camera3D::Upscaling upscaling = view.camera.upscaling;
    if (view.lightWidth != view.areaWidth || view.lightHeight != view.areaHeight) {
        scaling.filters[scaling.count++] = upscaling == Camera3D::Upscaling::Nearest ? ViewImages3D::ScaleFilter::Nearest : upscaling == Camera3D::Upscaling::Sharp ? ViewImages3D::ScaleFilter::Edges : ViewImages3D::ScaleFilter::Average;
    }

    const bool gathers = upscaling == Camera3D::Upscaling::Temporal && view.antialiasingNeeds.upscales;
    if ((upscaling == Camera3D::Upscaling::Sharp || gathers) && view.camera.sharpness > 0.0F) {
        scaling.filters[scaling.count++] = ViewImages3D::ScaleFilter::Sharpen;
    }

    return scaling;
}

// A view whose light has another size than its area filters it into an image of the size of its area, and one whose camera sharpens it brings the contrast of its detail back there.
void PostChain3D::rescale(ViewState3D& view) {
    const Scaling scaling = planScaling(view);
    keepStepImages(view, view.scaled, {.count = scaling.count, .adds = view.keepsAdded, .width = view.areaWidth, .height = view.areaHeight, .format = view.format}, "haylen-scale3d", "haylen-scale3d-added");
    if (scaling.count == 0) {
        return;
    }

    viewImages.prepareScaleShader();
    int width = view.lightWidth;
    int height = view.lightHeight;
    for (std::size_t index = 0; index < scaling.count; ++index) {
        const float across = static_cast<float>(width) / static_cast<float>(view.areaWidth);
        const float down = static_cast<float>(height) / static_cast<float>(view.areaHeight);
        const float lookups = std::max(std::ceil(std::max(across, down) - 1e-3F), 1.0F);
        const ViewImages3D::ScaleBlock block{.settings = {across, down, lookups, view.camera.sharpness}, .size = {1.0F / static_cast<float>(width), 1.0F / static_cast<float>(height), view.compresses ? 1.0F : 0.0F, 0.0F}};
        view.light = viewImages.drawScale(view, scaling.filters[index], view.light, view.scaled.light[index].get(), block, "haylen-scale3d-pass");
        if (view.keepsAdded) {
            view.additive = viewImages.drawScale(view, scaling.filters[index], view.additive, view.scaled.added[index].get(), block, "haylen-scale3d-added-pass");
        }

        width = view.areaWidth;
        height = view.areaHeight;
    }
}

// The automatic exposure that the output of a view applied in the frame before, which the view measures again only once its antialiasing ran, or the exposure that the tiles of a capture hold, and none before a frame measured it.
gpu::Device::Image PostChain3D::getAutoExposure(const ViewState3D& view) const {
    if (!view.adapts) {
        return {};
    }

    const ViewState3D& measured = view.eyeLayer == 1 ? shared.views[*view.partner] : view;
    if (measured.lockedExposure.isValid()) {
        return measured.lockedExposure.getTexture().getResource()->getImage();
    }

    const graphics::RenderTarget& adapted = measured.adapted[measured.adaptedIndex];
    return adapted.isValid() ? adapted.getTexture().getResource()->getImage() : gpu::Device::Image{};
}

// The image that the antialiasing of a view may write keeps while the light that it returns holds its size and format, and leaves with the antialiasing. The history of the antialiasing goes on while the same one ran in the frame before for the same image, so a view that only changes the size it draws at while its antialiasing upscales it keeps what it gathered.
void PostChain3D::prepareAntialiasing(ViewState3D& view) {
    const bool kept = keepStepImages(view, view.antialiased, {.count = view.antialiasing ? 1U : 0U, .adds = view.keepsAdded, .width = view.lightWidth, .height = view.lightHeight, .format = view.format}, "haylen-antialiased3d", "haylen-antialiased3d-added");
    view.smooths = view.antialiasing != nullptr && view.continues && kept && view.smoothedBy.lock() == view.antialiasing;
    view.smoothedBy = view.antialiasing;
}

// The antialiasing of the view smooths the light that its samples resolved into, and the later steps of the view read the light it returns. It takes the frames of a still view as still only once the effects of the view keep their results, so it never gathers the noise of an effect that still gathers its own.
void PostChain3D::antialias(ViewState3D& view) {
    view.settledFrames = view.stillFrames > 0 && !view.settling ? view.settledFrames + 1 : 0;
    view.resolved = false;
    if (!view.antialiasing) {
        return;
    }

    const bool moving = view.motion.isValid();
    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> storage{};
    const Antialiasing3D::Frame input{
        .device = shared.device,
        .composer = shared.composer,
        .shaders = shared.shaders,
        .camera = view.camera,
        .tier = shared.deviceSupport.getTier(),
        .view = view.slot,
        .images = EffectImages3D(shared.device, view.effectImages, {.kind = EffectImages3D::Kind::Antialiasing, .name = view.camera.antialiasing, .continues = view.smooths}),
        .frame = ViewState3D::getEffectFrame(view),
        .eyes = shared.makeEyes(view, false, storage),
        .width = view.width,
        .height = view.height,
        .outputWidth = view.lightWidth,
        .outputHeight = view.lightHeight,
        .format = view.format,
        .compresses = view.compresses,
        .light = view.light,
        .output = view.antialiased.light[0].get(),
        .additive = view.additive,
        .additiveOutput = view.antialiased.added[0].get(),
        .depth = moving ? view.surfaceDepths[view.depthIndex].get() : gpu::Device::Image{},
        .farDepth = shared.depth.reversedDepth ? 0.0F : 1.0F,
        .motion = view.motion.get(),
        .jitter = view.jitter,
        .previousJitter = view.previousJitter,
        .history = view.smooths,
        .stillFrames = view.settledFrames,
        .exposure = view.exposure,
        .pixelsPerPoint = shared.getViewPixelsPerPoint(view),
        .autoExposure = getAutoExposure(view),
        .reactive = view.reactive.get(),
        .color = view.colors.get(),
        .tile = view.tile,
        .parameters = shared.parameters,
    };
    const Antialiasing3D::Result result = view.antialiasing->render(input);
    if (view.keepsAdded && !result.additive.isValid()) {
        throw std::invalid_argument(std::format("The antialiasing of 3D views \"{}\" returned no image of the light that a view whose camera clears only its depth adds to what lies behind it. Return that image with the light it smooths.", view.camera.antialiasing));
    }

    view.light = result.light;
    view.additive = result.additive;
    view.resolved = view.settledFrames > 0 && !result.settling;
    view.settling = view.settling || result.settling;
}

// The effects run in the order that the camera names them, on the G-buffer of the view and the images of the frame before, and write the light of its screen, which its lit surfaces then read.
void PostChain3D::runEffects(ViewState3D& view) {
    if (view.effects.empty()) {
        return;
    }

    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> eyes{};
    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> previousEyes{};
    ViewEffect3D::Surfaces surfaces{
        .device = shared.device,
        .composer = shared.composer,
        .shaders = shared.shaders,
        .camera = view.camera,
        .tier = shared.deviceSupport.getTier(),
        .view = view.slot,
        .images = EffectImages3D(shared.device, view.effectImages, {.continues = view.history}),
        .frame = ViewState3D::getEffectFrame(view),
        .stillFrames = view.stillFrames,
        .width = view.width,
        .height = view.height,
        .eyes = shared.makeEyes(view, false, eyes),
        .depth = view.surfaceDepths[view.depthIndex].get(),
        .farDepth = shared.depth.reversedDepth ? 0.0F : 1.0F,
        .normals = view.surfaceNormals.get(),
        .motion = view.motion.get(),
        .history = view.history,
        .previousDepth = view.motion.isValid() ? view.surfaceDepths[view.depthIndex ^ 1U].get() : gpu::Device::Image{},
        .previousEyes = shared.makePreviousEyes(view, previousEyes),
        .previousLight = view.previousLight.get(),
        .voxels = view.voxels ? &*view.voxels : nullptr,
        .occlusion = view.occlusion.get(),
        .reflections = view.outputs.reflections ? view.reflections.get() : gpu::Device::Image{},
        .indirect = view.outputs.indirect ? view.indirect.get() : gpu::Device::Image{},
        .contactLights = std::span(view.contactLights.data(), view.contactCount),
        .pixelsPerPoint = shared.getViewPixelsPerPoint(view),
        .tile = view.tile,
        .parameters = shared.parameters,
    };

    for (std::size_t index = 0; index < view.effects.size(); ++index) {
        surfaces.images = EffectImages3D(shared.device, view.effectImages, {.name = view.effectNames[index], .continues = view.history});
        shared.composer.pushDebugGroup(view.effectNames[index]);
        view.settling = view.effects[index]->render(surfaces) || view.settling;
        shared.composer.popDebugGroup();
        join(surfaces.written, view.effects[index]->getOutputs(surfaces.tier, shared.device.getGpu().getCapabilities()));
        ++shared.stats.effects;
    }
}

// The light that the view drew goes without its exposure into the image that its effects read in the next frame.
void PostChain3D::keepLight(const ViewState3D& view) {
    if (!view.previousLight.isValid()) {
        return;
    }

    if (!historyShader) {
        historyShader = shared.shaders.get("history3d");
        historyShader->prepare(shared.device);
    }

    // The light that an antialiasing took to the size of the area averages down to the size of the view, and any other light keeps its pixels.
    const graphics::Texture::Filter filter = view.upscales ? graphics::Texture::Filter::Linear : graphics::Texture::Filter::Nearest;
    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.light;
    bindings.samplers[0] = shared.device.getSampler({.filter = filter, .mipmaps = false});
    const LuminanceBlock settings{.settings = {1.0F / view.exposure, view.compresses ? 1.0F : 0.0F, 0.0F, 0.0F}};
    const gpu::Device::ColorAttachment color{.image = view.previousLight.get(), .load = gpu::Device::Load::DontCare};
    const int passViews = ViewState3D::getViews(view);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *historyShader, "history3d", {}, ViewEffect3D::kLightFormat, gpu::Device::ColorMask::All, passViews);
    ScreenPass3D::draw(shared.device, shared.composer, color, view.width, view.height, pipeline, bindings, std::as_bytes(std::span(&settings, 1)), "haylen-history3d-pass", passViews);
    ++shared.stats.passes;
    ++shared.stats.drawCalls;
}

// A view adapts its exposure where the device draws into images of one channel of half floats, and keeps the exposure of its camera elsewhere.
bool PostChain3D::canAdapt(const Camera3D& camera) const {
    if (!camera.autoExposure) {
        return false;
    }

    camera.autoExposure->check();
    return shared.device.getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::R16Float).render;
}

// The light of the view goes into the logarithms of its luminance, which shrink to their average in one texel, and the exposure of the frame before moves toward the one that takes that average to middle gray, by the speeds of the camera over the time of the frame.
void PostChain3D::adaptExposure(ViewState3D& view, bool waits) {
    // An exposure measures only a whole picture, and each of its passes reads the one before it.
    const std::array<gpu::Device::Pipeline, 3> steps{getExposurePipeline("exposure3d_luminance", ViewState3D::getViews(view) > 1), getExposurePipeline("exposure3d_reduce", false), getExposurePipeline("exposure3d_adapt", false)};
    const auto compiling = std::ranges::count_if(steps, [this](gpu::Device::Pipeline step) { return shared.waitsForPipeline(step); });
    if (compiling > 0 || waits) {
        return;
    }

    const Camera3D::AutoExposure& settings = *view.camera.autoExposure;
    const bool fresh = !view.adapted[0].isValid();
    if (fresh) {
        for (std::size_t index = 0; index < kLuminanceSides.size(); ++index) {
            view.luminance[index] = shared.device.createRenderTarget(kLuminanceSides[index], kLuminanceSides[index], {.filter = graphics::Texture::Filter::Nearest}, {.colors = {gpu::Device::PixelFormat::R16Float}, .announcesLoss = false});
        }

        for (graphics::RenderTarget& image : view.adapted) {
            image = shared.device.createRenderTarget(1, 1, {.filter = graphics::Texture::Filter::Nearest}, {.colors = {gpu::Device::PixelFormat::R16Float}, .announcesLoss = false});
        }
    }

    const gpu::Device::Sampler nearest = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu::Device::Bindings measure;
    measure.textures[0] = view.light;
    measure.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear});
    const float lookup = 1.0F / static_cast<float>(4 * kLuminanceSides[0]);
    const LuminanceBlock luminance{.settings = {lookup, lookup, view.compresses ? 1.0F : 0.0F, 0.0F}};
    drawExposurePass(view.luminance[0], "exposure3d_luminance", ViewState3D::getViews(view) > 1, measure, std::as_bytes(std::span(&luminance, 1)));

    for (std::size_t index = 1; index < kLuminanceSides.size(); ++index) {
        gpu::Device::Bindings reduce;
        reduce.textures[0] = view.luminance[index - 1].getTexture().getResource()->getImage();
        reduce.samplers[0] = nearest;
        drawExposurePass(view.luminance[index], "exposure3d_reduce", false, reduce, {});
    }

    const std::size_t next = view.adaptedIndex ^ 1U;
    gpu::Device::Bindings adapt;
    adapt.textures[0] = view.luminance.back().getTexture().getResource()->getImage();
    adapt.textures[1] = view.adapted[view.adaptedIndex].getTexture().getResource()->getImage();
    adapt.samplers[0] = nearest;
    const float middleGray = std::log2(0.18F);
    const AdaptBlock block{.settings = {settings.speedUp * shared.frameSeconds, settings.speedDown * shared.frameSeconds, settings.minStops, settings.maxStops}, .target = {middleGray + settings.compensation, fresh ? 1.0F : 0.0F, 0.0F, 0.0F}};
    drawExposurePass(view.adapted[next], "exposure3d_adapt", false, adapt, std::as_bytes(std::span(&block, 1)));
    view.adaptedIndex = next;
}

void PostChain3D::drawExposurePass(const graphics::RenderTarget& target, std::string_view program, bool layers, const gpu::Device::Bindings& bindings, std::span<const std::byte> block) {
    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment color{.image = target.getTexture().getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-exposure3d-pass"});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(target.getWidth()), static_cast<float>(target.getHeight())};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    gpu.applyPipeline(getExposurePipeline(program, layers));
    gpu.applyBindings(bindings);

    const ViewOutput3D::TurnBlock turn{.turn = {ViewImages3D::kIdentity[0], ViewImages3D::kIdentity[1], ViewImages3D::kIdentity[4], ViewImages3D::kIdentity[5]}};
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    if (!block.empty()) {
        gpu.applyUniforms(ViewOutput3D::kOutputBlock, block);
    }

    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    shared.composer.endPass();
}

// The three programs of the exposure keep one pipeline each, which draws into one channel of half floats, and the measure of a view of two eyes one more, whose variant `layer` measures the light of both eyes, so both take one exposure.
gpu::Device::Pipeline PostChain3D::getExposurePipeline(std::string_view program, bool layers) {
    const std::uint64_t key = (program == "exposure3d_luminance" ? 0U : program == "exposure3d_reduce" ? 1U : 2U) | (layers ? 4U : 0U);
    if (const gpu::Device::Pipeline found = exposureShader->findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    constexpr std::array<std::string_view, 1> kLayer{"layer"};
    const std::string name = exposureShader->findVariant(program, layers ? std::span<const std::string_view>(kLayer) : std::span<const std::string_view>()).value();
    const gpu::Device::ColorTarget color{.format = gpu::Device::PixelFormat::R16Float};
    const graphics::Shader::Program& made = exposureShader->getProgram(shared.device, name);
    graphics::GpuObject<gpu::Device::Pipeline> pipeline = shared.device.makePipeline({.program = made.program.get(), .colors = std::span(&color, 1), .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-exposure3d"});
    return exposureShader->keepPipeline(key, std::move(pipeline));
}

} // namespace haylen::graphics3d
