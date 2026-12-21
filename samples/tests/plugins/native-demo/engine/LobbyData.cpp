#include "LobbyData.hpp"

#include <cstddef>
#include <utility>

#include "Contract.hpp"

namespace native_demo {

std::optional<LobbyData> LobbyData::read(HaylenVariant value) {
    LobbyData data;
    if (value.kind == HAYLEN_VARIANT_NULL) {
        return data;
    }

    if (value.kind != HAYLEN_VARIANT_MAP) {
        return std::nullopt;
    }

    const HaylenVariantMap& map = value.value.map;
    for (std::size_t index = 0; index < map.count; ++index) {
        std::optional<Value> entry = readValue(map.values[index]);
        if (!entry) {
            return std::nullopt;
        }

        data.entries.insert_or_assign(std::string(Contract::view(map.keys[index])), std::move(*entry));
    }

    return data;
}

bool LobbyData::holds(const LobbyData& filter) const {
    for (const auto& [key, wanted] : filter.entries) {
        const auto held = entries.find(key);
        if (held == entries.end() || !same(held->second, wanted)) {
            return false;
        }
    }

    return true;
}

// The keys of a map run in ascending byte order, which the order of the entries already keeps.
HaylenVariant LobbyData::view() {
    keys.clear();
    values.clear();
    for (const auto& [key, value] : entries) {
        keys.push_back(Contract::text(key));
        values.push_back(viewOf(value));
    }

    HaylenVariant variant{};
    variant.kind = HAYLEN_VARIANT_MAP;
    variant.value.map = {keys.data(), values.data(), keys.size()};
    return variant;
}

std::optional<LobbyData::Value> LobbyData::readValue(const HaylenVariant& value) {
    switch (value.kind) {
    case HAYLEN_VARIANT_BOOL:
        return value.value.boolean;
    case HAYLEN_VARIANT_INTEGER:
        return value.value.integer;
    case HAYLEN_VARIANT_NUMBER:
        return value.value.number;
    case HAYLEN_VARIANT_STRING:
        return std::string(Contract::view(value.value.string));
    default:
        return std::nullopt;
    }
}

HaylenVariant LobbyData::viewOf(const Value& value) {
    HaylenVariant variant{};
    if (const auto* boolean = std::get_if<bool>(&value)) {
        variant.kind = HAYLEN_VARIANT_BOOL;
        variant.value.boolean = *boolean;
    } else if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        variant.kind = HAYLEN_VARIANT_INTEGER;
        variant.value.integer = *integer;
    } else if (const auto* number = std::get_if<double>(&value)) {
        variant.kind = HAYLEN_VARIANT_NUMBER;
        variant.value.number = *number;
    } else {
        variant.kind = HAYLEN_VARIANT_STRING;
        variant.value.string = Contract::text(std::get<std::string>(value));
    }

    return variant;
}

// An integer and a number of the same value are the same, as they are in Lua.
bool LobbyData::same(const Value& left, const Value& right) {
    const auto* leftInteger = std::get_if<std::int64_t>(&left);
    const auto* rightNumber = std::get_if<double>(&right);
    if (leftInteger != nullptr && rightNumber != nullptr) {
        return static_cast<double>(*leftInteger) == *rightNumber;
    }

    const auto* leftNumber = std::get_if<double>(&left);
    const auto* rightInteger = std::get_if<std::int64_t>(&right);
    if (leftNumber != nullptr && rightInteger != nullptr) {
        return *leftNumber == static_cast<double>(*rightInteger);
    }

    return left == right;
}

} // namespace native_demo
