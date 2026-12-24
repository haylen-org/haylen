#pragma once

#include <optional>

#include <haylen/core/Variant.hpp>

namespace native_demo_plugin {

// The data of a lobby of the demo matchmaker, a map of texts, numbers and booleans, which searches filter by.
class LobbyData final {
  public:
    // Reads a map of texts, numbers and booleans, or null for an empty map, and answers nothing for any other value.
    [[nodiscard]] static std::optional<haylen::core::Variant> read(const haylen::core::Variant& value);

    // Tells whether the data holds every value of a filter under the same key.
    [[nodiscard]] static bool holds(const haylen::core::Variant& data, const haylen::core::Variant& filter);

  private:
    [[nodiscard]] static bool isPlain(const haylen::core::Variant& value) noexcept;
    [[nodiscard]] static bool isNumber(const haylen::core::Variant& value) noexcept;
    [[nodiscard]] static bool same(const haylen::core::Variant& left, const haylen::core::Variant& right);
};

} // namespace native_demo_plugin
