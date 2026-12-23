#include "net/NetworkEndpoint.hpp"

#include <charconv>
#include <cstddef>
#include <format>
#include <system_error>

namespace haylen::net {

std::optional<NetworkEndpoint> NetworkEndpoint::parse(std::string_view text) noexcept {
    const std::size_t colon = text.rfind(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }

    std::string_view host = text.substr(0, colon);
    const bool bracketed = host.starts_with('[') && host.ends_with(']');
    if (bracketed) {
        host = host.substr(1, host.size() - 2);
    }

    const std::optional<NetworkAddress> address = NetworkAddress::parse(host);
    if (!address || bracketed != (address->family == NetworkAddress::Family::V6)) {
        return std::nullopt;
    }

    NetworkEndpoint endpoint{.address = *address};
    const std::string_view port = text.substr(colon + 1);
    const auto [next, error] = std::from_chars(port.data(), port.data() + port.size(), endpoint.port);
    if (error != std::errc{} || next != port.data() + port.size() || endpoint.port == 0) {
        return std::nullopt;
    }

    return endpoint;
}

std::string NetworkEndpoint::toText() const {
    return address.family == NetworkAddress::Family::V6 ? std::format("[{}]:{}", address.toText(), port) : std::format("{}:{}", address.toText(), port);
}

} // namespace haylen::net
