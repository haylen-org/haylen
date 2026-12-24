#pragma once

#include <exception>
#include <functional>
#include <string>

namespace haylen::test {

// Reads the sentence of what an action throws, which a person reads when a call is refused.
class Failure final {
  public:
    // Returns "no error" for an action that ends well.
    [[nodiscard]] static std::string describe(const std::function<void()>& action) {
        try {
            action();
        } catch (const std::exception& error) {
            return error.what();
        }

        return "no error";
    }
};

} // namespace haylen::test
