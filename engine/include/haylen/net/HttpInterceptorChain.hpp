#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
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

  private:
    class Hook;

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

    core::JobSystem* jobs = nullptr;
    std::shared_ptr<Presence> presence = std::make_shared<Presence>();
    core::LifetimeSource alive;
    std::shared_ptr<Hook> app;
    std::shared_ptr<Hook> content;
    std::vector<Added> interceptors;

    // The interceptors that each running request passed, which hear how it ended. The clients of a shared chain end with the engine, so an entry whose request never completes leaves with the chain.
    std::unordered_map<std::uint64_t, std::vector<Added>> passed;
};

} // namespace haylen::net
