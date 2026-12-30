#include "haylen/net/Http.hpp"

#include "haylen/core/ExceptionText.hpp"
#include "varn/http/HttpClient.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <exception>
#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/net/HttpInterceptorChain.hpp"
#include "net/HttpFailures.hpp"

namespace haylen::net {

const Http::Options& Http::kDefaultOptions = *new const Options();

namespace client = varn::http::client;

struct Http::Transfer::State {
    std::string url;
    core::Lifetime owner;
    Callbacks callbacks;

    // The completion and the response of `send`, which collects the whole body.
    std::function<void(Result)> done;
    std::optional<Response> response;

    std::mutex mutex;
    client::Handle handle;
    std::atomic<bool> completed = false;

    // Cancels the request once its owner ends.
    core::ScopedConnection ending;

    // The frame thread alone counts the bytes, as it polls the loop.
    std::uint64_t received = 0;
};

std::optional<std::string_view> Http::Head::findHeader(std::string_view name) const noexcept {
    // clang-format off
    const auto matches = [name](const std::pair<std::string, std::string>& header) {
        return std::ranges::equal(header.first, name, [](char left, char right) { return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right)); });
    };
    // clang-format on

    const auto found = std::ranges::find_if(headers, matches);
    if (found == headers.end()) {
        return std::nullopt;
    }

    return found->second;
}

void Http::Transfer::cancel() const {
    if (!state) {
        return;
    }

    const std::scoped_lock lock(state->mutex);
    state->handle.cancel();
}

bool Http::Transfer::isActive() const {
    return state && !state->completed.load();
}

std::uint64_t Http::Transfer::getNumber() const noexcept {
    if (!state) {
        return 0;
    }

    const std::scoped_lock lock(state->mutex);
    return state->handle.number();
}

Http::Http(core::JobSystem& owningJobs, std::string hint) : Http(owningJobs, std::move(hint), std::make_unique<HttpInterceptorChain>()) {}

Http::Http(core::JobSystem& owningJobs, std::string hint, std::unique_ptr<HttpInterceptorChain> created) : ownChain(std::move(created)), chain(*ownChain), client(std::make_unique<client::HttpClient>(owningJobs.getScheduler(), chain.getHook(HttpInterceptorChain::Origin::App))), failureHint(std::move(hint)), jobs(owningJobs) {
    ownChain->start(owningJobs);
}

Http::Http(core::JobSystem& owningJobs, std::string hint, HttpInterceptorChain& sharedChain) : chain(sharedChain), client(std::make_unique<client::HttpClient>(owningJobs.getScheduler(), chain.getHook(HttpInterceptorChain::Origin::App))), failureHint(std::move(hint)), jobs(owningJobs) {}

// A request that never completes keeps its state and the transfer of the client alive through each other, so the client lets both go when it ends.
Http::~Http() {
    const std::scoped_lock statesLock(statesMutex);
    for (const std::weak_ptr<Transfer::State>& weak : states) {
        if (const std::shared_ptr<Transfer::State> state = weak.lock()) {
            const std::scoped_lock lock(state->mutex);
            state->handle.cancel();
            state->handle = {};
            state->callbacks = {};
            state->done = {};
        }
    }
}

Http::Transfer Http::send(Request request, std::function<void(Result)> done, Options options) {
    const std::shared_ptr<Transfer::State> state = track(request.url, std::move(options.owner));
    state->done = std::move(done);
    state->response.emplace();
    if (std::optional<Failure> refused = refuse(request)) {
        complete(state, std::move(refused));
        return Transfer(state);
    }

    start(state, std::move(request));
    return Transfer(state);
}

Http::Transfer Http::stream(Request request, Callbacks callbacks, Options options) {
    const std::shared_ptr<Transfer::State> state = track(request.url, std::move(options.owner));
    state->callbacks = std::move(callbacks);
    if (std::optional<Failure> refused = refuse(request)) {
        complete(state, std::move(refused));
        return Transfer(state);
    }

    start(state, std::move(request));
    return Transfer(state);
}

void Http::addInterceptor(std::shared_ptr<Interceptor> interceptor, core::Lifetime owner) {
    chain.add(std::move(interceptor), std::move(owner));
}

Http::Hold Http::hold(std::uint64_t number, HoldOptions options) {
    return {chain, chain.getLifetime(), chain.hold(number, std::move(options))};
}

Http::Hold::Hold(HttpInterceptorChain& holding, core::Lifetime alive, std::uint64_t held) noexcept : chain(&holding), chainAlive(std::move(alive)), id(held) {}

Http::Hold::~Hold() {
    release();
}

Http::Hold::Hold(Hold&& other) noexcept : chain(std::exchange(other.chain, nullptr)), chainAlive(std::move(other.chainAlive)), id(std::exchange(other.id, 0)) {}

Http::Hold& Http::Hold::operator=(Hold&& other) noexcept {
    if (this != &other) {
        release();
        chain = std::exchange(other.chain, nullptr);
        chainAlive = std::move(other.chainAlive);
        id = std::exchange(other.id, 0);
    }

    return *this;
}

