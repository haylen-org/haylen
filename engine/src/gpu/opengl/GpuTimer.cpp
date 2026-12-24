#include "gpu/opengl/GpuTimer.hpp"

namespace haylen::gpu::opengl {

GpuTimer::GpuTimer(Context& owner) : context(owner), gl(owner.gl), available(owner.gl.getFeatures().timerQuery), readsDisjoint(!owner.gl.isDesktop()) {}

GpuTimer::~GpuTimer() {
    if (context.isLost()) {
        return;
    }

    for (const Frame& frame : frames) {
        if (!frame.queries.empty()) {
            gl.deleteQueries(static_cast<Gl::Sizei>(frame.queries.size()), frame.queries.data());
        }
    }
}

void GpuTimer::beginFrame() {
    if (!available) {
        return;
    }

    collect();
    ++number;
    measuring = !frames[next].pending;
    if (measuring) {
        frames[next].used = 0;
        frames[next].number = number;
        frames[next].began = std::chrono::steady_clock::now();
        passTimes.beginFrame(next, number);
    }
}

void GpuTimer::beginPass(std::string_view label, bool compute) {
    if (!measuring) {
        return;
    }

    Frame& frame = frames[next];
    if (frame.used == frame.queries.size()) {
        Gl::Uint query = 0;
        gl.genQueries(1, &query);
        frame.queries.push_back(query);
    }

    static_cast<void>(passTimes.addPass(next, label, compute));
    gl.beginQuery(Gl::kTimeElapsed, frame.queries[frame.used]);
    running = true;
}

// The passes that a frame measured before it is skipped would add up to less than the frame took, so none of their times counts.
void GpuTimer::skipFrame() noexcept {
    measuring = false;
}

void GpuTimer::endPass() {
    if (!running) {
        return;
    }

    gl.endQuery(Gl::kTimeElapsed);
    running = false;
    ++frames[next].used;
}

void GpuTimer::endFrame() {
    if (!measuring || frames[next].used == 0) {
        return;
    }

    frames[next].pending = true;
    next = (next + 1) % kFrames;
    measuring = false;
}

// A disjoint event, such as a change of the clock of the GPU, makes the results of the queries that ran meanwhile meaningless, so their frame is dropped.
// A pass takes no longer than the time since its frame began. A driver that answers more measured nothing, such as llvmpipe, which answers the time since the machine started for the first pass of a context, and that frame is dropped too.
void GpuTimer::collect() {
    while (frames[oldest].pending) {
        Frame& frame = frames[oldest];
        for (std::size_t index = 0; index < frame.used; ++index) {
            Gl::Uint ready = 0;
            gl.getQueryObjectuiv(frame.queries[index], Gl::kQueryResultAvailable, &ready);
            if (ready == 0) {
                return;
            }
        }

        const double most = std::chrono::duration<double>(std::chrono::steady_clock::now() - frame.began).count();
        bool measured = true;
        Gl::Uint64 total = 0;
        durations.clear();
        for (std::size_t index = 0; index < frame.used; ++index) {
            Gl::Uint64 nanoseconds = 0;
            gl.getQueryObjectui64v(frame.queries[index], Gl::kQueryResult, &nanoseconds);
            total += nanoseconds;
            durations.push_back(static_cast<double>(nanoseconds) * 1e-9);
            measured = measured && durations.back() <= most;
        }

        Gl::Int disjoint = 0;
        if (readsDisjoint) {
            gl.getIntegerv(Gl::kGpuDisjoint, &disjoint);
        }

        if (disjoint == 0 && measured) {
            time = {.seconds = static_cast<double>(total) * 1e-9, .frame = frame.number};
            passTimes.finishFrame(oldest, durations);
        }

        frame.pending = false;
        oldest = (oldest + 1) % kFrames;
    }
}

} // namespace haylen::gpu::opengl
