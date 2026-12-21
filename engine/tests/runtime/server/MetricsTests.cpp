#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "runtime/server/Metrics.hpp"

namespace haylen::platform::server {

class MetricsTest : public ::testing::Test {
  protected:
    std::chrono::steady_clock::time_point start{std::chrono::seconds(100)};
};

TEST_F(MetricsTest, IsLiveAtOnceAndReadyOnlyWhileTheAppPlaysBeforeTheStop) {
    Metrics metrics(start);
    EXPECT_EQ(metrics.answer("/health", start).status, 200);
    EXPECT_EQ(metrics.answer("/ready", start).status, 503);
    EXPECT_EQ(metrics.answer("/ready", start).body, "The app does not play yet.\n");

    metrics.setPlaying(true);
    EXPECT_EQ(metrics.answer("/ready", start).status, 200);

    metrics.setStopping();
    EXPECT_EQ(metrics.answer("/ready", start).status, 503);
    EXPECT_EQ(metrics.answer("/ready", start).body, "The server is stopping.\n");
    EXPECT_EQ(metrics.answer("/health", start).status, 200);
    EXPECT_EQ(metrics.answer("/players", start).status, 404);
}

TEST_F(MetricsTest, CountsTheTicksInTheTextOfPrometheus) {
    Metrics metrics(start);
    metrics.setTickRate(30);
    metrics.recordTick(std::chrono::milliseconds(10), false);
    metrics.recordTick(std::chrono::milliseconds(50), true);
    metrics.recordTick(std::chrono::milliseconds(20), false);
    metrics.addSkipped(4);

    const Metrics::Answer answer = metrics.answer("/metrics", start + std::chrono::seconds(12));
    EXPECT_EQ(answer.status, 200);
    EXPECT_EQ(answer.contentType, Metrics::kMetricsType);
    EXPECT_NE(answer.body.find("\nhaylen_server_ticks_total 3\n"), std::string::npos) << answer.body;
    EXPECT_NE(answer.body.find("\nhaylen_server_late_ticks_total 1\n"), std::string::npos);
    EXPECT_NE(answer.body.find("\nhaylen_server_skipped_ticks_total 4\n"), std::string::npos);
    EXPECT_NE(answer.body.find("\nhaylen_server_tick_rate 30\n"), std::string::npos);
    EXPECT_NE(answer.body.find("\nhaylen_server_tick_seconds 0.02\n"), std::string::npos);
    EXPECT_NE(answer.body.find("\nhaylen_server_tick_seconds_max 0.05\n"), std::string::npos);
    EXPECT_NE(answer.body.find("\nhaylen_server_uptime_seconds 12\n"), std::string::npos);
    EXPECT_NE(answer.body.find("\nhaylen_server_ready 0\n"), std::string::npos);
}

} // namespace haylen::platform::server
