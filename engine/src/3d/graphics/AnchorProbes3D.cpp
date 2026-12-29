#include "3d/graphics/AnchorProbes3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "3d/graphics/Degradations3D.hpp"
#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

AnchorProbes3D::AnchorProbes3D(graphics::Device& graphics, const DeviceSupport3D& support, Degradations3D& record) : device(graphics), deviceSupport(support), degradations(record) {}

void AnchorProbes3D::add(const std::shared_ptr<Anchor3D>& anchor) {
    if (contains(*anchor)) {
        return;
    }

    entries.emplace_back().anchor = anchor;
}

void AnchorProbes3D::remove(const Anchor3D& anchor) {
    std::erase_if(entries, [&anchor](const Entry& entry) { return entry.anchor.lock().get() == &anchor; });
}

bool AnchorProbes3D::contains(const Anchor3D& anchor) const noexcept {
    return std::ranges::any_of(entries, [&anchor](const Entry& entry) { return entry.anchor.lock().get() == &anchor; });
}

AnchorProbes3D::Slot* AnchorProbes3D::findSlot(const Camera3D& camera) noexcept {
    const auto found = std::ranges::find(slots, &camera, &Slot::camera);
    return found != slots.end() ? &*found : nullptr;
}

// An anchor counts while its occlusion asks for a measure and its target shows.
bool AnchorProbes3D::isMeasured(const Anchor3D& anchor) {
    return anchor.getOptions().occlusion != Anchor3D::Occlusion::None && anchor.getWorldPoint().has_value();
}

bool AnchorProbes3D::isNamed(const Slot& slot) const noexcept {
    for (const Entry& entry : entries) {
        const std::shared_ptr<Anchor3D> anchor = entry.anchor.lock();
        if (anchor && &anchor->getCamera() == slot.camera) {
            return true;
        }
    }

    return false;
}

// The second view of a stereo camera, a view while a read of the camera waits and a view where nothing moved since the last measure take the shares that the probes hold.
bool AnchorProbes3D::plan(const Plan& request) {
    Slot* slot = findSlot(request.camera);
    if (slot != nullptr && slot->plannedFrame == request.frame) {
        return false;
    }

    // An anchor that stops counting forgets where it was measured, so it measures again once it counts.
    std::size_t counted = 0;
    bool moved = false;
    for (Entry& entry : entries) {
        const std::shared_ptr<Anchor3D> anchor = entry.anchor.lock();
        if (!anchor || &anchor->getCamera() != &request.camera) {
            continue;
        }

        if (!isMeasured(*anchor)) {
            entry.measuredPoint.reset();
            continue;
        }

        ++counted;
        moved = moved || entry.measuredPoint != anchor->getWorldPoint() || entry.measuredRadius != anchor->getOptions().occlusionRadius;
    }

    if (counted == 0) {
        return false;
    }

    if (!deviceSupport.samplesDepth()) {
        degradations.add(Degradation3D::Kind::Anchors, counted, deviceSupport.getReason(Degradation3D::Kind::Anchors));
        return false;
    }

    if (slot == nullptr) {
        slot = &slots.emplace_back();
        slot->camera = &request.camera;
    }

    slot->plannedFrame = request.frame;
    slot->worldChanged = slot->worldChanged || request.worldChanged;
    slot->plannedViewProjection = request.viewProjection;
    if (slot->reading) {
        return false;
    }

    return moved || slot->worldChanged || slot->measuredViewProjection != request.viewProjection;
}

