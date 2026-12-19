#include "haylen/input/Gesture.hpp"

#include <algorithm>

namespace haylen::input {

std::string_view Gesture::typeName(Type value) noexcept {
    return core::EnumNames<Type>::name(value);
}

} // namespace haylen::input
