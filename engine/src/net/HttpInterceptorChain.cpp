#include "haylen/net/HttpInterceptorChain.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "net/HttpFailures.hpp"
#include "varn/http/HttpClientInterceptor.h"
#include "varn/runtime/EventLoop.h"
#include "varn/runtime/Scheduler.h"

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

    void prepare(std::uint64_t number, client::Request& request, Decide decide) override;
    void complete(std::uint64_t number, const client::Request& request, const Outcome& outcome) override;

    // The body travels to the interceptors and back without a copy.
    [[nodiscard]] static Http::Request take(client::Request& request);
    static void give(Http::Request& changed, client::Request& request);

  private:
    [[nodiscard]] static Http::Result toResult(const client::Request& request, const Outcome& outcome);

    // Only the frame thread follows the chain, and `intercepts`, which any thread asks, reads what the hook shares with it.
    HttpInterceptorChain* chain;
    std::shared_ptr<const Presence> presence;
    Origin origin;
};

// A request on its way through the interceptors: what they prepare, the request of the client that takes it back, which stays valid while the client waits for the decision, the interceptors left from `next` on, the ones that hear how it ended and the holds that keep it. It runs while the chain calls an interceptor.
struct HttpInterceptorChain::Passage {
    // A hold with its timer, the connection to the end of its owner and what the failure of a hold that lasts too long tells.
    struct Held {
        std::uint64_t id = 0;
        varn::runtime::EventLoop::TimerId timer = 0;
        core::Connection ownerEnd{};
        double seconds = 0.0;
        std::string reason;
        std::string interceptor;
    };

    void endHolds(HttpInterceptorChain& chain) {
        for (Held& held : holds) {
            chain.jobs->getScheduler().mainLoop().cancelTimer(held.timer);
            held.ownerEnd.disconnect();
            chain.holds.erase(held.id);
        }

        holds.clear();
    }

    Preparing preparing;
    client::Request* target = nullptr;
    Origin origin = Origin::App;
    std::vector<Added> interceptors;
    std::size_t next = 0;
    std::vector<Added> hearing;
    std::vector<Held> holds;
    bool running = false;
    client::HttpClientInterceptor::Decide decide;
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
    for (const auto& [number, passage] : passages) {
        passage->endHolds(*this);
    }

