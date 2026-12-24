#pragma once

#include <string>
#include <string_view>

namespace haylen::io {

// How the sentences that people read write the address that a file came from, on the error screen, in the log and in what a page reports.
class Address final {
  public:
    Address() = delete;

    // The scheme, the host and the path of the address. The user, the query and the fragment stay out, since a download address often carries a signed token there. A path on disk stays as it is.
    [[nodiscard]] static std::string describe(std::string_view address);
};

} // namespace haylen::io
