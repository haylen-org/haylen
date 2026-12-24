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

namespace haylen::net {

const Http::Options& Http::kDefaultOptions = *new const Options();

namespace client = varn::http::client;

struct Http::Transfer::State {
    std::uint64_t number = 0;
    std::string url;
    core::Lifetime owner;
    Callbacks callbacks;

    // The request as the interceptors leave it, which a request that passed none moves into the client when it starts.
    Request request;

    // The interceptors that prepared the request, which hear how it ended, and the head that a streamed request hands them.
    std::vector<Added> passed;
    std::optional<Head> head;

    // The completion and the response of `send`, which collects the whole body.
    std::function<void(Result)> done;
    std::optional<Response> response;

    std::mutex mutex;
    client::Handle handle;
    bool cancelRequested = false;
    std::atomic<bool> completed = false;

    // The fields below change only on the frame thread, which polls the loop.
    std::uint64_t received = 0;
    bool ownerEnded = false;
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
    state->cancelRequested = true;
    state->handle.cancel();
}

bool Http::Transfer::isActive() const {
    return state && !state->completed.load();
}

std::uint64_t Http::Transfer::getNumber() const noexcept {
    return state ? state->number : 0;
}

Http::Http(core::JobSystem& owningJobs, std::string hint) : client(std::make_unique<client::HttpClient>(owningJobs.getScheduler())), failureHint(std::move(hint)), jobs(owningJobs) {}

// A request that never completes keeps its state and the transfer of the client alive through each other, so the client lets both go when it ends.
Http::~Http() {
    alive.end();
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
    const std::shared_ptr<Transfer::State> state = track(std::move(request), std::move(options.owner));
    state->done = std::move(done);
    state->response.emplace();
    if (std::optional<Failure> refused = refuse(state->request)) {
        complete(state, std::move(refused));
        return Transfer(state);
    }

    prepare(state);
    return Transfer(state);
}

Http::Transfer Http::stream(Request request, Callbacks callbacks, Options options) {
    const std::shared_ptr<Transfer::State> state = track(std::move(request), std::move(options.owner));
    state->callbacks = std::move(callbacks);
    if (std::optional<Failure> refused = refuse(state->request)) {
        complete(state, std::move(refused));
        return Transfer(state);
    }

    prepare(state);
    return Transfer(state);
}

void Http::addInterceptor(std::shared_ptr<Interceptor> interceptor, core::Lifetime owner) {
    std::erase_if(interceptors, [](const Added& added) { return added.owner.isEnded(); });
    interceptors.push_back({.interceptor = std::move(interceptor), .owner = std::move(owner)});
    interceptorCount = interceptors.size();
}

std::shared_ptr<Http::Transfer::State> Http::track(Request request, core::Lifetime owner) {
    auto state = std::make_shared<Transfer::State>();
    state->url = request.url;
    state->request = std::move(request);
    state->owner = std::move(owner);
    const std::scoped_lock lock(statesMutex);
    state->number = nextNumber++;
    std::erase_if(states, [](const std::weak_ptr<Transfer::State>& weak) { return weak.expired(); });
    states.push_back(state);
    return state;
}

// The interceptors prepare a request in the next poll of the event loop, on the frame thread, so no callback of the request runs before the call that made it returned, whatever thread made it.
void Http::prepare(const std::shared_ptr<Transfer::State>& state) {
    if (state->request.confidential || interceptorCount.load() == 0) {
        start(state);
        return;
    }

    // clang-format off
    jobs.postToFrame([this, state] {
        std::erase_if(interceptors, [](const Added& added) { return added.owner.isEnded(); });
        interceptorCount = interceptors.size();
        const std::vector<Added> current = interceptors;
        for (const Added& added : current) {
            if (isCancelled(*state)) {
                break;
            }

            if (added.owner.isEnded()) {
                continue;
            }

            state->passed.push_back(added);
            std::optional<Response> answered;
            try {
                answered = added.interceptor->prepare(state->number, state->request);
            } catch (const std::exception& error) {
                complete(state, Failure{Failure::Code::Callback, std::format("An interceptor of the request to \"{}\" failed: {}", state->url, core::ExceptionText::describe(error))});
                return;
            }

            if (answered) {
                answer(state, std::move(*answered));
                return;
            }
        }

        start(state);
    }, alive.getLifetime());
    // clang-format on
}

// A response of an interceptor reaches the callbacks of the request as a response of a server does, in one piece.
void Http::answer(const std::shared_ptr<Transfer::State>& state, Response response) {
    response.head.url = response.head.url.empty() ? state->request.url : response.head.url;
    response.head.contentLength = response.body.size();
    if (state->response) {
        *state->response = std::move(response);
        complete(state, std::nullopt);
        return;
    }

    state->head = response.head;
    if (!isOwnerEnded(*state)) {
        try {
            if (state->callbacks.onHead) {
                state->callbacks.onHead(response.head);
            }

            if (state->callbacks.onChunk && !response.body.empty()) {
                state->callbacks.onChunk(response.body);
            }

            if (state->callbacks.onProgress) {
                state->callbacks.onProgress({.received = response.body.size(), .total = response.body.size()});
            }
        } catch (const std::exception& error) {
            complete(state, Failure{Failure::Code::Callback, std::format("A callback of the request to \"{}\" failed: {}", state->url, core::ExceptionText::describe(error))});
            return;
        }
    }

    complete(state, std::nullopt);
}

// A request that its caller cancelled or whose owner ended before it left completes as cancelled without reaching the network.
void Http::start(const std::shared_ptr<Transfer::State>& state) {
    state->url = state->request.url;
    client::Request http;
    if (state->passed.empty()) {
        http.method = std::move(state->request.method);
        http.url = std::move(state->request.url);
        http.headers = std::move(state->request.headers);
        http.body = std::move(state->request.body);
    } else {
        http.method = state->request.method;
        http.url = state->request.url;
        http.headers = state->request.headers;
        http.body = state->request.body;
    }

    http.timeout = state->request.timeout;
    http.maxResponseBytes = state->request.maxResponseBytes;
    http.redirects = static_cast<client::RedirectPolicy>(state->request.redirects);
    http.maxRedirects = state->request.maxRedirects;

    client::HttpClient::Callbacks handlers;
    // clang-format off
    handlers.onHead = [state](const client::ResponseHead& response) {
        const Head head{.status = response.status, .url = response.url, .headers = response.headers, .contentLength = response.contentLength};
        if (state->response) {
            state->response->head = head;
            return;
        }

        if (!state->passed.empty()) {
            state->head = head;
        }

        if (isOwnerEnded(*state) || !state->callbacks.onHead) {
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

        if (isOwnerEnded(*state) || !state->callbacks.onChunk) {
            return;
        }

        state->callbacks.onChunk(chunk);
    };
    handlers.onProgress = [state](const client::Progress& progress) {
        if (isOwnerEnded(*state) || !state->callbacks.onProgress) {
            return;
        }

        state->callbacks.onProgress({.received = progress.received, .total = progress.total});
    };
    handlers.onComplete = [this, state](const std::optional<client::Error>& error) {
        complete(state, error ? std::optional(describeFailure(*state, static_cast<int>(error->code), error->message)) : std::nullopt);
    };
    // clang-format on

    const bool ownerEnded = isOwnerEnded(*state);
    std::unique_lock lock(state->mutex);
    if (ownerEnded || state->cancelRequested) {
        lock.unlock();
        complete(state, Failure{Failure::Code::Cancelled, "The request to \"" + state->url + "\" was cancelled."});
        return;
    }

    state->handle = client->send(std::move(http), std::move(handlers));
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

// A request whose owner ended stops at its next news, since the client hears of no owner that ends.
bool Http::isOwnerEnded(Transfer::State& state) {
    if (state.ownerEnded || !state.owner.isEnded()) {
        return state.ownerEnded;
    }

    state.ownerEnded = true;
    const std::scoped_lock lock(state.mutex);
    state.handle.cancel();
    return true;
}

// Whether nobody waits for the request any longer, so it needs no interceptor and no server.
bool Http::isCancelled(Transfer::State& state) {
    if (isOwnerEnded(state)) {
        return true;
    }

    const std::scoped_lock lock(state.mutex);
    return state.cancelRequested;
}

// The completion of the app runs as a job of the frame thread, so a completion that throws becomes an error of the engine instead of a line of the log.
void Http::complete(const std::shared_ptr<Transfer::State>& state, std::optional<Failure> failure) {
    state->completed = true;
    notifyInterceptors(state, failure);
    std::function<void(core::Result<void, Failure>)> onComplete = std::move(state->callbacks.onComplete);
    std::function<void(Result)> done = std::move(state->done);
    state->callbacks = {};
    if (isOwnerEnded(*state)) {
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

// Each interceptor hears the end of the request in a job of its own, so one that throws keeps no other from hearing it, and one whose owner ended meanwhile hears nothing more.
void Http::notifyInterceptors(const std::shared_ptr<Transfer::State>& state, const std::optional<Failure>& failure) {
    if (state->passed.empty()) {
        return;
    }

    const Response response = state->response.value_or(Response{.head = state->head.value_or(Head{}), .body = {}});
    const auto result = std::make_shared<const Result>(failure ? Result(*failure) : Result(response));
    auto request = std::make_shared<const Request>(state->request);
    for (const Added& added : state->passed) {
        // clang-format off
        jobs.postToFrame([added, request, result] {
            if (!added.owner.isEnded()) {
                added.interceptor->complete(*request, *result);
            }
        }, alive.getLifetime());
        // clang-format on
    }
}

Http::Failure Http::describeFailure(const Transfer::State& state, int code, const std::string& message) const {
    const std::string& url = state.url;
    const std::string hint = failureHint.empty() ? std::string() : " " + failureHint;
    switch (static_cast<client::ErrorCode>(code)) {
    case client::ErrorCode::Invalid:
        return {Failure::Code::Invalid, "The request to \"" + url + "\" cannot be sent: " + message};
    case client::ErrorCode::Unavailable:
        return {Failure::Code::Unavailable, "This platform sends no HTTP request, so \"" + url + "\" cannot be reached." + hint};
    case client::ErrorCode::Network:
        if (state.received > 0) {
            return {Failure::Code::Interrupted, "The connection to the server ended during the response of \"" + url + "\": " + message + hint};
        }

        return {Failure::Code::Offline, "The server of \"" + url + "\" could not be reached: " + message + hint};
    case client::ErrorCode::Tls:
        return {Failure::Code::Tls, "The secure connection to the server of \"" + url + "\" failed: " + message + hint};
    case client::ErrorCode::Timeout:
        return {Failure::Code::Timeout, "The request to \"" + url + "\" took longer than its timeout." + hint};
    case client::ErrorCode::Cancelled:
        return {Failure::Code::Cancelled, "The request to \"" + url + "\" was cancelled."};
    case client::ErrorCode::TooLarge:
        return {Failure::Code::TooLarge, "The response of \"" + url + "\" is larger than the most bytes that the request takes, so raise that limit."};
    case client::ErrorCode::Redirect:
        return {Failure::Code::Redirect, "The request to \"" + url + "\" was redirected, which it refuses: " + message};
    case client::ErrorCode::Callback:
        return {Failure::Code::Callback, "A callback of the request to \"" + url + "\" failed: " + message};
    }

    return {Failure::Code::Offline, "The request to \"" + url + "\" failed: " + message + hint};
}

} // namespace haylen::net
