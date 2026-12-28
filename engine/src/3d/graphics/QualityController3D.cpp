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
    heatShare = 1.0;
    ceiling = 0;
    forgetFailures();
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

void QualityController3D::addFrame(const gpu::Device::GpuFrameTime& time, double interval, double passed, const Uses& uses) noexcept {
    if (!options) {
        return;
    }

    lateGap = passed > interval * kLateShare ? 0 : lateGap + 1;
    lateFrames = lateGap == 0 ? lateFrames + 1 : lateFrames;
    passedSeconds += std::min(passed, interval * kLongestFrame);
    if (time.frame == heardFrame) {
        return;
    }

    // The device that replaces a lost one counts its frames from the start, and every one of them draws at the step of now.
    if (time.frame < heardFrame) {
        staleFrame = 0;
        smoothSeconds = 0.0;
        endStreak();
    }

    heardFrame = time.frame;
    if (heardFrame <= staleFrame) {
        endStreak();
        return;
    }

    const double share = std::min(getThermalShare(), getPowerShare());
    if (options->budget) {
        followBudget(time.seconds / (static_cast<double>(*options->budget) * share), uses);
    } else {
        followShare(share, uses);
        followPace(time.seconds, interval, uses);
    }
}

void QualityController3D::endStreak() noexcept {
    slowFrames = 0;
    lateFrames = 0;
    busySeconds = 0.0;
    passedSeconds = 0.0;
}

void QualityController3D::followBudget(double load, const Uses& uses) noexcept {
    // The least load of the slow frames tells what every one of them needed, so a spike among them never takes more steps.
    leastLoad = slowFrames > 0 ? std::min(leastLoad, load) : load;
    slowFrames = load > 1.0 ? slowFrames + 1 : 0;
    if (slowFrames >= kSlowFrames) {
        const std::size_t lower = findLower(level, leastLoad, uses);
        if (lower != level) {
            waitFrames = trialFrames > 0 ? std::min(waitFrames * 2, kMostFastFrames) : waitFrames;
            trialFrames = 0;
            move(lower, leastLoad * std::min(getThermalShare(), getPowerShare()) > 1.0 ? QualityAdaptation3D::Reason::GpuTime : getHeatReason());
            return;
        }
    }

    // A step given back that fits through its trial makes the next one come as soon as the first.
    if (trialFrames > 0) {
        --trialFrames;
        waitFrames = trialFrames == 0 ? kFastFrames : waitFrames;
    }

    const std::size_t next = findNext(uses);
    fastFrames = next != level && hasRoom(next, load, uses) ? fastFrames + 1 : 0;
    if (fastFrames >= waitFrames) {
        trialFrames = kTrialFrames;
        move(next, reason);
    }
}

// The time of a GPU that follows the pace with its clock tells no room, so slow frames that come in time take no step, and a step goes back for a try while the frames fit. The step before a try that did not fit is known to fit, and a size that failed waits long for its next try, while the smaller ones come back soon.
void QualityController3D::followPace(double seconds, double interval, const Uses& uses) noexcept {
    if (uses.world != world) {
        world = uses.world;
        forgetFailures();
    }

    restFrames = std::min(restFrames + 1, kMostRetryFrames);
    smoothSeconds = smoothSeconds > 0.0 ? smoothSeconds + (seconds - smoothSeconds) / kSmoothFrames : seconds;
    const bool fits = smoothSeconds <= interval * kFullShare;
    if (fits || lateGap > kLateGap) {
        endStreak();
    } else {
        busySeconds += seconds;
        ++slowFrames;
    }

    const double budget = interval * kBudgetShare;
    const bool late = lateFrames >= kLateLimit && busySeconds >= passedSeconds * kBusyShare;
    if (slowFrames >= kSlowFrames && late) {
        const double load = busySeconds / static_cast<double>(slowFrames) / budget;
        const std::size_t fitting = findLower(level, load * kAim / kPacedAim, uses);
        const std::size_t lower = trialFrames > 0 ? std::min(fitting, triedFrom) : fitting;
        if (lower != level) {
            retryFrames = failedLevel ? std::min(retryFrames * 2, kMostRetryFrames) : kRetryFrames;
            failedLevel = level;
            restFrames = 0;
            trialFrames = 0;
            move(lower, QualityAdaptation3D::Reason::GpuTime);
            return;
        }
    }

    if (failedLevel && level <= *failedLevel && restFrames >= retryFrames) {
        forgetFailures();
    }

    trialFrames = trialFrames > 0 && fits ? trialFrames - 1 : trialFrames;
    const std::size_t next = findNext(uses);
    fastFrames = fits && next != level && next >= ceiling ? fastFrames + 1 : 0;

    // A larger size that fits even at the clock of now needs no long rest.
    const bool failed = failedLevel && next <= *failedLevel;
    const bool rested = !failed || restFrames >= retryFrames || (getScale(next) > getScale(level) && hasRoom(next, smoothSeconds / budget, uses));
    if (fastFrames >= kFastFrames && rested) {
        trialFrames = kTrialFrames;
        triedFrom = level;
        restFrames = failed ? 0 : restFrames;
        move(next, reason);
    }
}

void QualityController3D::forgetFailures() noexcept {
    failedLevel.reset();
    retryFrames = kRetryFrames;
}

void QualityController3D::followShare(double share, const Uses& uses) noexcept {
    if (share == heatShare) {
        return;
    }

    coolLevel = heatShare == 1.0 ? level : coolLevel;
    heatShare = share;
    ceiling = share < 1.0 ? findLower(coolLevel, kAim / share, uses) : 0;
    trialFrames = 0;
    forgetFailures();
    if (ceiling > level) {
        move(ceiling, getHeatReason());
    }
}

// The level after the last scale that the load asks for, or after the next step of another kind that changes something.
std::size_t QualityController3D::findLower(std::size_t from, double load, const Uses& uses) const noexcept {
    const double wanted = static_cast<double>(getScale(from)) * std::sqrt(kAim / load);
    std::size_t lower = from;
    for (std::size_t index = from; index < ladder.size(); ++index) {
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
        return lower != from ? lower : index + 1;
    }

    return lower;
}

// The level above, which takes the steps under it and over it that change nothing along.
std::size_t QualityController3D::findNext(const Uses& uses) const noexcept {
    std::size_t last = level;
    while (last > 0 && !isUsed(ladder[last - 1], uses)) {
        --last;
    }

    if (last == 0) {
        return 0;
    }

    std::size_t next = last - 1;
    while (next > 0 && !isUsed(ladder[next - 1], uses)) {
        --next;
    }

    return next;
}

// Whether the budget leaves room for a level above, which steps that change nothing always have. A larger scale fits when the budget holds the whole time of the frame grown by its pixels, although a part of that time, such as the shadows, stays the same.
bool QualityController3D::hasRoom(std::size_t next, double load, const Uses& uses) const noexcept {
    const bool changes = std::any_of(ladder.begin() + static_cast<std::ptrdiff_t>(next), ladder.begin() + static_cast<std::ptrdiff_t>(level), [&uses](const Rung& rung) { return isUsed(rung, uses); });
    if (!changes) {
        return true;
    }

    const double growth = static_cast<double>(getScale(next)) / static_cast<double>(getScale(level));
    return growth > 1.0 ? load * growth * growth < kAim : load < kRoomyLoad;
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
    fastFrames = 0;
    smoothSeconds = 0.0;
    endStreak();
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
