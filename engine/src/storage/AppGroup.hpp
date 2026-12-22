#pragma once

#include <cstddef>
#include <string_view>

namespace haylen::storage {

// The rule of the identifiers of app groups, such as `group.com.example.notes`, which name a folder, a database of a browser and a lock of the Web Locks API on every platform.
class AppGroup final {
  public:
    static constexpr std::size_t kMaxLength = 128;

    AppGroup() = delete;

    [[nodiscard]] static bool isValid(std::string_view group) noexcept;

    // Throws `std::invalid_argument` with the sentence that says what an identifier of an app group takes.
    static void check(std::string_view group);

  private:
    [[nodiscard]] static bool isAlphanumeric(char character) noexcept;
    [[nodiscard]] static bool isAllowed(char character) noexcept;
};

} // namespace haylen::storage