    passages.clear();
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

// The interceptors run in the order they were added, and an interceptor may add another one or end one while it runs, so the request walks a copy.
void HttpInterceptorChain::Hook::prepare(std::uint64_t number, client::Request& request, Decide decide) {
    HttpInterceptorChain* owner = chain;
    if (owner == nullptr) {
        decide({});
        return;
    }

    std::erase_if(owner->interceptors, [](const Added& added) { return added.owner.isEnded(); });
    owner->presence->count = owner->interceptors.size();
    if (owner->interceptors.empty()) {
        decide({});
        return;
    }

    auto passage = std::make_unique<Passage>();
    passage->preparing.request = take(request);
    passage->target = &request;
    passage->origin = origin;
    passage->interceptors = owner->interceptors;
    passage->decide = std::move(decide);
    owner->passages.insert_or_assign(number, std::move(passage));
    owner->advance(number);
}

void HttpInterceptorChain::advance(std::uint64_t number) {
    Passage& passage = *passages.at(number);
    passage.running = true;
    while (passage.next < passage.interceptors.size() && passage.holds.empty() && !passage.preparing.answered) {
        const Added added = passage.interceptors[passage.next];
        ++passage.next;
        if (added.owner.isEnded() || (passage.origin == Origin::Content && !added.interceptor->hearsContent())) {
            continue;
        }

        passage.hearing.push_back(added);
        try {
            std::optional<Http::Response> answered = added.interceptor->prepare(number, passage.preparing.request);
            if (answered) {
                passage.preparing.answered = std::move(answered);
            }
        } catch (const std::exception& error) {
            decide(number, Http::Failure{.code = Http::Failure::Code::Callback, .message = std::format("An interceptor of the request to \"{}\" failed: {}", passage.preparing.request.url, core::ExceptionText::describe(error))});
            return;
        }
    }

    passage.running = false;
    if (passage.holds.empty()) {
        decide(number, std::nullopt);
    }
}

// The passage leaves the chain before the client goes on, which may end the request at once.
void HttpInterceptorChain::decide(std::uint64_t number, std::optional<Http::Failure> failure) {
    const auto found = passages.extract(number);
    const std::unique_ptr<Passage> passage = std::move(found.mapped());
    passage->endHolds(*this);
    Hook::give(passage->preparing.request, *passage->target);
    if (!passage->hearing.empty()) {
        passed.insert_or_assign(number, std::move(passage->hearing));
    }

    client::HttpClientInterceptor::Decision decision;
    if (failure) {
        decision.error = client::Error{.code = failure->code == Http::Failure::Code::Timeout ? client::ErrorCode::Timeout : client::ErrorCode::Interceptor, .message = std::move(failure->message)};
    } else if (passage->preparing.answered) {
        Http::Response& answered = *passage->preparing.answered;
        decision.answer = client::HttpClientInterceptor::Answer{.head = {.status = answered.head.status, .headers = std::move(answered.head.headers), .url = std::move(answered.head.url), .contentLength = std::nullopt}, .body = std::move(answered.body)};
    }

    passage->decide(std::move(decision));
}

HttpInterceptorChain::Preparing* HttpInterceptorChain::findPreparing(std::uint64_t number) const noexcept {
    const auto found = passages.find(number);
    return found != passages.end() ? &found->second->preparing : nullptr;
}

HttpInterceptorChain::Preparing* HttpInterceptorChain::findHeld(std::uint64_t hold) const noexcept {
    const auto found = holds.find(hold);
    return found != holds.end() ? findPreparing(found->second) : nullptr;
}

std::uint64_t HttpInterceptorChain::hold(std::uint64_t number, Http::HoldOptions options) {
    if (options.reason.empty() || !(options.seconds > 0.0) || options.seconds > kLongestHold) {
        throw std::invalid_argument(std::format("The hold of an HTTP request needs a reason, such as \"a new key of the player\", and a time in seconds above 0 and up to {}.", kLongestHold));
    }

    const auto found = passages.find(number);
    if (found == passages.end() || !found->second->running) {
        throw std::logic_error(std::format("No interceptor prepares the HTTP request {} now, and an interceptor holds a request only while its \"prepare\" runs.", number));
    }

    const std::uint64_t id = ++lastHold;
    Passage& passage = *found->second;
    const varn::runtime::EventLoop::TimerId timer = jobs->getScheduler().mainLoop().postDelayed(static_cast<long long>(std::ceil(options.seconds * 1000.0)), alive.getLifetime().guard(std::function<void()>([this, id] { expire(id); })));
    passage.holds.push_back({.id = id, .timer = timer, .seconds = options.seconds, .reason = std::move(options.reason), .interceptor = std::string(passage.hearing.back().interceptor->getName())});
    holds.emplace(id, number);
    passage.holds.back().ownerEnd = options.owner.onEnd([this, id] { endWithOwner(id); });
    return id;
}

bool HttpInterceptorChain::release(std::uint64_t hold) {
    const auto found = holds.find(hold);
    if (found == holds.end()) {
        return false;
    }

    const std::uint64_t number = found->second;
    Passage& passage = *passages.at(number);
    const auto held = std::ranges::find(passage.holds, hold, &Passage::Held::id);
    jobs->getScheduler().mainLoop().cancelTimer(held->timer);
    held->ownerEnd.disconnect();
    passage.holds.erase(held);
    holds.erase(found);
    if (passage.holds.empty() && !passage.running) {
        advance(number);
    }

    return true;
}

// The end of an owner runs inside of whatever ends it, such as the stop of a plugin, so the request goes on in a job of the frame thread.
void HttpInterceptorChain::endWithOwner(std::uint64_t hold) {
    jobs->postToFrame([this, hold] { release(hold); }, alive.getLifetime());
}

// The request never leaves without what it waited for, so it ends.
void HttpInterceptorChain::expire(std::uint64_t hold) {
    const auto found = holds.find(hold);
    if (found == holds.end()) {
        return;
    }

    const std::uint64_t number = found->second;
    const Passage& passage = *passages.at(number);
    const Passage::Held& held = *std::ranges::find(passage.holds, hold, &Passage::Held::id);
    const std::string holder = held.interceptor.empty() ? std::string("an interceptor") : std::format("the interceptor \"{}\"", held.interceptor);
    decide(number, Http::Failure{.code = Http::Failure::Code::Timeout, .message = std::format("The request to \"{}\" never left, since {} held it for {} seconds and did not release it. It waited for: {}.", passage.preparing.request.url, holder, held.seconds, held.reason)});
}

// Each interceptor hears the end of the request in a job of its own, so one that throws keeps no other from hearing it and its failure becomes an error of the engine, and one whose owner ended meanwhile hears nothing more.
void HttpInterceptorChain::Hook::complete(std::uint64_t number, const client::Request& request, const Outcome& outcome) {
    HttpInterceptorChain* owner = chain;
    if (owner == nullptr) {
        return;
    }

    // A request that ended while an interceptor held it, such as one that its caller cancelled, never left.
    const auto held = owner->passages.extract(number);
    if (!held.empty()) {
        held.mapped()->endHolds(*owner);
        owner->passed.insert_or_assign(number, std::move(held.mapped()->hearing));
    }

    auto entry = owner->passed.extract(number);
    if (entry.empty()) {
        return;
    }

    const auto result = std::make_shared<const Http::Result>(toResult(request, outcome));
    const auto left = std::make_shared<const Http::Request>(!held.empty() ? std::move(held.mapped()->preparing.request) : Http::Request{.method = request.method, .url = request.url, .headers = request.headers, .body = request.body, .timeout = request.timeout, .maxResponseBytes = request.maxResponseBytes, .redirects = static_cast<Http::Redirects>(request.redirects), .maxRedirects = request.maxRedirects});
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
