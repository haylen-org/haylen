#include "content/HttpTransport.hpp"

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Result.hpp"
#include "varn/http/HttpClient.h"
#include "varn/runtime/Scheduler.h"

#include <algorithm>
#include <format>
#include <limits>
#include <memory>
#include <mutex>
#include <utility>

namespace haylen::content {

namespace client = varn::http::client;

struct HttpTransport::Download::State {
    Request request;
    Callbacks callbacks;
    std::mutex mutex;
    client::Handle handle;
    bool cancelled = false;

    // The request keeps its state alive until it completes, and the fields below change only on the thread that polls the loop. The answer must deliver `expected` bytes, those of the range or of the whole file that the server sent in its place.
    std::uint64_t received = 0;
    std::uint64_t expected = 0;
    std::optional<Error> failure;

    // Cancels the request once its owner ends.
    core::Connection ending;
};

void HttpTransport::Download::cancel() {
    if (!state) {
        return;
    }

    std::scoped_lock lock(state->mutex);
    state->cancelled = true;
    state->handle.cancel();
}

bool HttpTransport::Download::isActive() const {
    if (!state) {
        return false;
    }

    std::scoped_lock lock(state->mutex);
    return state->handle.active();
}

HttpTransport::HttpTransport(varn::runtime::Scheduler& scheduler, std::shared_ptr<client::HttpClientInterceptor> interceptor) : client(std::make_unique<client::HttpClient>(scheduler, std::move(interceptor))) {}

// A request that never completes, such as one that the app cancels as it stops, keeps its state and the transfer of the client alive through each other, so the transport lets both go when it ends.
HttpTransport::~HttpTransport() {
    for (const std::weak_ptr<Download::State>& weak : states) {
        if (const std::shared_ptr<Download::State> state = weak.lock()) {
            const std::scoped_lock lock(state->mutex);
            state->handle.cancel();
            state->handle = {};
            state->callbacks = {};
            state->ending.disconnect();
        }
    }
}

// A request whose owner ends stops at once, and its callbacks no longer run.
std::shared_ptr<Transport::Transfer> HttpTransport::fetch(Request request, Callbacks callbacks, core::Lifetime owner) {
    auto state = std::make_shared<Download::State>();
    state->request = std::move(request);
    state->callbacks = {.onStart = owner.guard(std::move(callbacks.onStart)), .onBytes = owner.guard(std::move(callbacks.onBytes)), .onComplete = owner.guard(std::move(callbacks.onComplete))};
    auto download = std::make_shared<Download>(state);
    state->ending = owner.onEnd([download] { download->cancel(); });
    std::erase_if(states, [](const std::weak_ptr<Download::State>& weak) { return weak.expired(); });
    states.push_back(state);
    send(state);
    return download;
}

void HttpTransport::send(const std::shared_ptr<Download::State>& state) {
    // Only a validator guarantees that the bytes held come from the same file, so a range without one starts again.
    if (state->request.validator.empty()) {
        state->request.held = 0;
    }

    const Request& request = state->request;
    client::Request http;
    http.url = request.url;
    std::uint64_t expected = request.maximumSize;
    if (request.size) {
        const std::uint64_t first = request.offset + request.held;
        expected = *request.size - request.held;
        http.headers.emplace_back("Range", std::format("bytes={}-{}", first, request.offset + *request.size - 1));

        if (request.held > 0) {
            http.headers.emplace_back("If-Range", request.validator);
        }
    }

    // A range takes no limit from the client, which would refuse a whole file before its head arrives, so its head reports a server that sends the whole file, and the bytes are counted here instead.
    http.maxResponseBytes = request.size ? std::numeric_limits<std::uint64_t>::max() : expected;
    http.timeout = request.timeout.value_or(getTimeout(request.fileSize.value_or(expected)));
    state->received = 0;
    state->expected = expected;

    client::HttpClient::Callbacks callbacks;
    // clang-format off
    callbacks.onHead = [state](const client::ResponseHead& head) {
        const std::optional<client::ContentRange> range = head.contentRange();
        std::optional<std::uint64_t> fileSize = range ? range->completeLength : std::nullopt;
        if (head.status == 200) {
            fileSize = head.contentLength;
        }

        receiveHead(*state, head.status, range ? std::optional(range->first) : std::nullopt, range ? std::optional(range->last) : std::nullopt, fileSize, readValidator(head.header("etag")));
    };
    callbacks.onChunk = [state](std::string_view chunk) {
        receiveBytes(*state, {reinterpret_cast<const std::uint8_t*>(chunk.data()), chunk.size()});
    };
    callbacks.onComplete = [this, state](const std::optional<client::Error>& error) {
        if (state->failure) {
            complete(state, std::move(state->failure));
            return;
        }

        complete(state, error ? std::optional(describeFailure(*state, static_cast<int>(error->code), error->message)) : std::nullopt);
    };
    // clang-format on

    std::scoped_lock lock(state->mutex);
    if (state->cancelled) {
        state->failure = Error(Error::Code::NetworkCancelled, "The download of \"" + request.url + "\" was cancelled.");
    }

    state->handle = client->send(std::move(http), std::move(callbacks));
    if (state->cancelled) {
        state->handle.cancel();
    }
}

void HttpTransport::receiveHead(Download::State& state, int status, std::optional<std::uint64_t> first, std::optional<std::uint64_t> last, std::optional<std::uint64_t> fileSize, std::string validator) {
    const Request& request = state.request;
    if (!request.size) {
        if (status != 200) {
            stop(state, Error(Error::Code::UnexpectedHttpStatus, std::format("The server answered \"{}\" with the status {} instead of the file.", request.url, status), {.httpStatus = status}));
            return;
        }

        state.callbacks.onStart({.validator = std::move(validator), .fileSize = fileSize});
        return;
    }

    // A server answers a range that it does not serve now, such as one of a file that a content delivery network has not cached yet, or a resumed range of a file that changed, with the whole file, which streams to the caller from its first byte. A whole file of another size than the caller knows is another file.
    if (status == 200) {
        const bool sized = fileSize && (!request.fileSize || *fileSize == *request.fileSize);
        if (!sized || *fileSize < request.offset + *request.size) {
            stop(state, Error(Error::Code::RangeUnsupported, std::format("The server of \"{}\" answered a byte range with a whole file of an unknown or another size, so the range cannot come from it.", request.url), {.httpStatus = status}));
            return;
        }

        state.expected = *fileSize;
        state.callbacks.onStart({.whole = true, .validator = std::move(validator), .fileSize = fileSize});
        return;
    }

    if (status != 206) {
        stop(state, Error(Error::Code::UnexpectedHttpStatus, std::format("The server answered the range of \"{}\" with the status {}.", request.url, status), {.httpStatus = status}));
        return;
    }

    const std::uint64_t expectedFirst = request.offset + request.held;
    const std::uint64_t expectedLast = request.offset + *request.size - 1;
    if (first != expectedFirst || last != expectedLast) {
        stop(state, Error(Error::Code::RangeUnsupported, std::format("The server answered the bytes {} to {} of \"{}\" with another range, and protected content needs a server that serves byte ranges exactly.", expectedFirst, expectedLast, request.url), {.httpStatus = status}));
        return;
    }

    state.callbacks.onStart({.resumed = request.held > 0, .validator = std::move(validator), .fileSize = fileSize});
}

void HttpTransport::receiveBytes(Download::State& state, std::span<const std::uint8_t> bytes) {
    if (state.failure) {
        return;
    }

    state.received += bytes.size();
    if (state.request.size && state.received > state.expected) {
        stop(state, Error(Error::Code::RangeUnsupported, std::format("The server sent more than the {} bytes it announced of \"{}\".", state.expected, state.request.url)));
        return;
    }

    try {
        state.callbacks.onBytes(bytes);
    } catch (const Error& error) {
        stop(state, error);
    } catch (const std::exception& error) {
        stop(state, Error(Error::Code::NetworkFailed, "The download of \"" + state.request.url + "\" stopped: " + core::ExceptionText::describe(error)));
    }
}

void HttpTransport::stop(Download::State& state, Error failure) {
    state.failure = std::move(failure);
    std::scoped_lock lock(state.mutex);
    state.handle.cancel();
}

void HttpTransport::complete(const std::shared_ptr<Download::State>& state, std::optional<Error> failure) {
    const Request& request = state->request;
    if (!failure && request.size && state->received != state->expected) {
        failure = Error(Error::Code::UpdateInterrupted, std::format("The download of \"{}\" ended after {} of {} bytes.", request.url, state->received, state->expected));
    }

    const std::function<void(core::Result<void, Error>)> onComplete = std::move(state->callbacks.onComplete);
    state->callbacks = {};
    state->ending.disconnect();
    onComplete(failure ? core::Result<void, Error>(std::move(*failure)) : core::Result<void, Error>());
}

Error HttpTransport::describeFailure(const Download::State& state, int code, const std::string& message) {
    const std::string& url = state.request.url;
    const Error::Details details{.platformMessage = message};
    switch (static_cast<client::ErrorCode>(code)) {
    case client::ErrorCode::Network:
        if (state.received > 0) {
            return {Error::Code::UpdateInterrupted, "The connection to the server ended during the download of \"" + url + "\": " + message, details};
        }

        return {Error::Code::NetworkOffline, "The server of \"" + url + "\" could not be reached: " + message, details};
    case client::ErrorCode::Timeout:
        return {Error::Code::NetworkTimeout, "The download of \"" + url + "\" took too long: " + message, details};
    case client::ErrorCode::Cancelled:
        return {Error::Code::NetworkCancelled, "The download of \"" + url + "\" was cancelled.", details};
    case client::ErrorCode::Tls:
        return {Error::Code::TlsFailed, "The secure connection to the server of \"" + url + "\" failed: " + message, details};
    default:
        return {Error::Code::NetworkFailed, "The download of \"" + url + "\" failed: " + message, details};
    }
}

std::string HttpTransport::readValidator(std::optional<std::string_view> etag) {
    // Only a strong entity tag names exact bytes, so a weak one never resumes a download.
    if (!etag || etag->starts_with("W/") || etag->size() < 2 || etag->front() != '"' || etag->back() != '"') {
        return {};
    }

    return std::string(*etag);
}

} // namespace haylen::content
