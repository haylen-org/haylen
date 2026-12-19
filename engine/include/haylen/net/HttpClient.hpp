#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"

namespace varn::http::client {
class HttpClient;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

// Sends HTTP and HTTPS requests on the event loop of the engine, without a thread for each request, through the HTTP stack of each platform: the URL Loading System on iOS, tvOS and Mac Catalyst, the stack of Android, the fetch of the page on the web and a client of its own on macOS, Windows and Linux. Every callback runs on the frame thread, in the poll of the event loop at the start of a frame, and never after the owner of its request ended. Destroying the client ends every request it still runs without calling their callbacks.
class HttpClient final {
  public:
    using Headers = std::vector<std::pair<std::string, std::string>>;

    // What a redirect does: the client follows it, answers it as the response, or fails the request. A browser follows redirects itself, so the web takes only `Follow`.
    enum class Redirects : std::uint8_t {
        Follow,
        Manual,
        Error,
    };

    // One deadline covers the whole request, from the connection to the last byte of the body, and the client refuses a body larger than the maximum size.
    struct Request {
        std::string method = "GET";
        std::string url;
        Headers headers{};
        std::string body{};
        std::chrono::milliseconds timeout = std::chrono::seconds(60);
        std::uint64_t maxResponseBytes = std::uint64_t{64} << 20;
        Redirects redirects = Redirects::Follow;
        int maxRedirects = 20;
    };

    // The status, the headers and the address of the response after the redirects the client followed.
    struct Head {
        int status = 0;
        std::string url;
        Headers headers;
        std::optional<std::uint64_t> contentLength;

        // Finds a header by its name in any case.
        [[nodiscard]] std::optional<std::string_view> findHeader(std::string_view name) const noexcept;

        // Whether the status is below 400, which still makes a status such as 404 a response rather than a failure.
        [[nodiscard]] bool isOk() const noexcept {
            return status < 400;
        }
    };

    struct Response {
        Head head;
        std::string body;
    };

    // Why a request ended without its whole response: a request that the client refuses, a network that the platform does not offer, a server that it could not reach, a connection that ended during the body, a secure connection that failed, a deadline that passed, a cancellation, a body larger than the maximum, a redirect that the request refuses or a callback of the app that threw.
    struct Failure {
        enum class Code : std::uint8_t {
            Invalid,
            Unavailable,
            Offline,
            Interrupted,
            Tls,
            Timeout,
            Cancelled,
            TooLarge,
            Redirect,
            Callback,
        };

        Code code = Code::Offline;
        std::string message;
    };

    // The answer of `send`: the response, whatever its status, or the failure of the request itself.
    struct Result {
        std::optional<Response> response;
        std::optional<Failure> failure;
    };

    // The bytes of the body that arrived, and all of them when the server said how many.
    struct Progress {
        std::uint64_t received = 0;
        std::optional<std::uint64_t> total;
    };

    // The callbacks of `stream`, each of which may be empty. The head comes first, then the pieces of the body as they arrive with the progress after each, and the completion runs exactly once, with no failure when the whole body arrived.
    struct Callbacks {
        std::function<void(const Head&)> onHead{};
        std::function<void(std::string_view)> onChunk{};
        std::function<void(const Progress&)> onProgress{};
        std::function<void(std::optional<Failure>)> onComplete{};
    };

    // The owner of a request, whose end cancels the request at its next news and drops every callback that would reach it.
    struct Options {
        core::Lifetime owner{};
    };

    // A request that runs, which any thread may cancel. Cancelling completes it with the code `Cancelled`.
    class Transfer final {
      public:
        Transfer() = default;

        void cancel() const;
        [[nodiscard]] bool isActive() const;

      private:
        friend class HttpClient;
        struct State;

        explicit Transfer(std::shared_ptr<State> transferState) noexcept : state(std::move(transferState)) {}

        std::shared_ptr<State> state;
    };

    // The failure hint is a sentence that the message of every failure ends with, such as what the project of the app lacks for network access.
    explicit HttpClient(core::JobSystem& owningJobs, std::string hint = {});
    ~HttpClient();

    HttpClient(const HttpClient&) = delete;
    HttpClient& operator=(const HttpClient&) = delete;

    // Sends a request and answers with the whole response, whose body the client holds in memory up to the maximum size of the request.
    Transfer send(Request request, std::function<void(Result)> done, Options options = kDefaultOptions);

    // Sends a request and hands the body over in pieces as it arrives, so a large body never sits in memory whole.
    Transfer stream(Request request, Callbacks callbacks, Options options = kDefaultOptions);

    [[nodiscard]] const std::string& getFailureHint() const noexcept {
        return failureHint;
    }

  private:
    static const Options& kDefaultOptions;

    [[nodiscard]] static std::optional<Failure> refuse(const Request& request);
    [[nodiscard]] Failure describeFailure(const Transfer::State& state, int code, const std::string& message) const;
    void complete(const std::shared_ptr<Transfer::State>& state, std::optional<Failure> failure);
    [[nodiscard]] static bool isOwnerEnded(Transfer::State& state);

    std::unique_ptr<varn::http::client::HttpClient> client;
    std::string failureHint;
    core::JobSystem& jobs;

    // The requests that the client sent, which it lets go of when it ends.
    std::vector<std::weak_ptr<Transfer::State>> states;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::HttpClient::Redirects> : EnumTable<haylen::net::HttpClient::Redirects> {
    static constexpr std::array<Entry, 3> kNames{{{"follow", Value::Follow}, {"manual", Value::Manual}, {"error", Value::Error}}};
};

template <> struct EnumNames<haylen::net::HttpClient::Failure::Code> : EnumTable<haylen::net::HttpClient::Failure::Code> {
    static constexpr std::array<Entry, 10> kNames{{{"invalid", Value::Invalid}, {"unavailable", Value::Unavailable}, {"offline", Value::Offline}, {"interrupted", Value::Interrupted}, {"tls", Value::Tls}, {"timeout", Value::Timeout}, {"cancelled", Value::Cancelled}, {"tooLarge", Value::TooLarge}, {"redirect", Value::Redirect}, {"callback", Value::Callback}}};
};

} // namespace haylen::core
