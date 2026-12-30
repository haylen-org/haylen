#pragma once

#include <array>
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
#include "haylen/core/Result.hpp"

namespace varn::http::client {
class HttpClient;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

class HttpInterceptorChain;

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

    // The owner of a request, whose end cancels the request and drops every callback that would reach it.
    struct Options {
        core::Lifetime owner{};
    };

    // How an interceptor holds a request.
    struct HoldOptions {
        // The owner whose end releases the hold.
        core::Lifetime owner{};

        // The longest the hold keeps the request, above 0, after which the request ends with the code `Timeout`. The timeout of the request itself runs meanwhile and may end it earlier.
        double seconds = 0.0;

        // What the request waits for, such as "a new key of the player", which the sentence of the failure names.
        std::string reason{};
    };

    // Keeps a request that an interceptor prepares from leaving until it is released or goes away. Only the frame thread uses it.
    class Hold final {
      public:
        Hold() = default;
        ~Hold();
        Hold(Hold&& other) noexcept;
        Hold& operator=(Hold&& other) noexcept;
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;

        // The request, which changes until the hold is released, or null once the hold or the request ended.
        [[nodiscard]] Request* findRequest() const noexcept;

        // Gives the request a response of its own, so it reaches no server and no later interceptor once the hold is released, and does nothing for a hold that ended.
        void answer(Response response) const;

        // Lets the request go on to the interceptors after this one and to its server.
        void release() noexcept;

      private:
        friend class Http;

        Hold(HttpInterceptorChain& holding, core::Lifetime alive, std::uint64_t held) noexcept;

        HttpInterceptorChain* chain = nullptr;
        core::Lifetime chainAlive;
        std::uint64_t id = 0;
    };

    // A step that every request of the client passes through unless it is confidential, such as one that signs requests in, answers them from a cache or writes them to a log. Its functions run on the frame thread.
    class Interceptor {
      public:
        virtual ~Interceptor() = default;

        // Changes the request before it leaves, or returns a response of its own, such as one from a cache, which answers the request without a server and without the interceptors after it. The timeout runs from the moment that the request was sent, so a change of it has no effect. The number is the one of `Transfer::getNumber`. What it throws fails the request with the code `Callback`.
        [[nodiscard]] virtual std::optional<Response> prepare(std::uint64_t number, Request& request) = 0;

        // Hears how a request that it prepared ended, with the request as it left. A request whose body its caller streams hands over the head of its response with an empty body. What it throws reaches the engine as an error.
        virtual void complete(const Request& request, const Result& result) = 0;

        // The name that the failure of a request that it held too long shows, such as `game-services.SignIn`.
        [[nodiscard]] virtual std::string_view getName() const {
            return {};
        }

        // Whether the interceptor also takes the requests that download the protected content of the app, whose bytes it never hears. It is asked for each of them.
        [[nodiscard]] virtual bool hearsContent() const {
            return false;
        }
    };

    // A request that runs, which any thread may cancel. Cancelling completes it with the code `Cancelled`.
    class Transfer final {
      public:
        Transfer() = default;

        void cancel() const;
        [[nodiscard]] bool isActive() const;

        // The number of the request, which no other request of the process has, and 0 for one that the client refused.
        [[nodiscard]] std::uint64_t getNumber() const noexcept;

      private:
        friend class Http;
        struct State;

        explicit Transfer(std::shared_ptr<State> transferState) noexcept : state(std::move(transferState)) {}

        std::shared_ptr<State> state;
    };

    // The failure hint is a sentence that the message of every failure ends with, such as what the project of the app lacks for network access.
    explicit Http(core::JobSystem& owningJobs, std::string hint = {});

    // Makes a client that passes its requests through the interceptors of a chain that it shares.
    Http(core::JobSystem& owningJobs, std::string hint, HttpInterceptorChain& sharedChain);
    ~Http();

    Http(const Http&) = delete;
    Http& operator=(const Http&) = delete;

    // Sends a request and answers with the whole response, whose body the client holds in memory up to the maximum size of the request.
    Transfer send(Request request, std::function<void(Result)> done, Options options = kDefaultOptions);

    // Sends a request and hands the body over in pieces as it arrives, so a large body never sits in memory whole.
    Transfer stream(Request request, Callbacks callbacks, Options options = kDefaultOptions);

    // Adds an interceptor after the ones added before, which prepares the requests that leave from the next one on and hears how they ended, until its owner ends. Call it on the frame thread.
    void addInterceptor(std::shared_ptr<Interceptor> interceptor, core::Lifetime owner);

    // Holds a request of the number that `prepare` of an interceptor received, while that call runs, such as until a sign-in renewed its key. The request goes on once every hold of it is released, and the interceptors after the one that holds it then see what it changed. Throws `std::logic_error` when no interceptor prepares the request now, and `std::invalid_argument` for a hold without a reason or a time above 0.
    [[nodiscard]] Hold hold(std::uint64_t number, HoldOptions options);

  private:
    static const Options& kDefaultOptions;

    Http(core::JobSystem& owningJobs, std::string hint, std::unique_ptr<HttpInterceptorChain> created);

    [[nodiscard]] std::shared_ptr<Transfer::State> track(std::string url, core::Lifetime owner);
    void start(const std::shared_ptr<Transfer::State>& state, Request request);
    [[nodiscard]] static std::optional<Failure> refuse(const Request& request);
    void complete(const std::shared_ptr<Transfer::State>& state, std::optional<Failure> failure);

    // The chain of a client that shares none, and the chain that the requests pass.
    std::unique_ptr<HttpInterceptorChain> ownChain;
    HttpInterceptorChain& chain;
    std::unique_ptr<varn::http::client::HttpClient> client;
    std::string failureHint;
    core::JobSystem& jobs;

    // The requests that the client sent, which it lets go of when it ends.
    std::mutex statesMutex;
    std::vector<std::weak_ptr<Transfer::State>> states;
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
