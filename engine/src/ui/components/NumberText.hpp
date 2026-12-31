#pragma once

#include <optional>
#include <string_view>

namespace haylen::ui {

// Reads the numbers that people type into the fields of the UI.
class NumberText final {
  public:
    NumberText() = delete;

    // The number that the text stands for, or nothing for a text that is no finite number. The keypads of many regions write decimals after a comma, which counts as the point where the field takes decimals.
    [[nodiscard]] static std::optional<double> parse(std::string_view text, bool decimals);
};

} // namespace haylen::ui
