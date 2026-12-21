#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

namespace haylen::platform::server {

// What the dedicated server measures of its ticks and its state, which its health checks and its metrics answer: `/health` while the process runs, `/ready` once the app plays and until it stops, and `/metrics` in the text format of Prometheus.
class Metrics final {
  public:
    struct Answer {
        int status = 200;
        std::string_view contentType;
        std::string body;
    };

    static constexpr std::string_view kTextType = "text/plain; charset=utf-8";
    static constexpr std::string_view kMetricsType = "text/plain; version=0.0.4; charset=utf-8";

    explicit Metrics(std::chrono::steady_clock::time_point started) noexcept : start(started) {}

    // Counts a tick that took the duration, which ended after its time when it is late.
    void recordTick(std::chrono::nanoseconds duration, bool late) noexcept;

    // Counts the ticks that the server dropped after it fell too far behind.
    void addSkipped(std::int64_t count) noexcept {
        skippedTicks += count;
    }

    void setTickRate(int value) noexcept {
        tickRate = value;
    }
    void setPlaying(bool value) noexcept {
        playing = value;
    }
    void setStopping() noexcept {
        stopping = true;
    }

    [[nodiscard]] bool isReady() const noexcept {
        return playing && !stopping;
    }

    // The answer to a request of the path at the time.
    [[nodiscard]] Answer answer(std::string_view path, std::chrono::steady_clock::time_point now) const;

  private:
    [[nodiscard]] std::string render(std::chrono::steady_clock::time_point now) const;

    std::chrono::steady_clock::time_point start;
    std::int64_t ticks = 0;
    std::int64_t lateTicks = 0;
    std::int64_t skippedTicks = 0;
    double lastTickSeconds = 0.0;
    double longestTickSeconds = 0.0;
    int tickRate = 0;
    bool playing = false;
    bool stopping = false;
};

} // namespace haylen::platform::server
