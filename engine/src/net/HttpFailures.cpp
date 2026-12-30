#include "net/HttpFailures.hpp"

#include <format>

#include "varn/http/HttpClient.h"

namespace haylen::net {

namespace client = varn::http::client;

Http::Failure HttpFailures::describe(const std::string& url, int code, const std::string& message, bool started, std::string_view hint) {
    const std::string ending = hint.empty() ? std::string() : std::format(" {}", hint);
    switch (static_cast<client::ErrorCode>(code)) {
    case client::ErrorCode::Invalid:
        return {Http::Failure::Code::Invalid, "The request to \"" + url + "\" cannot be sent: " + message};
    case client::ErrorCode::Unavailable:
        return {Http::Failure::Code::Unavailable, "This platform sends no HTTP request, so \"" + url + "\" cannot be reached." + ending};
    case client::ErrorCode::Network:
        if (started) {
            return {Http::Failure::Code::Interrupted, "The connection to the server ended during the response of \"" + url + "\": " + message + ending};
        }

        return {Http::Failure::Code::Offline, "The server of \"" + url + "\" could not be reached: " + message + ending};
    case client::ErrorCode::Tls:
        return {Http::Failure::Code::Tls, "The secure connection to the server of \"" + url + "\" failed: " + message + ending};
    case client::ErrorCode::Timeout:
        // The sentence tells whether the timeout passed or the time that an interceptor held the request, and holds the hint already where the client knows it.
        return {Http::Failure::Code::Timeout, message.ends_with(hint) ? message : message + ending};
    case client::ErrorCode::Cancelled:
        return {Http::Failure::Code::Cancelled, "The request to \"" + url + "\" was cancelled."};
    case client::ErrorCode::TooLarge:
        return {Http::Failure::Code::TooLarge, "The response of \"" + url + "\" is larger than the most bytes that the request takes, so raise that limit."};
    case client::ErrorCode::Redirect:
        return {Http::Failure::Code::Redirect, "The request to \"" + url + "\" was redirected, which it refuses: " + message};
    case client::ErrorCode::Interceptor:
        return {Http::Failure::Code::Callback, message};
    case client::ErrorCode::Callback:
        return {Http::Failure::Code::Callback, "A callback of the request to \"" + url + "\" failed: " + message};
    }

    return {Http::Failure::Code::Offline, "The request to \"" + url + "\" failed: " + message + ending};
}

} // namespace haylen::net
