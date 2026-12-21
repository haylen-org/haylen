#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/JobSystem.hpp"
#include "runtime/server/Metrics.hpp"

namespace varn::http {
class ReactorHttpServer;
}

namespace haylen::platform::server {

// The HTTP server of the health checks and the metrics of the dedicated server, on an event loop of its own that the server polls in every tick, so its requests run on the frame thread between the frames of the app and read the state of the server without a lock.
class HealthServer final {
  public:
    using Answerer = std::function<Metrics::Answer(std::string_view path)>;

    // Listens on the host and the port. Throws `std::runtime_error` with the reason of the system when the port is taken.
    HealthServer(const std::string& host, int port, Answerer answerer);
    ~HealthServer();

    HealthServer(const HealthServer&) = delete;
    HealthServer& operator=(const HealthServer&) = delete;
    HealthServer(HealthServer&&) = delete;
    HealthServer& operator=(HealthServer&&) = delete;

    // Answers the requests that arrived since the last poll.
    void poll();

    [[nodiscard]] int getPort() const;

  private:
    static constexpr std::chrono::milliseconds kPollBudget{2};

    static void reportFailure(const std::string& message);

    core::JobSystem jobs;
    std::unique_ptr<varn::http::ReactorHttpServer> http;
};

} // namespace haylen::platform::server
