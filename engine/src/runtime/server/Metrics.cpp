#include "runtime/server/Metrics.hpp"

#include <algorithm>
#include <format>
#include <iterator>

namespace haylen::platform::server {

void Metrics::recordTick(std::chrono::nanoseconds duration, bool late) noexcept {
    ++ticks;
    if (late) {
        ++lateTicks;
    }

    lastTickSeconds = std::chrono::duration<double>(duration).count();
    longestTickSeconds = std::max(longestTickSeconds, lastTickSeconds);
}

Metrics::Answer Metrics::answer(std::string_view path, std::chrono::steady_clock::time_point now) const {
    if (path == "/health") {
        return {.status = 200, .contentType = kTextType, .body = "The server runs.\n"};
    }

    if (path == "/ready") {
        if (isReady()) {
            return {.status = 200, .contentType = kTextType, .body = "The server is ready.\n"};
        }

        return {.status = 503, .contentType = kTextType, .body = stopping ? "The server is stopping.\n" : "The app does not play yet.\n"};
    }

    if (path == "/metrics") {
        return {.status = 200, .contentType = kMetricsType, .body = render(now)};
    }

    return {.status = 404, .contentType = kTextType, .body = "The server answers \"/health\", \"/ready\" and \"/metrics\".\n"};
}

std::string Metrics::render(std::chrono::steady_clock::time_point now) const {
    const double uptime = std::chrono::duration<double>(now - start).count();

    std::string text;
    auto out = std::back_inserter(text);
    std::format_to(out, "# HELP haylen_server_ticks_total The ticks that the server played.\n# TYPE haylen_server_ticks_total counter\nhaylen_server_ticks_total {}\n", ticks);
    std::format_to(out, "# HELP haylen_server_late_ticks_total The ticks that ended after their time.\n# TYPE haylen_server_late_ticks_total counter\nhaylen_server_late_ticks_total {}\n", lateTicks);
    std::format_to(out, "# HELP haylen_server_skipped_ticks_total The ticks that the server dropped after it fell too far behind.\n# TYPE haylen_server_skipped_ticks_total counter\nhaylen_server_skipped_ticks_total {}\n", skippedTicks);
    std::format_to(out, "# HELP haylen_server_tick_rate The ticks in each second.\n# TYPE haylen_server_tick_rate gauge\nhaylen_server_tick_rate {}\n", tickRate);
    std::format_to(out, "# HELP haylen_server_tick_seconds The time that the last tick took.\n# TYPE haylen_server_tick_seconds gauge\nhaylen_server_tick_seconds {}\n", lastTickSeconds);
    std::format_to(out, "# HELP haylen_server_tick_seconds_max The longest time that a tick took.\n# TYPE haylen_server_tick_seconds_max gauge\nhaylen_server_tick_seconds_max {}\n", longestTickSeconds);
    std::format_to(out, "# HELP haylen_server_uptime_seconds The time since the server started.\n# TYPE haylen_server_uptime_seconds gauge\nhaylen_server_uptime_seconds {}\n", uptime);
    std::format_to(out, "# HELP haylen_server_ready Whether the server takes players.\n# TYPE haylen_server_ready gauge\nhaylen_server_ready {}\n", isReady() ? 1 : 0);
    return text;
}

} // namespace haylen::platform::server
