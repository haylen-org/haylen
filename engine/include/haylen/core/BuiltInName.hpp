#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace haylen::core {

// The full name of what the engine itself holds in a registry that apps and plugins add to by name, such as `haylen.fade` of the easing or the component type that the engine calls `fade`. What an app or a plugin adds answers a short name before what the engine holds under it, so a name that the engine takes later breaks no app, and the full name always means the one of the engine.
class BuiltInName final {
  public:
    static constexpr std::string_view kPrefix = "haylen.";

    // Returns the short name of a full one, or nothing for a name that is short already.
    [[nodiscard]] static std::optional<std::string_view> read(std::string_view name) noexcept;
    [[nodiscard]] static std::string write(std::string_view shortName);

    // Throws `std::invalid_argument` for the name of something that is added which starts as the full names do.
    static void refuse(std::string_view name);
};

} // namespace haylen::core
