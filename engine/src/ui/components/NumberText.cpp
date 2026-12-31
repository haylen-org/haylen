#include "ui/components/NumberText.hpp"

#include <cmath>
#include <string>
#include <system_error>

#include <fast_float/fast_float.h>

namespace haylen::ui {

std::optional<double> NumberText::parse(std::string_view text, bool decimals) {
    std::string written(text);
    if (const std::size_t comma = written.find(','); decimals && comma != std::string::npos && written.find('.') == std::string::npos) {
        written[comma] = '.';
    }

    double parsed = 0.0;
    const auto [end, error] = fast_float::from_chars(written.data(), written.data() + written.size(), parsed);
    const bool number = error == std::errc{} && end == written.data() + written.size() && std::isfinite(parsed);
    return number ? std::optional(parsed) : std::nullopt;
}

} // namespace haylen::ui
