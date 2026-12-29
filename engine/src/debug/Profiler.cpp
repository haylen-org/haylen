#include "haylen/debug/Profiler.hpp"

#include <algorithm>
#include <chrono>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::debug {

Profiler::Profiler(std::size_t historySize, Clock source) : clock(source ? std::move(source) : Clock(&getSteadySeconds)), history(historySize, 0.0F), intervals(historySize, 0.0F) {
    if (historySize == 0) {
        throw std::invalid_argument("A profiler needs room for at least one frame.");
    }
}

void Profiler::setClock(Clock value) {
    clock = value ? std::move(value) : Clock(&getSteadySeconds);
}

double Profiler::getSteadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Profiler::beginFrame(double shownSeconds) {
    currentCount = 0;
    open.clear();

    if (shownSeconds > 0.0) {
        intervals[nextInterval] = static_cast<float>(shownSeconds * 1000.0);
        nextInterval = (nextInterval + 1) % intervals.size();
        intervalCount = std::min(intervalCount + 1, intervals.size());
    }

    frameStart = clock();
    pausedSeconds = 0.0;
    inFrame = true;
}

void Profiler::pauseFrame() {
    pauseStart = clock();
}

void Profiler::resumeFrame() {
    pausedSeconds += clock() - pauseStart;
}

double Profiler::getElapsedSeconds() const {
    return inFrame ? clock() - frameStart - pausedSeconds : 0.0;
}

void Profiler::endFrame() {
    if (!inFrame) {
        throw std::logic_error("The \"endFrame\" call has no matching \"beginFrame\".");
    }

    // Scopes left open by an error close at the end of the frame, so one failure never skews the next frame.
    const double now = clock();
    endScopesTo(0);

    if (tracer) {
        tracer->record("frame", frameStart, now);
    }

    lastFrameMilliseconds = (now - frameStart - pausedSeconds) * 1000.0;
    history[next] = static_cast<float>(lastFrameMilliseconds);
    next = (next + 1) % history.size();
    recorded = std::min(recorded + 1, history.size());
    finished.swap(current);
    finishedCount = currentCount;
    currentCount = 0;
    inFrame = false;
}

void Profiler::beginScope(std::string_view name) {
    const int parent = open.empty() ? -1 : open.back().sample;
    int index = -1;
    for (std::size_t sample = 0; sample < currentCount; ++sample) {
        if (current[sample].parent == parent && current[sample].name == name) {
            index = static_cast<int>(sample);
            break;
        }
    }

    if (index < 0) {
        index = static_cast<int>(currentCount);
        if (currentCount == current.size()) {
            current.emplace_back();
        }

        ProfileSample& sample = current[currentCount];
        sample.name.assign(name);
        sample.milliseconds = 0.0;
        sample.calls = 0;
        sample.depth = static_cast<int>(open.size());
        sample.parent = parent;
        ++currentCount;
    }

    ++current[static_cast<std::size_t>(index)].calls;
    open.push_back({.sample = index, .start = clock()});
}

std::string_view Profiler::getScopeName() const noexcept {
    for (auto scope = open.rbegin(); scope != open.rend(); ++scope) {
        if (!scope->script) {
            return current[static_cast<std::size_t>(scope->sample)].name;
        }
    }
    return {};
}

void Profiler::beginScriptScope(std::string_view name) {
    beginScope(name);
    open.back().script = true;
}

void Profiler::endScriptScope() {
    if (open.empty() || !open.back().script) {
        throw std::logic_error("A profiler scope was closed without being opened.");
    }

    endScope();
}

void Profiler::endScope() {
    if (open.empty()) {
        throw std::logic_error("A profiler scope was closed without being opened.");
    }

    const OpenScope scope = open.back();
    open.pop_back();
    const double end = clock();
    ProfileSample& sample = current[static_cast<std::size_t>(scope.sample)];
    sample.milliseconds += (end - scope.start) * 1000.0;

    if (tracer) {
        tracer->record(sample.name, scope.start, end);
    }

    sinks.emit(Zone{.name = sample.name, .depth = static_cast<std::uint32_t>(open.size()), .start = scope.start, .seconds = end - scope.start});
}

core::Connection Profiler::addSink(std::function<void(const Zone&)> sink, core::Lifetime owner) {
    return sinks.connect(std::move(sink), {.priority = 0, .once = false, .owner = std::move(owner), .queue = nullptr});
}

void Profiler::endScopesTo(std::size_t depth) noexcept {
    while (open.size() > depth) {
        endScope();
    }
}

// The ring of the history fills from its start, so its first entries are the recorded ones in some order, which a sum ignores.
double Profiler::getAverageFrameMilliseconds() const noexcept {
    if (recorded == 0) {
        return 0.0;
    }

    return std::accumulate(history.begin(), history.begin() + static_cast<std::ptrdiff_t>(recorded), 0.0) / static_cast<double>(recorded);
}

double Profiler::getFramesPerSecond() const noexcept {
    const double total = std::accumulate(intervals.begin(), intervals.begin() + static_cast<std::ptrdiff_t>(intervalCount), 0.0);
    return total > 0.0 ? 1000.0 * static_cast<double>(intervalCount) / total : 0.0;
}

// The vector takes the room of the whole history at once, so it never grows again while the history fills.
void Profiler::readFrameHistory(std::vector<float>& frames) const {
    frames.reserve(history.size());
    frames.resize(recorded);
    const std::size_t first = (next + history.size() - recorded) % history.size();
    for (std::size_t index = 0; index < recorded; ++index) {
        frames[index] = history[(first + index) % history.size()];
    }
}

} // namespace haylen::debug
