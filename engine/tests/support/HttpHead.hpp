#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace haylen::test {

// Reads the head of an HTTP/1.1 request that a test server received: its method, its target and its header fields, whose names match in any case.
class HttpHead final {
  public:
    HttpHead() = delete;

    [[nodiscard]] static std::string getMethod(std::string_view head);
    [[nodiscard]] static std::string getTarget(std::string_view head);

    // The value of the header field without the spaces around it, or nothing when the head lacks it.
    [[nodiscard]] static std::optional<std::string> findField(std::string_view head, std::string_view name);
};

} // namespace haylen::test