// The image of the texels keeps its size while the anchors of its camera fit in it.
void AnchorProbes3D::prepareTexels(Slot& slot) {
    const int needed = (static_cast<int>(slot.order.size()) + kColumns - 1) / kColumns;
    if (slot.texels.isValid() && slot.rows >= needed) {
        return;
    }

    slot.rows = std::max(needed, slot.rows * 2);
    slot.texels = device.createRenderTarget(kColumns, slot.rows, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
}

// Each anchor of the camera measures, in its texel, the share of the points around it where the depth of the view sees past it, and a read hands the texels back in a later frame.
void AnchorProbes3D::measure(const Measure& request) {
    Slot& slot = *findSlot(request.camera);
    if (!shader) {
        shader = request.shaders.get("anchor3d");
        shader->prepare(device);
    }

    // A measure whose pipeline still compiles comes in a later frame, which asks for it again.
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(request.composer, *shader, "anchor3d_visibility", gpu::Device::PixelFormat::Rgba8, gpu::Device::ColorMask::All);
    if (request.composer.getPipelineWaits().leavesOut(pipeline)) {
        slot.worldChanged = true;
        return;
    }

    slot.order.clear();
    for (Entry& entry : entries) {
        const std::shared_ptr<Anchor3D> anchor = entry.anchor.lock();
        if (!anchor || &anchor->getCamera() != &request.camera || !isMeasured(*anchor)) {
            continue;
        }

        entry.measuredPoint = anchor->getWorldPoint();
        entry.measuredRadius = anchor->getOptions().occlusionRadius;
        slot.order.push_back(anchor);
    }

    slot.measuredViewProjection = slot.plannedViewProjection;
    slot.worldChanged = false;
    prepareTexels(slot);
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::ColorAttachment color{.image = slot.texels.getTexture().getResource()->getImage(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    request.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-anchor3d-pass"});
    gpu.applyPipeline(pipeline);
    gpu::Device::Bindings bindings;
    bindings.textures[kDepthSlot] = request.depth;
    bindings.samplers[kDepthSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);
    constexpr std::array<float, 4> kTurn{1.0F, 0.0F, 0.0F, 1.0F};
    gpu.applyUniforms(kTurnBlock, std::as_bytes(std::span(kTurn)));
    for (std::size_t index = 0; index < slot.order.size(); ++index) {
        const std::shared_ptr<Anchor3D> anchor = slot.order[index].lock();
        const math::Vec3 local = request.viewMatrix.apply(*anchor->getWorldPoint());
        const math::Rect2D texel{static_cast<float>(index % kColumns), static_cast<float>(index / kColumns), 1.0F, 1.0F};
        gpu.applyViewport(texel);
        gpu.applyScissor(texel);
        const VisibilityBlock block{
            .anchor = {local.x, local.y, local.z, -local.z > 0.0F ? 1.0F : 0.0F},
            .occlusion = {anchor->getOptions().occlusionRadius, request.farDepth, kDepthTolerance, 0.0F},
            .reconstruction = request.reconstruction,
        };
        gpu.applyUniforms(kSettingsBlock, std::as_bytes(std::span(&block, 1)));
        gpu.draw(0, 3, 1);
    }

    request.composer.endPass();
    slot.reading = true;
    // clang-format off
    device.readTarget(slot.texels, [this, camera = &request.camera](const core::Result<graphics::Image>& image) {
        deliver(camera, image);
    }, reads.getLifetime());
    // clang-format on
}

// A texel without alpha holds no measure, such as on a device that draws nothing, and its anchor keeps the share it had. A read that fails measures again in the next frame, since nothing else would ask for it while the view stands still.
void AnchorProbes3D::deliver(const Camera3D* camera, const core::Result<graphics::Image>& image) {
    Slot* slot = findSlot(*camera);
    if (slot == nullptr) {
        return;
    }

    slot->reading = false;
    if (!image.isOk()) {
        slot->worldChanged = true;
        if (!failed) {
            core::Log::warning("The occlusion of 3D anchors could not be read back from the GPU, so they keep how much of them showed before until a later frame reads it. {}", image.getFailure().message);
        }

        failed = true;
        return;
    }

    failed = false;
    const std::span<const std::uint8_t> pixels = image.getValue().getPixels();
    for (std::size_t index = 0; index < slot->order.size(); ++index) {
        const std::shared_ptr<Anchor3D> anchor = slot->order[index].lock();
        const std::uint8_t alpha = pixels[index * 4 + 3];
        if (!anchor || alpha == 0) {
            continue;
        }

        anchor->setVisibility(static_cast<float>(pixels[index * 4]) / 255.0F);
    }
}

void AnchorProbes3D::forgetMeasures() {
    reads.restart();
    for (Slot& slot : slots) {
        slot.reading = false;
        slot.worldChanged = true;
    }
}

void AnchorProbes3D::prune() noexcept {
    std::erase_if(entries, [](const Entry& entry) { return entry.anchor.expired(); });
    std::erase_if(slots, [this](const Slot& slot) { return !slot.reading && !isNamed(slot); });
}

} // namespace haylen::graphics3d
