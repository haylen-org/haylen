#include "net/FailureHint.hpp"

namespace haylen::net {

std::string FailureHint::append(const std::string& message, std::string_view hint) {
    if (hint.empty()) {
        return message;
    }

    return message + (message.ends_with('.') ? " " : ". ") + std::string(hint);
}

} // namespace haylen::net
