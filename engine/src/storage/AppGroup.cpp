#include "storage/AppGroup.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace haylen::storage {

bool AppGroup::isValid(std::string_view group) noexcept {
    if (group.empty() || group.size() > kMaxLength) {
        return false;
    }

    return isAlphanumeric(group.front()) && std::ranges::all_of(group, &AppGroup::isAllowed);
}

bool AppGroup::isAlphanumeric(char character) noexcept {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9');
}

bool AppGroup::isAllowed(char character) noexcept {
    return isAlphanumeric(character) || character == '.' || character == '-' || character == '_';
}

void AppGroup::check(std::string_view group) {
    if (!isValid(group)) {
        throw std::invalid_argument("The app group \"" + std::string(group) + "\" is not a valid identifier. Use 1 to 128 letters, digits, dots, dashes or underscores that start with a letter or a digit, such as \"group.com.example.notes\".");
    }
}

} // namespace haylen::storage
