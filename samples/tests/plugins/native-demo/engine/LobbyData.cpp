#include "LobbyData.hpp"

#include <algorithm>
#include <cstddef>

namespace native_demo_plugin {

using haylen::core::Variant;

std::optional<Variant> LobbyData::read(const Variant& value) {
    if (value.isNil()) {
        return Variant::fromMap({});
    }

    if (value.getKind() != Variant::Kind::Map || !std::ranges::all_of(value.getValues(), isPlain)) {
        return std::nullopt;
    }

    return value;
}

bool LobbyData::holds(const Variant& data, const Variant& filter) {
    for (std::size_t index = 0; index < filter.getKeys().size(); ++index) {
        const Variant* held = data.find(filter.getKeys()[index]);
        if (held == nullptr || !same(*held, filter.getValues()[index])) {
            return false;
        }
    }

    return true;
}

bool LobbyData::isPlain(const Variant& value) noexcept {
    return isNumber(value) || value.getKind() == Variant::Kind::Boolean || value.getKind() == Variant::Kind::String;
}

bool LobbyData::isNumber(const Variant& value) noexcept {
    return value.getKind() == Variant::Kind::Integer || value.getKind() == Variant::Kind::Number;
}

// An integer and a number of the same value are the same, as they are in Lua.
bool LobbyData::same(const Variant& left, const Variant& right) {
    if (left.getKind() != right.getKind() && isNumber(left) && isNumber(right)) {
        return left.getNumber() == right.getNumber();
    }

    return left == right;
}

} // namespace native_demo_plugin
