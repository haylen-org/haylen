#include "3d/graphics/QualityChanges3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "3d/graphics/ViewReadiness3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::graphics3d {

// Another filter of the shadows takes other variants of the surfaces and the casters, so each view that the app draws with shadows while the change waits prepares once for every set of programs, and a view of the app that comes later joins them. The captures, the picks, the faces of the probes and the cells wait for their pipelines on their own.
void QualityChanges3D::prepareQuality() {
    if (!shared.qualityChange || shared.qualityChange->value.shadows.filter == shared.quality.shadows.filter) {
        return;
    }

    shared.qualityChange->collected = true;
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        const ViewState3D& view = shared.views[index];
        const bool second = view.partner && view.leader == *view.partner;
        if (view.capture != 0 || view.probeFace || view.impostor || view.cells || second || !shared.views[view.leader].shadows.hasTiles()) {
            continue;
        }

        const std::uint64_t sight = ViewState3D::fold(ViewState3D::getSightCamera(view).layers, view.eyeLayer == 0 ? 1U : 0U);
        const std::uint64_t programs = ViewState3D::fold(ViewState3D::fold(viewCulling.foldPrograms(view), sight), std::hash<const RenderWorld3D*>{}(view.world.get()));
        if (std::ranges::find(shared.qualityChange->programs, programs) != shared.qualityChange->programs.end()) {
            continue;
        }

        shared.qualityChange->programs.push_back(programs);
        viewPreparations.addQualityJob(view);
    }
}

// A change takes effect before the app draws the views of the frame, which take their size from it, once a frame named the views that it prepares and none of them is left. The state holds no change while the callback runs, which may ask for another one.
void QualityChanges3D::finishQualityChange() {
    if (!shared.qualityChange) {
        return;
    }

    const bool ended = shared.qualityChange->owner.isEnded();
    const bool prepared = shared.qualityChange->collected && std::ranges::none_of(viewPreparations.getPreparations(), &ViewReadiness3D::PreparationJob::forQuality);
    if (!ended && !prepared && shared.qualityChange->value.shadows.filter != shared.quality.shadows.filter) {
        return;
    }

    const RendererState3D::QualityChange change = *std::exchange(shared.qualityChange, std::nullopt);
    viewPreparations.dropQualityJobs();
    if (ended) {
        return;
    }

    shared.quality = change.value;
    shadowMaps.resizeAgain();
    ++shared.qualityVersion;
    startAdaptation();
    if (change.done) {
        change.done(true);
    }
}

// The quality of now takes its options of the adaptation along, which a quality with the same ones goes on with.
void QualityChanges3D::startAdaptation() {
    qualityController.start(shared.quality.adaptive);
    takeAdaptation();
    if (qualityController.isRunning() && !shared.device.getGpu().getCapabilities().gpuTiming && !untimedNoted) {
        untimedNoted = true;
        core::Log::info("This device does not measure the time that the GPU takes for a frame, so the adaptive quality of 3D follows the heat and the power saving of the device alone.");
    }
}

// The log names each kind of step once as it comes, and not every scale of the views.
void QualityChanges3D::takeAdaptation() {
    const QualityAdaptation3D before = std::exchange(shared.adaptation, qualityController.getAdaptation());
    if (before.step == shared.adaptation.step && before.reason == shared.adaptation.reason) {
        return;
    }

    if (shared.adaptation.step == QualityAdaptation3D::Step::None) {
        core::Log::info("The 3D views draw the whole quality of the app again.");
        return;
    }

    std::string_view step = "the views draw fewer pixels";
    if (shared.adaptation.step == QualityAdaptation3D::Step::Clouds) {
        step = "the views march through the clouds in half the steps";
    } else if (shared.adaptation.step == QualityAdaptation3D::Step::ReflectionProbes) {
        step = "the reflection probes draw one face in a frame";
    } else if (shared.adaptation.step == QualityAdaptation3D::Step::LocalShadows) {
        step = "the shadows of spot and point lights take half their texels on a side";
    } else if (shared.adaptation.step == QualityAdaptation3D::Step::SunShadows) {
        step = "the shadows of directional lights take half their texels on a side";
    }

    std::string_view reason = "the GPU takes longer for a frame than its budget";
    if (shared.adaptation.reason == QualityAdaptation3D::Reason::Thermal) {
        reason = "the device is hot";
    } else if (shared.adaptation.reason == QualityAdaptation3D::Reason::PowerSaving) {
        reason = "the device saves power";
    }

    core::Log::info("The adaptive quality of 3D is down to the step where {}, since {}.", step, reason);
}

// What the views of the frame drew by the values of the quality, which tells the next frame the steps that would save something. A tile of the smallest side has no texels to give.
void QualityChanges3D::noteUses() noexcept {
    qualityUses = {.reflectionProbes = shared.quality.reflectionProbes.facesPerFrame > 1 && reflectionProbes.isFollowingQuality()};
    const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        const ViewState3D& view = shared.views[index];
        qualityUses.clouds = qualityUses.clouds || (view.marchesClouds && view.capture == 0);
        qualityUses.sunShadows = qualityUses.sunShadows || view.shadows.sunFollows;
        for (const ShadowPlanner3D::Request& request : view.shadows.requests) {
            const ShadowCache3D::Entry* entry = request.entry ? &entries[shadowCache.getPlaced(*request.entry)] : nullptr;
            const bool gives = entry != nullptr && !entry->light.shadowMapSize && (entry->share < 1.0F || entry->size > planner.getMinTileSize());
            qualityUses.localShadows = qualityUses.localShadows || gives;
        }
    }
}

std::optional<QualityAdaptation3D> QualityChanges3D::getQualityAdaptation() const {
    if (!qualityController.isRunning()) {
        return std::nullopt;
    }

    QualityAdaptation3D adaptation = shared.adaptation;
    adaptation.facesPerFrame = std::min(adaptation.facesPerFrame, shared.quality.reflectionProbes.facesPerFrame);
    adaptation.measured = shared.device.getGpu().getCapabilities().gpuTiming;
    return adaptation;
}

void QualityChanges3D::setHeat(platform::ThermalState thermal, bool powerSaving) noexcept {
    qualityController.setHeat(thermal, powerSaving);
}

void QualityChanges3D::setGpuTime(const std::optional<gpu::Device::GpuFrameTime>& time, double interval) {
    shared.gpuTime = time;
    shared.frameInterval = interval;
    if (time) {
        qualityController.addFrame(*time, interval, qualityUses);
    } else if (!shared.device.getGpu().getCapabilities().gpuTiming) {
        qualityController.followHeat();
    }

    takeAdaptation();
}

} // namespace haylen::graphics3d
