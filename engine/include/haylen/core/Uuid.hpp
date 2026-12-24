#pragma once

#include <string>

namespace haylen::core {

// Makes unique identifiers in the form of RFC 9562, such as `f47ac10b-58cc-4372-a567-0e02b2c3d479`, on any thread. Neither is a secret, so a token comes from `Crypto::randomBytes`.
class Uuid final {
  public:
    // Returns an identifier of version 4, all of random bits, which tells nothing about where or when it was made.
    [[nodiscard]] static std::string makeV4();

    // Returns an identifier of version 7, which starts with the time in milliseconds, so the texts sort by the order in which they were made, as the keys of a database need.
    [[nodiscard]] static std::string makeV7();
};

} // namespace haylen::core