Http::Request* Http::Hold::findRequest() const noexcept {
    HttpInterceptorChain::Preparing* held = chain != nullptr && !chainAlive.isEnded() ? chain->findHeld(id) : nullptr;
    return held != nullptr ? &held->request : nullptr;
}

void Http::Hold::answer(Response response) const {
    if (chain == nullptr || chainAlive.isEnded()) {
        return;
    }

    if (HttpInterceptorChain::Preparing* held = chain->findHeld(id)) {
        held->answered = std::move(response);
    }
}

void Http::Hold::release() noexcept {
    HttpInterceptorChain* holding = std::exchange(chain, nullptr);
    if (holding != nullptr && !chainAlive.isEnded()) {
        holding->release(id);
    }
}

std::shared_ptr<Http::Transfer::State> Http::track(std::string url, core::Lifetime owner) {
    auto state = std::make_shared<Transfer::State>();
    state->url = std::move(url);
    state->owner = std::move(owner);
    const std::scoped_lock lock(statesMutex);
    std::erase_if(states, [](const std::weak_ptr<Transfer::State>& weak) { return weak.expired(); });
    states.push_back(state);
    return state;
}

// The client passes the request through the interceptors of the chain on the frame thread, unless it is confidential, and no callback runs before the call that made it returned.
void Http::start(const std::shared_ptr<Transfer::State>& state, Request request) {
    client::Request http;
    http.method = std::move(request.method);
    http.url = std::move(request.url);
    http.headers = std::move(request.headers);
    http.body = std::move(request.body);
    http.timeout = request.timeout;
    http.maxResponseBytes = request.maxResponseBytes;
    http.redirects = static_cast<client::RedirectPolicy>(request.redirects);
    http.maxRedirects = request.maxRedirects;
    http.intercepted = !request.confidential;

    client::HttpClient::Callbacks handlers;
    // clang-format off
    handlers.onHead = [state](const client::ResponseHead& response) {
        const Head head{.status = response.status, .url = response.url, .headers = response.headers, .contentLength = response.contentLength};
        if (state->response) {
            state->response->head = head;
            return;
        }

        if (state->owner.isEnded() || !state->callbacks.onHead) {
            return;
        }

        state->callbacks.onHead(head);
    };
    handlers.onChunk = [state](std::string_view chunk) {
        state->received += chunk.size();
        if (state->response) {
            state->response->body.append(chunk);
            return;
        }

        if (state->owner.isEnded() || !state->callbacks.onChunk) {
            return;
        }

        state->callbacks.onChunk(chunk);
    };
    handlers.onProgress = [state](const client::Progress& progress) {
        if (state->owner.isEnded() || !state->callbacks.onProgress) {
            return;
        }

        state->callbacks.onProgress({.received = progress.received, .total = progress.total});
    };
    handlers.onComplete = [this, state](const std::optional<client::Error>& error) {
        complete(state, error ? std::optional(HttpFailures::describe(state->url, static_cast<int>(error->code), error->message, state->received > 0, failureHint)) : std::nullopt);
    };
    // clang-format on

    if (state->response) {
        // The interceptors hear the whole body that the client gathers for the caller.
        handlers.gathered = [state] { return std::string_view(state->response->body); };
    }

    // clang-format off
    state->ending = core::ScopedConnection(state->owner.onEnd([weak = std::weak_ptr(state)] {
        if (const std::shared_ptr<Transfer::State> running = weak.lock()) {
            const std::scoped_lock lock(running->mutex);
            running->handle.cancel();
        }
    }));
    // clang-format on

    const std::scoped_lock lock(state->mutex);
    state->handle = client->send(std::move(http), std::move(handlers));
    if (state->owner.isEnded()) {
        state->handle.cancel();
    }
}

std::optional<Http::Failure> Http::refuse(const Request& request) {
    if (request.timeout.count() <= 0) {
        return Failure{Failure::Code::Invalid, "The timeout of the request to \"" + request.url + "\" must be longer than zero."};
    }

    if (request.maxRedirects < 0) {
        return Failure{Failure::Code::Invalid, "The most redirects that the request to \"" + request.url + "\" follows cannot be negative."};
    }

    return std::nullopt;
}

// The completion of the app runs as a job of the frame thread, so a completion that throws becomes an error of the engine instead of a line of the log.
void Http::complete(const std::shared_ptr<Transfer::State>& state, std::optional<Failure> failure) {
    state->completed = true;
    state->ending = {};
    std::function<void(core::Result<void, Failure>)> onComplete = std::move(state->callbacks.onComplete);
    std::function<void(Result)> done = std::move(state->done);
    state->callbacks = {};
    if (state->owner.isEnded()) {
        return;
    }

    if (done) {
        Result result = failure ? Result(std::move(*failure)) : Result(std::move(*state->response));
        jobs.postToFrame([done = std::move(done), result = std::move(result)]() mutable { done(std::move(result)); }, state->owner);
        return;
    }

    if (onComplete) {
        core::Result<void, Failure> result = failure ? core::Result<void, Failure>(std::move(*failure)) : core::Result<void, Failure>();
        jobs.postToFrame([onComplete = std::move(onComplete), result = std::move(result)]() mutable { onComplete(std::move(result)); }, state->owner);
    }
}

} // namespace haylen::net
