#pragma once

#include <string>
#include <string_view>

#include "haylen/net/Http.hpp"

namespace haylen::net {

// Tells the failures of the HTTP client in the words of the engine, for the caller of a request and for the interceptors that hear how it ended.
class HttpFailures final {
  public:
    HttpFailures() = delete;

    // The code is the error code of the client of Varn, `started` tells whether the response began to arrive, and the hint is a sentence that ends the message, or empty.
    [[nodiscard]] static Http::Failure describe(const std::string& url, int code, const std::string& message, bool started, std::string_view hint);
};

} // namespace haylen::net
