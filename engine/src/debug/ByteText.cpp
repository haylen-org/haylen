#include "debug/ByteText.hpp"

#include <format>
#include <iterator>
#include <string>

namespace haylen::debug {

void ByteText::append(std::string& text, std::int64_t bytes) {
    const auto amount = static_cast<double>(bytes);
    if (amount >= 1024.0 * 1024.0) {
        std::format_to(std::back_inserter(text), "{:.1f} MB", amount / (1024.0 * 1024.0));
    } else if (amount >= 1024.0) {
        std::format_to(std::back_inserter(text), "{:.1f} KB", amount / 1024.0);
    } else {
        std::format_to(std::back_inserter(text), "{} B", bytes);
    }
}

} // namespace haylen::debug
