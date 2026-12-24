#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace haylen::debug {

// Records spans of time from any thread into a bounded buffer and writes them in the trace event JSON format that the profilers of browsers and trace viewers open, with one lane per thread. The profiler records its scopes and frames into it on the frame thread, the job system records the jobs of its workers, the debug plugin records how long the GPU took for each frame and for each pass where the GPU device measures them, and every `TraceSpan` records into the recorder of its thread, such as the reads of the package and the decodes of assets. A job and a trace span begin their span when they start, so a trace written while one still runs, such as a job that already handed its result to the app, holds it as a span that has not ended yet. Recording stops taking spans once the buffer is full, and counts the spans it dropped.
class TraceRecorder final {
  public:
    static constexpr std::size_t kDefaultCapacity = 262144;

    // What `begin` returns once the buffer is full, which `end` ignores.
    static constexpr std::size_t kNoSpan = std::numeric_limits<std::size_t>::max();

    // A span in microseconds since the recorder started, on the lane of a thread, or on the lane of the GPU, which stays open from its `begin` until its `end`.
    struct Span {
        std::uint32_t name = 0;
        std::uint32_t lane = 0;
        double start = 0.0;
        double duration = 0.0;
        bool open = false;
    };

    explicit TraceRecorder(std::size_t spanCount = kDefaultCapacity);

    // Records a span of the calling thread between two times of `now`.
    void record(std::string_view name, double startSeconds, double endSeconds);

    // Begins a span of the calling thread now, and returns it for `end`, or `kNoSpan` once the buffer is full.
    [[nodiscard]] std::size_t begin(std::string_view name);

    // Ends a span that `begin` returned now, from any thread.
    void end(std::size_t span);

    // Records a span on the lane of the GPU, which ends at the time the GPU reported it.
    void recordGpu(std::string_view name, double endSeconds, double durationSeconds);

    // Records a span on a lane of its own for the passes of the GPU, which the first one opens.
    void recordGpuPass(std::string_view name, double endSeconds, double durationSeconds);

    // Names the lane of the calling thread, such as `frame`, which every span of the thread shows under.
    void nameThread(std::string_view name);

    // The recorder that the trace spans of the calling thread record into, or null. A trace sets it on the frame thread, and the job system on a worker while it runs a job of the trace.
    [[nodiscard]] static TraceRecorder* getThreadRecorder() noexcept {
        return threadRecorder;
    }
    static void setThreadRecorder(TraceRecorder* value) noexcept {
        threadRecorder = value;
    }

    // The seconds of the steady clock that every span measures with.
    [[nodiscard]] static double now() noexcept;

    [[nodiscard]] std::size_t size() const;
    [[nodiscard]] std::size_t getDropped() const;

    // Writes the spans as `{"traceEvents": [...], "displayTimeUnit": "ms", "otherData": {"dropped": 0}}` with the count of the spans it dropped, with a complete event of phase `X` for each span that ended, a begin event of phase `B` for each span that is still open, which trace viewers draw up to the end of the trace, and the names of the lanes as metadata events.
    [[nodiscard]] std::string toJson() const;

  private:
    struct NameHash {
        using is_transparent = void;
        [[nodiscard]] std::size_t operator()(std::string_view value) const noexcept {
            return std::hash<std::string_view>{}(value);
        }
    };

    static constexpr std::uint32_t kGpuLane = 0;
    static inline thread_local TraceRecorder* threadRecorder = nullptr;

    [[nodiscard]] std::uint32_t intern(std::string_view name);
    [[nodiscard]] std::uint32_t laneOfThisThread();
    std::size_t append(std::string_view name, std::uint32_t lane, double startSeconds, double durationSeconds, bool open);

    mutable std::mutex mutex;
    std::vector<Span> spans;
    std::vector<std::string> names;
    std::unordered_map<std::string, std::uint32_t, NameHash, std::equal_to<>> nameIndices;
    std::vector<std::thread::id> threads;
    std::vector<std::string> laneNames;
    std::optional<std::uint32_t> passLane;
    std::size_t capacity;
    std::size_t dropped = 0;
    double origin;
};

} // namespace haylen::debug
