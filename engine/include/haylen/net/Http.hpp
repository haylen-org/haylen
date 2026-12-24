#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"

namespace varn::http::client {
class HttpClient;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

// Sends HTTP and HTTPS requests on the event loop of the engine, without a thread for each request, through the HTTP stack of each platform: the URL Loading System on iOS, tvOS and Mac Catalyst, the stack of Android, the fetch of the page on the web and a client of its own on macOS, Windows and Linux. Every callback runs on the frame thread, in the poll of the event loop at the start of a frame, and never after the owner of its request ended. Destroying the client ends every request it still runs without calling their callbacks.
// Every request that is not confidential passes through the interceptors of the client in the order they were added, which change it or answer it before it leaves and hear how it ended, on the frame thread, so a request made on another thread while an interceptor is added leaves once the next poll of the event loop prepared it.
class Http final {
  public:
    using Headers = std::vector<std::pair<std::string, std::string>>;

    // What a redirect does: the client follows it, answers it as the response, or fails the request. A browser follows redirects itself, so the web takes only `Follow`.
    enum class Redirects : std::uint8_t {
        Follow,
        Manual,
        Error,
    };

    // One deadline covers the whole request, from the connection to the last byte of the body, and the client refuses a body larger than the maximum size, also one that it hands over in pieces.
    struct Request {
        std::string method = "GET";
        std::string url;
        Headers headers{};
        std::string body{};
        std::chrono::milliseconds timeout = std::chrono::seconds(60);
        std::uint64_t maxResponseBytes = std::uint64_t{64} << 20;
        Redirects redirects = Redirects::Follow;
        int maxRedirects = 20;

        // Whether the request passes no interceptor, so nobody else reads its address, its headers or its answer, such as one that fetches a content key or signs a player in.
        bool confidential = false;
    };

    // The status, the headers and the address of the response after the redirects the client followed.
    struct Head {
        int status = 0;
        std::string url{};
        Headers headers{};
        std::optional<std::uint64_t> contentLength{};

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
    using Result = core::Result<Response, Failure>;

    // The bytes of the body that arrived, and all of them when the server said how many.
    struct Progress {
        std::uint64_t received = 0;
        std::optional<std::uint64_t> total;
    };

    // The callbacks of `stream`, each of which may be empty. The head comes first, then the pieces of the body as they arrive with the progress after each, and the completion runs exactly once, without a failure when the whole body arrived.
    struct Callbacks {
        std::function<void(const Head&)> onHead{};
        std::function<void(std::string_view)> onChunk{};
        std::function<void(const Progress&)> onProgress{};
        std::function<void(core::Result<void, Failure>)> onComplete{};
    };

    // The owner of a request, whose end cancels the request before it leaves or at its next news and drops every callback that would reach it.
    struct Options {
        core::Lifetime owner{};
    };

    // A step that every request of the client passes through unless it is confidential, such as one that signs requests in, answers them from a cache or writes them to a log. Its functions run on the frame thread.
    class Interceptor {
      public:
        virtual ~Interceptor() = default;

        // Changes the request before it leaves, or returns a response of its own, such as one from a cache, which answers the request without a server and without the interceptors after it. The number is the one of `Transfer::getNumber`. What it throws fails the request with the code `Callback`.
        [[nodiscard]] virtual std::optional<Response> prepare(std::uint64_t number, Request& request) = 0;

        // Hears how a request that it prepared ended, with the request as it left. A request whose body its caller streams hands over the head of its response with an empty body. What it throws reaches the engine as an error.
        virtual void complete(const Request& request, const Result& result) = 0;
    };

    // A request that runs, which any thread may cancel. Cancelling completes it with the code `Cancelled`.
    class Transfer final {
      public:
        Transfer() = default;

        void cancel() const;
        [[nodiscard]] bool isActive() const;

        // The number that the client gave the request, which counts from 1.
        [[nodiscard]] std::uint64_t getNumber() const noexcept;

      private:
        friend class Http;
        struct State;

        explicit Transfer(std::shared_ptr<State> transferState) noexcept : state(std::move(transferState)) {}

        std::shared_ptr<State> state;
    };

    // The failure hint is a sentence that the message of every failure ends with, such as what the project of the app lacks for network access.
    explicit Http(core::JobSystem& owningJobs, std::string hint = {});
    ~Http();

    Http(const Http&) = delete;
    Http& operator=(const Http&) = delete;

    // Sends a request and answers with the whole response, whose body the client holds in memory up to the maximum size of the request.
    Transfer send(Request request, std::function<void(Result)> done, Options options = kDefaultOptions);

    // Sends a request and hands the body over in pieces as it arrives, so a large body never sits in memory whole.
    Transfer stream(Request request, Callbacks callbacks, Options options = kDefaultOptions);

    // Adds an interceptor after the ones added before, which prepares the requests that leave from the next one on and hears how they ended, until its owner ends. Call it on the frame thread.
    void addInterceptor(std::shared_ptr<Interceptor> interceptor, core::Lifetime owner);

    [[nodiscard]] const std::string& getFailureHint() const noexcept {
        return failureHint;
    }

  private:
    // An interceptor with the owner whose end takes it out.
    struct Added {
        std::shared_ptr<Interceptor> interceptor;
        core::Lifetime owner;
    };

    static const Options& kDefaultOptions;

    [[nodiscard]] std::shared_ptr<Transfer::State> track(Request request, core::Lifetime owner);
    void prepare(const std::shared_ptr<Transfer::State>& state);
    void answer(const std::shared_ptr<Transfer::State>& state, Response response);
    void start(const std::shared_ptr<Transfer::State>& state);
    [[nodiscard]] static std::optional<Failure> refuse(const Request& request);
    [[nodiscard]] Failure describeFailure(const Transfer::State& state, int code, const std::string& message) const;
    void complete(const std::shared_ptr<Transfer::State>& state, std::optional<Failure> failure);
    void notifyInterceptors(const std::shared_ptr<Transfer::State>& state, const std::optional<Failure>& failure);
    [[nodiscard]] static bool isOwnerEnded(Transfer::State& state);
    [[nodiscard]] static bool isCancelled(Transfer::State& state);

    std::unique_ptr<varn::http::client::HttpClient> client;
    std::string failureHint;
    core::JobSystem& jobs;
    core::LifetimeSource alive;

    // The interceptors, which only the frame thread changes, and how many there are, which the threads that send read.
    std::vector<Added> interceptors;
    std::atomic<std::size_t> interceptorCount = 0;

    // The requests that the client sent, which it lets go of when it ends, and the number of the next request, which any thread that sends takes.
    std::mutex statesMutex;
    std::vector<std::weak_ptr<Transfer::State>> states;
    std::uint64_t nextNumber = 1;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::Http::Redirects> : EnumTable<haylen::net::Http::Redirects> {
    static constexpr std::array<Entry, 3> kNames{{{"follow", Value::Follow}, {"manual", Value::Manual}, {"error", Value::Error}}};
};

template <> struct EnumNames<haylen::net::Http::Failure::Code> : EnumTable<haylen::net::Http::Failure::Code> {
    static constexpr std::array<Entry, 10> kNames{{{"invalid", Value::Invalid}, {"unavailable", Value::Unavailable}, {"offline", Value::Offline}, {"interrupted", Value::Interrupted}, {"tls", Value::Tls}, {"timeout", Value::Timeout}, {"cancelled", Value::Cancelled}, {"tooLarge", Value::TooLarge}, {"redirect", Value::Redirect}, {"callback", Value::Callback}}};
};

} // namespace haylen::core
