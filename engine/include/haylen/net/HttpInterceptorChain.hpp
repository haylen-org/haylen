#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/net/Http.hpp"

namespace varn::http::client {
class HttpClientInterceptor;
}

namespace haylen::core {
class JobSystem;
}

namespace haylen::net {

// The interceptors of HTTP requests in the order they were added, which every HTTP client that shares the chain runs before a request leaves: those of the engine, of the scripts and of the content each take a hook of it. Its functions run on the frame thread.
class HttpInterceptorChain final {
  public:
    static constexpr std::string_view kService = "haylen.net.HttpInterceptorChain";

    // Where the requests of a client come from. The interceptors take the requests of the app, its plugins and its scripts alike, and those of the content only when they ask for them.
    enum class Origin : std::uint8_t {
        App,
        Content,
    };

    // A request that the interceptors prepare, with the response that one of them gives it.
    struct Preparing {
        Http::Request request;
        std::optional<Http::Response> answered;
    };

    HttpInterceptorChain();
    ~HttpInterceptorChain();

    HttpInterceptorChain(const HttpInterceptorChain&) = delete;
    HttpInterceptorChain& operator=(const HttpInterceptorChain&) = delete;

    // Runs the ends of the requests as jobs of the frame thread, which `stop` ends together with the interceptors.
    void start(core::JobSystem& owningJobs) noexcept;
    void stop() noexcept;

    // Adds an interceptor after the ones added before, until its owner ends.
    void add(std::shared_ptr<Http::Interceptor> interceptor, core::Lifetime owner);

    // The hook that a client of the origin takes when it is made, which outlives the chain without effect.
    [[nodiscard]] std::shared_ptr<varn::http::client::HttpClientInterceptor> getHook(Origin origin) const;

    // The request of a number while an interceptor prepares or holds it, or null, and the one that a hold keeps.
    [[nodiscard]] Preparing* findPreparing(std::uint64_t number) const noexcept;
    [[nodiscard]] Preparing* findHeld(std::uint64_t hold) const noexcept;

    // Holds the request that an interceptor prepares now, as `Http::hold` does, and returns the number of the hold, which is never 0. The end of a hold lets the request go on once no other hold keeps it, and tells whether the hold still kept it.
    [[nodiscard]] std::uint64_t hold(std::uint64_t number, Http::HoldOptions options);
    bool release(std::uint64_t hold);

    // Ends with the interceptors, so a hold that lasts longer reaches nothing.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return alive.getLifetime();
    }

  private:
    class Hook;
    struct Passage;

    // The longest hold in seconds, a day.
    static constexpr double kLongestHold = 86400.0;

    // An interceptor with the owner whose end takes it out.
    struct Added {
        std::shared_ptr<Http::Interceptor> interceptor;
        core::Lifetime owner;
    };

    // What the threads that send read without the chain, which may end while they do: whether the chain runs and how many interceptors it has.
    struct Presence {
        std::atomic<bool> running = true;
        std::atomic<std::size_t> count = 0;
    };

    // Lets the interceptors after the last one that ran prepare the request, until one of them holds or answers it or none is left, and then decides about it.
    void advance(std::uint64_t number);
    void decide(std::uint64_t number, std::optional<Http::Failure> failure);
    void expire(std::uint64_t hold);
    void endWithOwner(std::uint64_t hold);

    core::JobSystem* jobs = nullptr;
    std::shared_ptr<Presence> presence = std::make_shared<Presence>();
    core::LifetimeSource alive;
    std::shared_ptr<Hook> app;
    std::shared_ptr<Hook> content;
    std::vector<Added> interceptors;

    // The requests that the interceptors prepare or hold, and the one that each hold keeps.
    std::unordered_map<std::uint64_t, std::unique_ptr<Passage>> passages;
    std::unordered_map<std::uint64_t, std::uint64_t> holds;
    std::uint64_t lastHold = 0;

    // The interceptors that each running request passed, which hear how it ended. The clients of a shared chain end with the engine, so an entry whose request never completes leaves with the chain.
    std::unordered_map<std::uint64_t, std::vector<Added>> passed;
};

} // namespace haylen::net
