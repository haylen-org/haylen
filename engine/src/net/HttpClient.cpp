#include "haylen/net/HttpClient.hpp"

#include "varn/http/HttpClient.h"

#include <algorithm>
#include <cctype>
#include <mutex>
#include <utility>

#include "haylen/core/JobSystem.hpp"

namespace haylen::net {

const HttpClient::Options& HttpClient::kDefaultOptions = *new const Options();

namespace client = varn::http::client;

struct HttpClient::Transfer::State {
    std::string url;
    core::Lifetime owner;
    Callbacks callbacks;
    std::mutex mutex;
    client::Handle handle;

    // The fields below change only on the frame thread, which polls the loop.
    std::uint64_t received = 0;
    bool ownerEnded = false;
};

std::optional<std::string_view> HttpClient::Head::findHeader(std::string_view name) const noexcept {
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

void HttpClient::Transfer::cancel() const {
    if (!state) {
        return;
    }

    const std::scoped_lock lock(state->mutex);
    state->handle.cancel();
}

bool HttpClient::Transfer::isActive() const {
    if (!state) {
        return false;
    }

    const std::scoped_lock lock(state->mutex);
    return state->handle.active();
}

HttpClient::HttpClient(core::JobSystem& owningJobs, std::string hint) : client(std::make_unique<client::HttpClient>(owningJobs.getScheduler())), failureHint(std::move(hint)), jobs(owningJobs) {}

// A request that never completes keeps its state and the transfer of the client alive through each other, so the client lets both go when it ends.
HttpClient::~HttpClient() {
    for (const std::weak_ptr<Transfer::State>& weak : states) {
        if (const std::shared_ptr<Transfer::State> state = weak.lock()) {
            const std::scoped_lock lock(state->mutex);
            state->handle.cancel();
            state->handle = {};
            state->callbacks = {};
        }
    }
}

HttpClient::Transfer HttpClient::send(Request request, std::function<void(Result)> done, Options options) {
    auto response = std::make_shared<Response>();

    // clang-format off
    Callbacks callbacks{
        .onHead = [response](const Head& head) { response->head = head; },
        .onChunk = [response](std::string_view chunk) { response->body.append(chunk); },
        .onComplete = [response, done = std::move(done)](std::optional<Failure> failure) {
            if (!done) {
                return;
            }

            if (failure) {
                done({.response = std::nullopt, .failure = std::move(failure)});
                return;
            }

            done({.response = std::move(*response), .failure = std::nullopt});
        },
    };
    // clang-format on

    return stream(std::move(request), std::move(callbacks), std::move(options));
}

HttpClient::Transfer HttpClient::stream(Request request, Callbacks callbacks, Options options) {
    auto state = std::make_shared<Transfer::State>();
    state->url = request.url;
    state->owner = std::move(options.owner);
    state->callbacks = std::move(callbacks);
    std::erase_if(states, [](const std::weak_ptr<Transfer::State>& weak) { return weak.expired(); });
    states.push_back(state);
    if (std::optional<Failure> refused = refuse(request)) {
        complete(state, std::move(refused));
        return Transfer(state);
    }

    client::Request http;
    http.method = std::move(request.method);
    http.url = std::move(request.url);
    http.headers = std::move(request.headers);
    http.body = std::move(request.body);
    http.timeout = request.timeout;
    http.maxResponseBytes = request.maxResponseBytes;
    http.redirects = static_cast<client::RedirectPolicy>(request.redirects);
    http.maxRedirects = request.maxRedirects;

    client::HttpClient::Callbacks handlers;
    // clang-format off
    handlers.onHead = [state](const client::ResponseHead& response) {
        if (isOwnerEnded(*state) || !state->callbacks.onHead) {
            return;
        }

        state->callbacks.onHead({.status = response.status, .url = response.url, .headers = response.headers, .contentLength = response.contentLength});
    };
    handlers.onChunk = [state](std::string_view chunk) {
        state->received += chunk.size();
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

    const std::scoped_lock lock(state->mutex);
    state->handle = client->send(std::move(http), std::move(handlers));
    return Transfer(state);
}

std::optional<HttpClient::Failure> HttpClient::refuse(const Request& request) {
    if (request.timeout.count() <= 0) {
        return Failure{Failure::Code::Invalid, "The timeout of the request to \"" + request.url + "\" must be longer than zero."};
    }

    if (request.maxRedirects < 0) {
        return Failure{Failure::Code::Invalid, "The most redirects that the request to \"" + request.url + "\" follows cannot be negative."};
    }

    return std::nullopt;
}

// A request whose owner ended stops at its next news, since the client hears of no owner that ends.
bool HttpClient::isOwnerEnded(Transfer::State& state) {
    if (state.ownerEnded || !state.owner.isEnded()) {
        return state.ownerEnded;
    }

    state.ownerEnded = true;
    const std::scoped_lock lock(state.mutex);
    state.handle.cancel();
    return true;
}

// The completion of the app runs as a job of the frame thread, so a completion that throws becomes an error of the engine instead of a line of the log.
void HttpClient::complete(const std::shared_ptr<Transfer::State>& state, std::optional<Failure> failure) {
    std::function<void(std::optional<Failure>)> onComplete = std::move(state->callbacks.onComplete);
    state->callbacks = {};
    if (isOwnerEnded(*state) || !onComplete) {
        return;
    }

    jobs.postToFrame([onComplete = std::move(onComplete), failure = std::move(failure)]() mutable { onComplete(std::move(failure)); }, state->owner);
}

HttpClient::Failure HttpClient::describeFailure(const Transfer::State& state, int code, const std::string& message) const {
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
        return {Failure::Code::TooLarge, "The response of \"" + url + "\" is larger than the most bytes that the request takes, so raise that limit or stream the body."};
    case client::ErrorCode::Redirect:
        return {Failure::Code::Redirect, "The request to \"" + url + "\" was redirected, which it refuses: " + message};
    case client::ErrorCode::Callback:
        return {Failure::Code::Callback, "A callback of the request to \"" + url + "\" failed: " + message};
    }

    return {Failure::Code::Offline, "The request to \"" + url + "\" failed: " + message + hint};
}

} // namespace haylen::net
