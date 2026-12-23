#include "haylen/core/Variant.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The keys stay empty for a list. The C form borrows the texts and the collections of the values, which the collection keeps unchanged for as long as it lives, and it holds a null in the place of an object, which never crosses.
struct Variant::Collection {
    std::vector<std::string> keys;
    std::vector<Variant> values;
    std::vector<HaylenString> contractKeys;
    std::vector<HaylenVariant> contractValues;
    bool crossing = true;
};

Variant Variant::fromBool(bool value) noexcept {
    return Variant(Data(std::in_place_type<bool>, value));
}

Variant Variant::fromInteger(std::int64_t value) noexcept {
    return Variant(Data(std::in_place_type<std::int64_t>, value));
}

Variant Variant::fromNumber(double value) noexcept {
    return Variant(Data(std::in_place_type<double>, value));
}

Variant Variant::fromString(std::string value) noexcept {
    return Variant(Data(std::in_place_type<std::string>, std::move(value)));
}

Variant Variant::fromVec2(math::Vec2 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec2>, value));
}

Variant Variant::fromVec3(math::Vec3 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec3>, value));
}

Variant Variant::fromVec4(math::Vec4 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec4>, value));
}

Variant Variant::fromDVec3(math::DVec3 value) noexcept {
    return Variant(Data(std::in_place_type<math::DVec3>, value));
}

Variant Variant::fromQuat(math::Quat value) noexcept {
    return Variant(Data(std::in_place_type<math::Quat>, value));
}

Variant Variant::fromColor(math::Color value) noexcept {
    return Variant(Data(std::in_place_type<math::Color>, value));
}

Variant Variant::fromObject(Object value) noexcept {
    return Variant(Data(std::in_place_type<Object>, value));
}

Variant Variant::fromList(std::vector<Variant> items) {
    return Variant(Data(std::in_place_type<List>, List{.collection = makeCollection({}, std::move(items))}));
}

Variant Variant::fromMap(std::vector<std::pair<std::string, Variant>> entries) {
    std::ranges::sort(entries, {}, &std::pair<std::string, Variant>::first);
    const auto twice = std::ranges::adjacent_find(entries, {}, &std::pair<std::string, Variant>::first);
    if (twice != entries.end()) {
        throw std::invalid_argument(std::format("A map holds the key \"{}\" twice.", twice->first));
    }

    std::vector<std::string> keys;
    std::vector<Variant> values;
    keys.reserve(entries.size());
    values.reserve(entries.size());
    for (auto& [key, value] : entries) {
        keys.push_back(std::move(key));
        values.push_back(std::move(value));
    }

    return Variant(Data(std::in_place_type<Map>, Map{.collection = makeCollection(std::move(keys), std::move(values))}));
}

bool Variant::getBool() const {
    if (const bool* value = std::get_if<bool>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Bool);
}

// A number without a fraction reads as an integer, since scripts and files do not always tell the two apart.
std::int64_t Variant::getInteger() const {
    if (const std::int64_t* value = std::get_if<std::int64_t>(&data)) {
        return *value;
    }

    const double* number = std::get_if<double>(&data);
    if (number == nullptr || !std::isfinite(*number) || std::trunc(*number) != *number) {
        throwWrongKind(Kind::Integer);
    }

    // The bounds are the powers of two that a double holds exactly, so the comparison itself never rounds.
    constexpr double kLowest = -9223372036854775808.0;
    if (*number < kLowest || *number >= -kLowest) {
        throwWrongKind(Kind::Integer);
    }

    return static_cast<std::int64_t>(*number);
}

double Variant::getNumber() const {
    if (const double* value = std::get_if<double>(&data)) {
        return *value;
    }

    if (const std::int64_t* value = std::get_if<std::int64_t>(&data)) {
        return static_cast<double>(*value);
    }

    throwWrongKind(Kind::Number);
}

const std::string& Variant::getString() const {
    if (const std::string* value = std::get_if<std::string>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::String);
}

math::Vec2 Variant::getVec2() const {
    if (const math::Vec2* value = std::get_if<math::Vec2>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec2);
}

math::Vec3 Variant::getVec3() const {
    if (const math::Vec3* value = std::get_if<math::Vec3>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec3);
}

math::Vec4 Variant::getVec4() const {
    if (const math::Vec4* value = std::get_if<math::Vec4>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec4);
}

