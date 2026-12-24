#include "3d/graphics/QualityController3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/3d/lighting/ReflectionProbe3D.hpp"

namespace haylen::graphics3d {

void QualityController3D::start(const std::optional<Quality3D::Adaptive>& value) {
    if (options == value) {
        return;
    }

    options = value;
    ladder.clear();
    if (options) {
        const float first = std::max(kFirstScale, options->minimumScale);
        addScales(1.0F, first);
        if (options->clouds) {
            ladder.push_back({.step = QualityAdaptation3D::Step::Clouds});
        }

        if (options->probes) {
            ladder.push_back({.step = QualityAdaptation3D::Step::ReflectionProbes});
        }

        if (options->shadows) {
            ladder.push_back({.step = QualityAdaptation3D::Step::LocalShadows});
            ladder.push_back({.step = QualityAdaptation3D::Step::SunShadows});
        }

        addScales(first, options->minimumScale);
    }

    waitFrames = kFastFrames;
    trialFrames = 0;
    move(0, QualityAdaptation3D::Reason::None);
}

// The scales between two ends, without the first one and with the last one, which may lie between two whole steps.
void QualityController3D::addScales(float from, float to) {
    if (!options->resolution || to >= from) {
        return;
    }

    for (int count = static_cast<int>(std::ceil(from / kStep - 0.01F)) - 1; static_cast<float>(count) * kStep > to + kStep * 0.5F; --count) {
        ladder.push_back({.scale = static_cast<float>(count) * kStep});
    }

    ladder.push_back({.scale = to});
}

void QualityController3D::setHeat(platform::ThermalState state, bool saving) noexcept {
    thermal = state;
    powerSaving = saving;
}

double QualityController3D::getThermalShare() const noexcept {
    if (!options->thermal) {
        return 1.0;
    }

    if (thermal == platform::ThermalState::Critical) {
        return kCriticalShare;
    }

    return thermal == platform::ThermalState::Serious ? kSeriousShare : 1.0;
}

double QualityController3D::getPowerShare() const noexcept {
    return options->powerSaving && powerSaving ? kPowerSavingShare : 1.0;
}

QualityAdaptation3D::Reason QualityController3D::getHeatReason() const noexcept {
    return getThermalShare() <= getPowerShare() ? QualityAdaptation3D::Reason::Thermal : QualityAdaptation3D::Reason::PowerSaving;
}

void QualityController3D::addFrame(const gpu::Device::GpuFrameTime& time, double interval, const Uses& uses) noexcept {
    if (!options || time.frame == heardFrame) {
        return;
    }

    // The device that replaces a lost one counts its frames from the start, and every one of them draws at the step of now.
    if (time.frame < heardFrame) {
        staleFrame = 0;
    }

    heardFrame = time.frame;
    if (heardFrame <= staleFrame) {
        return;
    }

    const double budget = options->budget ? static_cast<double>(*options->budget) : interval * kBudgetShare;
    const double share = std::min(getThermalShare(), getPowerShare());
    const double load = time.seconds / (budget * share);

    // The least load of the slow frames tells what every one of them needed, so a spike among them never takes more steps.
    leastLoad = slowFrames > 0 ? std::min(leastLoad, load) : load;
    slowFrames = load > 1.0 ? slowFrames + 1 : 0;
    if (slowFrames >= kSlowFrames) {
        const std::size_t lower = findLower(leastLoad, uses);
        if (lower != level) {
            waitFrames = trialFrames > 0 ? std::min(waitFrames * 2, kMostFastFrames) : waitFrames;
            trialFrames = 0;
            move(lower, leastLoad * share > 1.0 ? QualityAdaptation3D::Reason::GpuTime : getHeatReason());
            return;
        }
    }

    // A step given back that fits through its trial makes the next one come as soon as the first.
    if (trialFrames > 0) {
        --trialFrames;
        waitFrames = trialFrames == 0 ? kFastFrames : waitFrames;
    }

    const std::size_t higher = findHigher(load, uses);
    fastFrames = higher != level ? fastFrames + 1 : 0;
    if (fastFrames >= waitFrames) {
        trialFrames = kTrialFrames;
        move(higher, reason);
    }
}

// The level after the last scale that the load asks for, or after the next step of another kind that changes something.
std::size_t QualityController3D::findLower(double load, const Uses& uses) const noexcept {
    const double wanted = static_cast<double>(getScale(level)) * std::sqrt(kAim / load);
    std::size_t lower = level;
    for (std::size_t index = level; index < ladder.size(); ++index) {
        const Rung& rung = ladder[index];
        if (rung.step == QualityAdaptation3D::Step::Resolution) {
            lower = index + 1;
            if (static_cast<double>(rung.scale) <= wanted) {
                return lower;
            }

            continue;
        }

        if (!isUsed(rung, uses)) {
            continue;
        }

        // The frames tell what the smaller views saved before a step of another kind follows.
        return lower != level ? lower : index + 1;
    }

    return lower;
}

// The level above once the frames leave room for it, which takes the steps under it and over it that change nothing along. A larger scale fits when the budget holds the whole time of the frame grown by its pixels, although a part of that time, such as the shadows, stays the same.
std::size_t QualityController3D::findHigher(double load, const Uses& uses) const noexcept {
    std::size_t last = level;
    while (last > 0 && !isUsed(ladder[last - 1], uses)) {
        --last;
    }

    if (last == 0) {
        return 0;
    }

    std::size_t higher = last - 1;
    while (higher > 0 && !isUsed(ladder[higher - 1], uses)) {
        --higher;
    }

    if (ladder[last - 1].step != QualityAdaptation3D::Step::Resolution) {
        return load < kRoomyLoad ? higher : level;
    }

    const double growth = static_cast<double>(getScale(higher)) / static_cast<double>(getScale(last));
    return load * growth * growth < kAim ? higher : level;
}

// A device that does not measure its frames takes the steps up to those of the shadows while it is hot or saves power, and every step once it is critical.
void QualityController3D::followHeat() noexcept {
    if (!options) {
        return;
    }

    std::size_t wanted = 0;
    if (getThermalShare() == kCriticalShare) {
        wanted = ladder.size();
    } else if (std::min(getThermalShare(), getPowerShare()) < 1.0) {
        while (wanted < ladder.size() && ladder[wanted].step != QualityAdaptation3D::Step::LocalShadows && ladder[wanted].scale >= std::max(kFirstScale, options->minimumScale)) {
            ++wanted;
        }
    }

    if (wanted != level) {
        move(wanted, getHeatReason());
    }
}

bool QualityController3D::isUsed(const Rung& rung, const Uses& uses) noexcept {
    switch (rung.step) {
    case QualityAdaptation3D::Step::Clouds:
        return uses.clouds;
    case QualityAdaptation3D::Step::ReflectionProbes:
        return uses.reflectionProbes;
    case QualityAdaptation3D::Step::LocalShadows:
        return uses.localShadows;
    case QualityAdaptation3D::Step::SunShadows:
        return uses.sunShadows;
    case QualityAdaptation3D::Step::None:
    case QualityAdaptation3D::Step::Resolution:
        break;
    }

    return true;
}

float QualityController3D::getScale(std::size_t at) const noexcept {
    for (std::size_t index = at; index > 0; --index) {
        if (ladder[index - 1].step == QualityAdaptation3D::Step::Resolution) {
            return ladder[index - 1].scale;
        }
    }

    return 1.0F;
}

void QualityController3D::move(std::size_t value, QualityAdaptation3D::Reason cause) noexcept {
    if (value != level) {
        staleFrame = heardFrame + kLateFrames;
    }

    level = value;
    reason = level > 0 ? cause : QualityAdaptation3D::Reason::None;
    slowFrames = 0;
    fastFrames = 0;
}

QualityAdaptation3D QualityController3D::getAdaptation() const noexcept {
    QualityAdaptation3D adaptation{.reason = reason, .resolutionScale = getScale(level), .facesPerFrame = lighting3d::ReflectionProbe3D::kMaxFacesPerFrame};
    for (std::size_t index = 0; index < level; ++index) {
        adaptation.step = ladder[index].step;
        switch (ladder[index].step) {
        case QualityAdaptation3D::Step::Clouds:
            adaptation.cloudStepScale = 0.5F;
            break;
        case QualityAdaptation3D::Step::ReflectionProbes:
            adaptation.facesPerFrame = 1;
            break;
        case QualityAdaptation3D::Step::LocalShadows:
            adaptation.localShadowScale = 0.5F;
            break;
        case QualityAdaptation3D::Step::SunShadows:
            adaptation.sunShadowScale = 0.5F;
            break;
        case QualityAdaptation3D::Step::None:
        case QualityAdaptation3D::Step::Resolution:
            break;
        }
    }

    return adaptation;
}

} // namespace haylen::graphics3d
