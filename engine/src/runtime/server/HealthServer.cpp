#include "runtime/server/HealthServer.hpp"

#include <utility>

#include "haylen/core/Log.hpp"
#include "varn/http/HttpTypes.h"
#include "varn/http/drivers/reactor/ReactorHttpServer.h"

namespace haylen::platform::server {

HealthServer::HealthServer(const std::string& host, int port, Answerer answerer) : jobs(&HealthServer::reportFailure, core::JobSystem::Workers::One) {
    varn::http::HttpServerOptions settings;
    settings.host = host;
    settings.port = port;
    settings.compress = false;

    // clang-format off
    const varn::http::HttpHandler answerRequest = [answer = std::move(answerer)](varn::http::HttpRequest request, std::shared_ptr<varn::http::HttpResponse> response) {
        const Metrics::Answer reply = answer(request.path);
        response->setStatus(reply.status);
        response->setHeader("Content-Type", std::string(reply.contentType));
        response->end(reply.body);
    };
    // clang-format on

    http = std::make_unique<varn::http::ReactorHttpServer>(jobs.getScheduler(), settings, answerRequest);
    http->start();
}

HealthServer::~HealthServer() {
    http->close(false, 0, [] {});
}

void HealthServer::poll() {
    static_cast<void>(jobs.poll(kPollBudget));
}

int HealthServer::getPort() const {
    return http->port();
}

void HealthServer::reportFailure(const std::string& message) {
    core::Log::error("The health checks of the server failed: {}", message);
}

} // namespace haylen::platform::server