math::DVec3 Variant::getDVec3() const {
    if (const math::DVec3* value = std::get_if<math::DVec3>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Dvec3);
}

math::Quat Variant::getQuat() const {
    if (const math::Quat* value = std::get_if<math::Quat>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Quat);
}

math::Color Variant::getColor() const {
    if (const math::Color* value = std::get_if<math::Color>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Color);
}

Variant::Object Variant::getObject() const {
    if (const Object* value = std::get_if<Object>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Object);
}

std::span<const Variant> Variant::getList() const {
    return getCollection(Kind::List).values;
}

std::span<const std::string> Variant::getKeys() const {
    return getCollection(Kind::Map).keys;
}

std::span<const Variant> Variant::getValues() const {
    return getCollection(Kind::Map).values;
}

const Variant* Variant::find(std::string_view key) const {
    const Collection& map = getCollection(Kind::Map);
    const auto found = std::ranges::lower_bound(map.keys, key, {}, [](const std::string& known) { return std::string_view(known); });
    if (found == map.keys.end() || *found != key) {
        return nullptr;
    }

    return &map.values[static_cast<std::size_t>(found - map.keys.begin())];
}

HaylenVariantList Variant::getContractList() const {
    const Collection& list = getCollection(Kind::List);
    return {.items = list.contractValues.data(), .count = list.contractValues.size()};
}

bool Variant::canCross() const noexcept {
    if (const List* list = std::get_if<List>(&data)) {
        return list->collection->crossing;
    }

    if (const Map* map = std::get_if<Map>(&data)) {
        return map->collection->crossing;
    }

    return getKind() != Kind::Object;
}

HaylenVariantMap Variant::getContractMap() const {
    const Collection& map = getCollection(Kind::Map);
    return {.keys = map.contractKeys.data(), .values = map.contractValues.data(), .count = map.contractValues.size()};
}

void Variant::throwWrongKind(Kind expected) const {
    throw std::invalid_argument(std::format("Expected a value of the kind \"{}\", but got one of the kind \"{}\".", core::EnumNames<Kind>::name(expected), core::EnumNames<Kind>::name(getKind())));
}

void Variant::throwWrongItem(std::size_t index, Kind expected, std::string_view reason) {
    throw std::invalid_argument(std::format("Every item of the list must be a value of the kind \"{}\", and item {} is not. {}", core::EnumNames<Kind>::name(expected), index + 1, reason));
}

void Variant::throwOutOfRange(std::int64_t value) {
    throw std::invalid_argument(std::format("The integer {} is out of the range that this value takes.", value));
}

void Variant::throwOutOfRange(std::uint64_t value) {
    throw std::invalid_argument(std::format("The integer {} is larger than the largest integer that a value holds.", value));
}

bool Variant::isEqual(const Collection& first, const Collection& second) {
    return first.keys == second.keys && first.values == second.values;
}

// The C form is made once here, so handing a list or a map to the plugin contract copies nothing. A value that holds an object, itself or inside a list or a map, leaves the collection unable to cross.
std::shared_ptr<const Variant::Collection> Variant::makeCollection(std::vector<std::string> keys, std::vector<Variant> values) {
    auto collection = std::make_shared<Collection>();
    collection->keys = std::move(keys);
    collection->values = std::move(values);
    collection->contractKeys.reserve(collection->keys.size());
    for (const std::string& key : collection->keys) {
        collection->contractKeys.push_back(ContractValues::toC(std::string_view(key)));
    }

    collection->contractValues.reserve(collection->values.size());
    for (const Variant& value : collection->values) {
        const bool crossing = value.canCross();
        collection->crossing = collection->crossing && crossing;
        collection->contractValues.push_back(crossing ? ContractValues::toC(value) : HaylenVariant{});
    }

    return collection;
}

const Variant::Collection& Variant::getCollection(Kind expected) const {
    if (const List* list = std::get_if<List>(&data); list != nullptr && expected == Kind::List) {
        return *list->collection;
    }

    if (const Map* map = std::get_if<Map>(&data); map != nullptr && expected == Kind::Map) {
        return *map->collection;
    }

    throwWrongKind(expected);
}

void Variant::requireObjectType(const Object& object, const std::type_info& expected) {
    if (object.type == nullptr || *object.type != expected) {
        throw std::invalid_argument("The object is not of the type that this value takes.");
    }
}

} // namespace haylen::core
