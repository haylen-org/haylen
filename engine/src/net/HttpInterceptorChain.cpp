#include "haylen/net/HttpInterceptorChain.hpp"

#include <exception>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "net/HttpFailures.hpp"
#include "varn/http/HttpClientInterceptor.h"

namespace haylen::net {

namespace client = varn::http::client;

// The face of the chain that a client of Varn calls on the loop, which is the frame thread. A client that outlives the chain, such as one of a script that closes late, passes nothing.
class HttpInterceptorChain::Hook final : public client::HttpClientInterceptor {
  public:
    Hook(HttpInterceptorChain& owner, Origin source) noexcept : chain(&owner), presence(owner.presence), origin(source) {}

    void detach() noexcept {
        chain = nullptr;
    }

    // The content always passes in the next poll of the loop, so an interceptor that a plugin adds as the app starts hears the first download.
    [[nodiscard]] bool intercepts() const override {
        return presence->running.load() && (origin == Origin::Content || presence->count.load() > 0);
    }

    std::optional<Answer> prepare(std::uint64_t number, client::Request& request) override;
    void complete(std::uint64_t number, const client::Request& request, const Outcome& outcome) override;

  private:
    [[nodiscard]] static Http::Result toResult(const client::Request& request, const Outcome& outcome);

    // The body travels to the interceptors and back without a copy.
    [[nodiscard]] static Http::Request take(client::Request& request);
    static void give(Http::Request& changed, client::Request& request);

    // Only the frame thread follows the chain, and `intercepts`, which any thread asks, reads what the hook shares with it.
    HttpInterceptorChain* chain;
    std::shared_ptr<const Presence> presence;
    Origin origin;
};

HttpInterceptorChain::HttpInterceptorChain() : app(std::make_shared<Hook>(*this, Origin::App)), content(std::make_shared<Hook>(*this, Origin::Content)) {}

HttpInterceptorChain::~HttpInterceptorChain() {
    stop();
}

void HttpInterceptorChain::start(core::JobSystem& owningJobs) noexcept {
    jobs = &owningJobs;
}

void HttpInterceptorChain::stop() noexcept {
    alive.end();
    app->detach();
    content->detach();
    interceptors.clear();
    passed.clear();
    presence->running = false;
    presence->count = 0;
}

void HttpInterceptorChain::add(std::shared_ptr<Http::Interceptor> interceptor, core::Lifetime owner) {
    std::erase_if(interceptors, [](const Added& added) { return added.owner.isEnded(); });
    interceptors.push_back({.interceptor = std::move(interceptor), .owner = std::move(owner)});
    presence->count = interceptors.size();
}

std::shared_ptr<client::HttpClientInterceptor> HttpInterceptorChain::getHook(Origin origin) const {
    return origin == Origin::Content ? content : app;
}

std::optional<client::HttpClientInterceptor::Answer> HttpInterceptorChain::Hook::prepare(std::uint64_t number, client::Request& request) {
    HttpInterceptorChain* owner = chain;
    if (owner == nullptr) {
        return std::nullopt;
    }

    std::erase_if(owner->interceptors, [](const Added& added) { return added.owner.isEnded(); });
    owner->presence->count = owner->interceptors.size();
    if (owner->interceptors.empty()) {
        return std::nullopt;
    }

    // An interceptor may add another one or end one while it runs, so the loop walks a copy.
    const std::vector<Added> current = owner->interceptors;
    Http::Request prepared = take(request);
    std::vector<Added> hearing;
    std::optional<Http::Response> answered;
    for (const Added& added : current) {
        if (added.owner.isEnded() || (origin == Origin::Content && !added.interceptor->hearsContent())) {
            continue;
        }

        hearing.push_back(added);
        try {
            answered = added.interceptor->prepare(number, prepared);
        } catch (const std::exception& error) {
            const std::string message = std::format("An interceptor of the request to \"{}\" failed: {}", prepared.url, core::ExceptionText::describe(error));
            give(prepared, request);
            owner->passed.insert_or_assign(number, std::move(hearing));
            throw std::runtime_error(message);
        }

        if (answered) {
            break;
        }
    }

    give(prepared, request);
    if (!hearing.empty()) {
        owner->passed.insert_or_assign(number, std::move(hearing));
    }

    if (!answered) {
        return std::nullopt;
    }

    return Answer{.head = {.status = answered->head.status, .headers = std::move(answered->head.headers), .url = std::move(answered->head.url), .contentLength = std::nullopt}, .body = std::move(answered->body)};
}

// Each interceptor hears the end of the request in a job of its own, so one that throws keeps no other from hearing it and its failure becomes an error of the engine, and one whose owner ended meanwhile hears nothing more.
void HttpInterceptorChain::Hook::complete(std::uint64_t number, const client::Request& request, const Outcome& outcome) {
    HttpInterceptorChain* owner = chain;
    if (owner == nullptr) {
        return;
    }

    auto entry = owner->passed.extract(number);
    if (entry.empty()) {
        return;
    }

    const auto result = std::make_shared<const Http::Result>(toResult(request, outcome));
    const auto left = std::make_shared<const Http::Request>(Http::Request{.method = request.method, .url = request.url, .headers = request.headers, .body = request.body, .timeout = request.timeout, .maxResponseBytes = request.maxResponseBytes, .redirects = static_cast<Http::Redirects>(request.redirects), .maxRedirects = request.maxRedirects});
    for (const Added& added : entry.mapped()) {
        // clang-format off
        owner->jobs->postToFrame([added, left, result] {
            if (!added.owner.isEnded()) {
                added.interceptor->complete(*left, *result);
            }
        }, owner->alive.getLifetime());
        // clang-format on
    }
}

// A request that ended without an error has its head.
Http::Result HttpInterceptorChain::Hook::toResult(const client::Request& request, const Outcome& outcome) {
    if (outcome.error) {
        return HttpFailures::describe(request.url, static_cast<int>(outcome.error->code), outcome.error->message, outcome.head.has_value(), {});
    }

    const client::ResponseHead& head = outcome.head.value();
    return Http::Response{.head = {.status = head.status, .url = head.url, .headers = head.headers, .contentLength = head.contentLength}, .body = std::string(outcome.body)};
}

Http::Request HttpInterceptorChain::Hook::take(client::Request& request) {
    return {.method = std::move(request.method), .url = std::move(request.url), .headers = std::move(request.headers), .body = std::move(request.body), .timeout = request.timeout, .maxResponseBytes = request.maxResponseBytes, .redirects = static_cast<Http::Redirects>(request.redirects), .maxRedirects = request.maxRedirects};
}

void HttpInterceptorChain::Hook::give(Http::Request& changed, client::Request& request) {
    request.method = std::move(changed.method);
    request.url = std::move(changed.url);
    request.headers = std::move(changed.headers);
    request.body = std::move(changed.body);
    request.maxResponseBytes = changed.maxResponseBytes;
    request.redirects = static_cast<client::RedirectPolicy>(changed.redirects);
    request.maxRedirects = changed.maxRedirects;
}

} // namespace haylen::net
