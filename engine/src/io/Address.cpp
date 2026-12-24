#include "io/Address.hpp"

namespace haylen::io {

std::string Address::describe(std::string_view address) {
    const std::size_t scheme = address.find("://");
    if (scheme == std::string_view::npos) {
        return std::string(address);
    }

    const std::size_t start = scheme + 3;
    std::string_view rest = address.substr(start);
    rest = rest.substr(0, rest.find_first_of("?#"));

    // An at sign after the first slash belongs to the path, while the user before the host may hold several.
    const std::size_t user = rest.substr(0, rest.find('/')).rfind('@');
    if (user != std::string_view::npos) {
        rest.remove_prefix(user + 1);
    }

    return std::string(address.substr(0, start)) + std::string(rest);
}

} // namespace haylen::io
