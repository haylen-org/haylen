#include "3d/graphics/QualityController3D.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <span>
#include <utility>

#include "haylen/3d/lighting/ReflectionProbe3D.hpp"

namespace haylen::graphics3d {

void QualityController3D::start(const std::optional<Quality3D::Adaptive>& value, Start from) {
    const Growth before = std::exchange(growth, value && from == Start::Density ? Growth::Waiting : Growth::None);
    if (options == value && before == growth) {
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
    trialWindows = 0;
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
    followWorld(uses);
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

void QualityController3D::followWorld(const Uses& uses) noexcept {
    if (uses.world != world) {
        world = uses.world;
        const double kept = heldPace <= bestPace * kLatePace ? heldPace : 0.0;
        forgetFailures();
        heldPace = kept;
    }
}

void QualityController3D::forgetFailures() noexcept {
    failedLevel.reset();
    retryFrames = kRetryFrames;
    retryWindows = kRetryWindows;
    fallenFrom.reset();
    heldPace = 0.0;
}

void QualityController3D::addPace(const Pace& pace, const Uses& uses) noexcept {
    if (!options) {
        return;
    }

    if (growth == Growth::Waiting) {
        growth = Growth::Growing;
        move(findDensityLevel(pace.density), QualityAdaptation3D::Reason::Pace);
    }

    followWorld(uses);
    followShare(std::min(getThermalShare(), getPowerShare()), uses);

    // A frame without time is the first one after the app stood still.
    if (pace.passed <= 0.0) {
        return;
    }

    if (settleFrames > 0) {
        settledSeconds += pace.passed;
        settleFrames = settledSeconds >= kSettleSeconds ? 0 : settleFrames - 1;
        return;
    }

    paceSeconds[paceCount] = pace.passed;
    ++paceCount;
    windowSeconds += pace.passed;
    windowWork += pace.work;
    if (paceCount < kPaceFrames && (windowSeconds < kPaceSeconds || paceCount < kLeastPaceFrames)) {
        return;
    }

    const double busy = windowWork / windowSeconds;
    followWindow(takePace(), busy, pace.interval, uses);
}

double QualityController3D::takePace() noexcept {
    const std::span<double> frames = std::span(paceSeconds).first(paceCount);
    std::ranges::sort(frames);

    const std::size_t kept = paceCount - (paceCount + 9) / 10;
    const double pace = std::accumulate(frames.begin(), frames.begin() + static_cast<std::ptrdiff_t>(kept), 0.0) / static_cast<double>(kept);
    paceCount = 0;
    windowSeconds = 0.0;
    windowWork = 0.0;
    return pace;
}

void QualityController3D::followWindow(double pace, double busy, double interval, const Uses& uses) noexcept {
    bestPace = bestPace > 0.0 ? std::min(bestPace, pace) : pace;

    // A pace that got better than the one that nothing could change is the one to hold from now on.
    if (pace < heldPace * kBetterPace) {
        heldPace = pace > interval * kLatePace ? pace : 0.0;
    }

    const double expected = std::max(interval, heldPace);
    restWindows = std::min(restWindows + 1, kMostRetryWindows);
    if (pace <= expected * kLatePace) {
        growInTime(uses);
    } else {
        shrinkLate(pace, busy, expected, uses);
    }
}

// Frames in time do not tell how much room is left, so the views grow one step at a time, and a step that makes the frames late goes back at once.
void QualityController3D::growInTime(const Uses& uses) noexcept {
    lateWindows = 0;
    fallenFrom.reset();
    if (trialWindows > 0) {
        --trialWindows;
        return;
    }

    if (failedLevel && level <= *failedLevel && restWindows >= retryWindows) {
        failedLevel.reset();
        retryWindows = kRetryWindows;
    }

    const std::size_t next = findNext(uses);
    fastWindows = next != level && next >= ceiling ? fastWindows + 1 : 0;
    const bool rested = !failedLevel || next > *failedLevel || restWindows >= retryWindows;
    if (fastWindows >= kFastWindows && rested) {
        triedFrom = level;
        restWindows = failedLevel ? 0 : restWindows;
        move(next, reason);
        trialWindows = kTrialWindows;
    }
}

void QualityController3D::shrinkLate(double pace, double busy, double interval, const Uses& uses) noexcept {
    fastWindows = 0;
    ++lateWindows;
    if (trialWindows > 0) {
        growth = Growth::None;
        trialWindows = 0;
        noteFailure();
        move(triedFrom, QualityAdaptation3D::Reason::Pace);
        return;
    }

    if (!fallenFrom && lateWindows < (busy >= kWorkShare ? kBusyWindows : kLateWindows)) {
        return;
    }

    growth = Growth::None;
    if (!fallenFrom) {
        fallenFrom = level;
        fallenPace = pace;
        noteFailure();
    }

    const std::size_t lower = findLower(level, std::max(pace / interval - 1.0, kLeastLoad), uses);
    if (lower != level) {
        failedLevel = level;
        move(lower, QualityAdaptation3D::Reason::Pace);
        return;
    }

    // Even the smallest views came as late as the ones before the fall, so something else than their pixels holds the frames back.
    if (fallenPace < kLongestPace && pace > fallenPace * kBetterPace) {
        const std::size_t whole = std::max(*fallenFrom, ceiling);
        forgetFailures();
        heldPace = pace;
        move(whole, whole == ceiling && ceiling > 0 ? getHeatReason() : QualityAdaptation3D::Reason::Pace);
    }
}

void QualityController3D::noteFailure() noexcept {
    retryWindows = failedLevel ? std::min(retryWindows * 2, kMostRetryWindows) : kRetryWindows;
    failedLevel = level;
    restWindows = 0;
}

std::size_t QualityController3D::findDensityLevel(float density) const noexcept {
    const float wanted = kStartDensity / std::max(density, kStartDensity);
    std::size_t found = 0;
    for (std::size_t index = 0; index < ladder.size() && getScale(found) > wanted; ++index) {
        found = index + 1;
    }

    return found;
}

void QualityController3D::followShare(double share, const Uses& uses) noexcept {
    if (share == heatShare) {
        return;
    }

    coolLevel = heatShare == 1.0 ? level : coolLevel;
    heatShare = share;
    ceiling = share < 1.0 ? findLower(coolLevel, kAim / share, uses) : 0;
    trialFrames = 0;
    trialWindows = 0;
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

    const double enlargement = static_cast<double>(getScale(next)) / static_cast<double>(getScale(level));
    return enlargement > 1.0 ? load * enlargement * enlargement < kAim : load < kRoomyLoad;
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
    paceCount = 0;
    windowSeconds = 0.0;
    windowWork = 0.0;
    settleFrames = kSettleFrames;
    settledSeconds = 0.0;
    lateWindows = 0;
    fastWindows = 0;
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
