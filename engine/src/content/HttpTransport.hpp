#pragma once

#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/content/Error.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/core/Lifetime.hpp"

namespace varn::runtime {
class Scheduler;
}

namespace varn::http::client {
class HttpClient;
class HttpClientInterceptor;
} // namespace varn::http::client

namespace haylen::content {

// The transport of the content manager unless a plugin gives it another one, which downloads through the streaming HTTP client of Varn, so no response is ever held whole. Callbacks run on the thread that polls the event loop of the scheduler, which is the frame thread.
class HttpTransport final : public Transport {
  public:
    // A request that runs, whose state the client of Varn keeps while it runs. Any thread may cancel it.
    class Download final : public Transfer {
      public:
        struct State;

        explicit Download(std::shared_ptr<State> downloadState) : state(std::move(downloadState)) {}

        void cancel() override;
        [[nodiscard]] bool isActive() const override;

      private:
        std::shared_ptr<State> state;
    };

    // The interceptor sees every download before it leaves, and none does without one.
    explicit HttpTransport(varn::runtime::Scheduler& scheduler, std::shared_ptr<varn::http::client::HttpClientInterceptor> interceptor = nullptr);
    ~HttpTransport() override;

    HttpTransport(const HttpTransport&) = delete;
    HttpTransport& operator=(const HttpTransport&) = delete;

    std::shared_ptr<Transfer> fetch(Request request, Callbacks callbacks, core::Lifetime owner) override;

  private:
    void send(const std::shared_ptr<Download::State>& state);
    static void receiveHead(Download::State& state, int status, std::optional<std::uint64_t> first, std::optional<std::uint64_t> last, std::optional<std::uint64_t> fileSize, std::string validator);
    static void receiveBytes(Download::State& state, std::span<const std::uint8_t> bytes);

    // Ends the request with the failure that its completion reports.
    static void stop(Download::State& state, Error failure);
    void complete(const std::shared_ptr<Download::State>& state, std::optional<Error> failure);
    [[nodiscard]] static Error describeFailure(const Download::State& state, int code, const std::string& message);
    [[nodiscard]] static std::string readValidator(std::optional<std::string_view> etag);

    std::unique_ptr<varn::http::client::HttpClient> client;

    // The requests that the transport sent, which it lets go of when it ends.
    std::vector<std::weak_ptr<Download::State>> states;
};

} // namespace haylen::content
