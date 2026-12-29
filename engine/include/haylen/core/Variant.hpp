#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {

// A value of one kind that the type registry reads and writes, such as the zoom of a camera, the width of a resized window or the scene that loaded, and that calls hand over as it is, such as the parameters of a scene. An enum travels as an integer, and the property that holds it knows its names. An object is a reference to something that lives elsewhere, valid while the call that hands it out runs. A list holds values in order and a map holds values by text keys, and both are immutable and shared by their copies. Making and copying a value of any kind but a string, a list and a map allocates nothing, and copying a list or a map allocates nothing either.
class Variant final {
  public:
    enum class Kind : std::uint8_t {
        Null,
        Boolean,
        Integer,
        Number,
        String,
        Vec2,
        Vec3,
        Vec4,
        Quat,
        Color,
        Object,
        List,
        Map,
        Dvec3,
    };

    // A reference to an object that a value reads but never changes, such as the scene of an event. A null pointer refers to no object. C++ names the type of the object by its C++ type and the plugin contract by its id in the type registry, which `TypeRegistry::resolve` completes from each other, and a type that a plugin registers has no C++ type.
    struct Object {
        const std::type_info* type = nullptr;
        const void* pointer = nullptr;
        std::optional<std::uint32_t> typeId{};

        // Two references are equal when they hold the same address and no name of the type that both know differs, so a value of a C++ pointer equals the one that the contract makes of the same object.
        [[nodiscard]] bool operator==(const Object& other) const noexcept {
            const bool sameType = type == nullptr || other.type == nullptr || *type == *other.type;
            const bool sameId = !typeId || !other.typeId || *typeId == *other.typeId;
            return pointer == other.pointer && sameType && sameId;
        }
    };

    Variant() = default;

    [[nodiscard]] static Variant fromBool(bool value) noexcept;
    [[nodiscard]] static Variant fromInteger(std::int64_t value) noexcept;
    [[nodiscard]] static Variant fromNumber(double value) noexcept;
    [[nodiscard]] static Variant fromString(std::string value) noexcept;
    [[nodiscard]] static Variant fromVec2(math::Vec2 value) noexcept;
    [[nodiscard]] static Variant fromVec3(math::Vec3 value) noexcept;
    [[nodiscard]] static Variant fromVec4(math::Vec4 value) noexcept;
    [[nodiscard]] static Variant fromDVec3(math::DVec3 value) noexcept;
    [[nodiscard]] static Variant fromQuat(math::Quat value) noexcept;
    [[nodiscard]] static Variant fromColor(math::Color value) noexcept;
    [[nodiscard]] static Variant fromObject(Object value) noexcept;
    [[nodiscard]] static Variant fromList(std::vector<Variant> items);

    // Makes a map of the entries, which it keeps in ascending byte order of their keys. Throws `std::invalid_argument` for a key that two entries share.
    [[nodiscard]] static Variant fromMap(std::vector<std::pair<std::string, Variant>> entries);

    [[nodiscard]] Kind getKind() const noexcept {
        return static_cast<Kind>(data.index());
    }
    [[nodiscard]] bool isNil() const noexcept {
        return getKind() == Kind::Null;
    }

    // Each getter throws `std::invalid_argument` for a value of another kind, except that a number reads an integer too and an integer reads a number without a fraction.
    [[nodiscard]] bool getBool() const;
    [[nodiscard]] std::int64_t getInteger() const;
    [[nodiscard]] double getNumber() const;
    [[nodiscard]] const std::string& getString() const;
    [[nodiscard]] math::Vec2 getVec2() const;
    [[nodiscard]] math::Vec3 getVec3() const;
    [[nodiscard]] math::Vec4 getVec4() const;
    [[nodiscard]] math::DVec3 getDVec3() const;
    [[nodiscard]] math::Quat getQuat() const;
    [[nodiscard]] math::Color getColor() const;
    [[nodiscard]] Object getObject() const;
    [[nodiscard]] std::span<const Variant> getList() const;

    // The keys of a map in ascending byte order, and its values at the places of their keys.
    [[nodiscard]] std::span<const std::string> getKeys() const;
    [[nodiscard]] std::span<const Variant> getValues() const;

    // Returns the value of the key of a map, or null when the map has no such key. Throws `std::invalid_argument` for a value that is no map.
    [[nodiscard]] const Variant* find(std::string_view key) const;

    // Whether the value crosses the plugin contract to a receiver that may keep it: every value but an object, which crosses only for the length of a call of the type registry, and a list or a map that holds one.
    [[nodiscard]] bool canCross() const noexcept;

    // The C form of the value, whose text, items, keys and values stay in this value, so it lives as long as this value. A list and a map made their C form once and keep it, so they cross the plugin contract without a copy. A value that cannot cross is null in it.
    [[nodiscard]] HaylenVariant getContractValue() const noexcept;

    // Returns the kind that holds values of the C++ type, or nothing for a type that no kind holds. Every arithmetic type is a number or an integer, an enum with names is an integer, a pointer to a class is an object, an optional value is the kind of its value, which an empty optional reads as null, and a `std::vector` of a type that a kind holds is a list, such as the points of a curve in a `std::vector<math::Vec2>`.
    template <typename Value> [[nodiscard]] static constexpr std::optional<Kind> kindOf() noexcept {
        using Plain = std::remove_cvref_t<Value>;
        if constexpr (isOptional<Plain>()) {
            return kindOf<typename Plain::value_type>();
        } else if constexpr (isVector<Plain>()) {
            return kindOf<typename Plain::value_type>().has_value() ? std::optional<Kind>(Kind::List) : std::nullopt;
        } else if constexpr (isMap<Plain>()) {
            return kindOf<typename Plain::mapped_type>().has_value() ? std::optional<Kind>(Kind::Map) : std::nullopt;
        } else if constexpr (std::is_same_v<Plain, bool>) {
            return Kind::Boolean;
        } else if constexpr (std::is_floating_point_v<Plain>) {
            return Kind::Number;
        } else if constexpr (std::is_integral_v<Plain>) {
            return Kind::Integer;
        } else if constexpr (NamedEnum<Plain>) {
            return Kind::Integer;
        } else if constexpr (std::is_same_v<Plain, std::string> || std::is_same_v<Plain, std::string_view>) {
            return Kind::String;
        } else if constexpr (std::is_same_v<Plain, math::Vec2>) {
            return Kind::Vec2;
        } else if constexpr (std::is_same_v<Plain, math::Vec3>) {
            return Kind::Vec3;
        } else if constexpr (std::is_same_v<Plain, math::Vec4>) {
            return Kind::Vec4;
        } else if constexpr (std::is_same_v<Plain, math::DVec3>) {
            return Kind::Dvec3;
        } else if constexpr (std::is_same_v<Plain, math::Quat>) {
            return Kind::Quat;
        } else if constexpr (std::is_same_v<Plain, math::Color>) {
            return Kind::Color;
        } else if constexpr (std::is_pointer_v<Plain> && std::is_class_v<std::remove_pointer_t<Plain>>) {
            return Kind::Object;
        } else {
            return std::nullopt;
        }
    }

    // Makes the value that holds a C++ value of a type that `kindOf` knows. Throws `std::invalid_argument` for an unsigned integer above the largest integer of a value.
    template <typename Value> [[nodiscard]] static Variant of(const Value& value) {
        using Plain = std::remove_cvref_t<Value>;
        static_assert(kindOf<Plain>().has_value(), "No kind of value holds this type.");
        if constexpr (isOptional<Plain>()) {
            return value.has_value() ? of(*value) : Variant();
        } else if constexpr (isVector<Plain>()) {
            std::vector<Variant> items;
            items.reserve(value.size());
            for (const auto& item : value) {
                items.push_back(of<typename Plain::value_type>(item));
            }

            return fromList(std::move(items));
        } else if constexpr (isMap<Plain>()) {
            std::vector<std::pair<std::string, Variant>> entries;
            entries.reserve(value.size());
            for (const auto& [key, item] : value) {
                entries.emplace_back(key, of(item));
            }

            return fromMap(std::move(entries));
        } else if constexpr (std::is_same_v<Plain, bool>) {
            return fromBool(value);
        } else if constexpr (std::is_floating_point_v<Plain>) {
            return fromNumber(static_cast<double>(value));
        } else if constexpr (std::is_integral_v<Plain>) {
            return fromInteger(widen(value));
        } else if constexpr (std::is_enum_v<Plain>) {
            return fromInteger(widen(static_cast<std::underlying_type_t<Plain>>(value)));
        } else if constexpr (std::is_same_v<Plain, std::string> || std::is_same_v<Plain, std::string_view>) {
            return fromString(std::string(value));
        } else if constexpr (std::is_same_v<Plain, math::Vec2>) {
            return fromVec2(value);
        } else if constexpr (std::is_same_v<Plain, math::Vec3>) {
            return fromVec3(value);
        } else if constexpr (std::is_same_v<Plain, math::Vec4>) {
            return fromVec4(value);
        } else if constexpr (std::is_same_v<Plain, math::DVec3>) {
            return fromDVec3(value);
        } else if constexpr (std::is_same_v<Plain, math::Quat>) {
            return fromQuat(value);
        } else if constexpr (std::is_same_v<Plain, math::Color>) {
            return fromColor(value);
        } else {
            return fromObject(Object{.type = &typeid(std::remove_cv_t<std::remove_pointer_t<Plain>>), .pointer = value});
        }
    }

    // Reads the value as a C++ value of a type that `kindOf` knows, where an object reads as a pointer to a constant object, null reads as an empty optional and as a null pointer and a list reads as a `std::vector` whose items each read as its item type. Throws `std::invalid_argument` for a value of another kind, an integer out of the range of the type, an object of another type and a list with an item that its item type does not take.
    template <typename Value> [[nodiscard]] Value to() const {
        using Plain = std::remove_cvref_t<Value>;
        static_assert(kindOf<Plain>().has_value() && !std::is_same_v<Plain, std::string_view>, "No kind of value holds this type.");
        if constexpr (isOptional<Plain>()) {
            return isNil() ? Plain() : Plain(to<typename Plain::value_type>());
        } else if constexpr (isVector<Plain>()) {
            using Item = typename Plain::value_type;
            const std::span<const Variant> items = getList();
            Plain result;
            result.reserve(items.size());
            for (std::size_t index = 0; index < items.size(); ++index) {
                try {
                    result.push_back(items[index].to<Item>());
                } catch (const std::invalid_argument& failure) {
                    throwWrongItem(index, *kindOf<Item>(), failure.what());
                }
            }

            return result;
        } else if constexpr (isMap<Plain>()) {
            const std::span<const std::string> keys = getKeys();
            const std::span<const Variant> values = getValues();
            Plain result;
            for (std::size_t index = 0; index < keys.size(); ++index) {
                result.emplace(keys[index], values[index].to<typename Plain::mapped_type>());
            }

            return result;
        } else if constexpr (std::is_same_v<Plain, bool>) {
            return getBool();
        } else if constexpr (std::is_floating_point_v<Plain>) {
            return static_cast<Plain>(getNumber());
        } else if constexpr (std::is_integral_v<Plain>) {
            return checkRange<Plain>(getInteger());
        } else if constexpr (std::is_enum_v<Plain>) {
            return static_cast<Plain>(checkRange<std::underlying_type_t<Plain>>(getInteger()));
        } else if constexpr (std::is_same_v<Plain, std::string>) {
            return getString();
        } else if constexpr (std::is_same_v<Plain, math::Vec2>) {
            return getVec2();
        } else if constexpr (std::is_same_v<Plain, math::Vec3>) {
            return getVec3();
        } else if constexpr (std::is_same_v<Plain, math::Vec4>) {
            return getVec4();
        } else if constexpr (std::is_same_v<Plain, math::DVec3>) {
            return getDVec3();
        } else if constexpr (std::is_same_v<Plain, math::Quat>) {
            return getQuat();
        } else if constexpr (std::is_same_v<Plain, math::Color>) {
            return getColor();
        } else {
            static_assert(std::is_const_v<std::remove_pointer_t<Plain>>, "A value reads an object as a pointer to a constant object.");
            if (isNil()) {
                return nullptr;
            }

            const Object object = getObject();
            requireObjectType(object, typeid(std::remove_cv_t<std::remove_pointer_t<Plain>>));
            return static_cast<Plain>(object.pointer);
        }
    }

    // Whether the C++ type is a `std::optional`, whose empty value a variant holds as null.
    template <typename Value> [[nodiscard]] static constexpr bool isOptional() noexcept {
        if constexpr (requires { typename Value::value_type; }) {
            return std::is_same_v<Value, std::optional<typename Value::value_type>>;
        } else {
            return false;
        }
    }

    // Whether the C++ type is a `std::vector`, which a variant holds as a list.
    template <typename Value> [[nodiscard]] static constexpr bool isVector() noexcept {
        if constexpr (requires { typename Value::value_type; }) {
            return std::is_same_v<Value, std::vector<typename Value::value_type>>;
        } else {
            return false;
        }
    }

    // Whether the C++ type is a `std::map` from texts, which a variant holds as a map.
    template <typename Value> [[nodiscard]] static constexpr bool isMap() noexcept {
        if constexpr (requires { typename Value::mapped_type; }) {
            return std::is_same_v<Value, std::map<std::string, typename Value::mapped_type>>;
        } else {
            return false;
        }
    }

    [[nodiscard]] bool operator==(const Variant&) const = default;

  private:
    // The values of a list or a map with their C form, which the list or the map and its copies share.
    struct Collection;

    // A list and a map hold their collection, and two of them are equal when their keys and values are.
    struct List {
        std::shared_ptr<const Collection> collection;

        friend bool operator==(const List& first, const List& second) {
            return first.isEqualTo(second);
        }

        [[nodiscard]] bool isEqualTo(const List& other) const {
            return isEqual(*collection, *other.collection);
        }
    };

    struct Map {
        std::shared_ptr<const Collection> collection;

        friend bool operator==(const Map& first, const Map& second) {
            return first.isEqualTo(second);
        }

        [[nodiscard]] bool isEqualTo(const Map& other) const {
            return isEqual(*collection, *other.collection);
        }
    };

    using Data = std::variant<std::monostate, bool, std::int64_t, double, std::string, math::Vec2, math::Vec3, math::Vec4, math::Quat, math::Color, Object, List, Map, math::DVec3>;

    explicit Variant(Data value) noexcept : data(std::move(value)) {}

    template <std::integral Integer> [[nodiscard]] static std::int64_t widen(Integer value) {
        if (!std::in_range<std::int64_t>(value)) {
            throwOutOfRange(static_cast<std::uint64_t>(value));
        }

        return static_cast<std::int64_t>(value);
    }

    template <std::integral Integer> [[nodiscard]] static Integer checkRange(std::int64_t value) {
        if (!std::in_range<Integer>(value)) {
            throwOutOfRange(value);
        }

        return static_cast<Integer>(value);
    }

    [[noreturn]] void throwWrongKind(Kind expected) const;
    [[noreturn]] static void throwWrongItem(std::size_t index, Kind expected, std::string_view reason);
    [[noreturn]] static void throwOutOfRange(std::int64_t value);
    [[noreturn]] static void throwOutOfRange(std::uint64_t value);
    static void requireObjectType(const Object& object, const std::type_info& expected);
    [[nodiscard]] static bool isEqual(const Collection& first, const Collection& second);
    [[nodiscard]] static std::shared_ptr<const Collection> makeCollection(std::vector<std::string> keys, std::vector<Variant> values);
    [[nodiscard]] const Collection& getCollection(Kind expected) const;

    Data data;
};

template <> struct EnumNames<haylen::core::Variant::Kind> : EnumTable<haylen::core::Variant::Kind> {
    static constexpr std::array<Entry, 14> kNames{{
        {"null", Value::Null},
        {"boolean", Value::Boolean},
        {"integer", Value::Integer},
        {"number", Value::Number},
        {"string", Value::String},
        {"vec2", Value::Vec2},
        {"vec3", Value::Vec3},
        {"vec4", Value::Vec4},
        {"quat", Value::Quat},
        {"color", Value::Color},
        {"object", Value::Object},
        {"list", Value::List},
        {"map", Value::Map},
        {"dvec3", Value::Dvec3},
    }};
};

// The keys stay empty for a list. The C form borrows the texts and the collections of the values, which the collection keeps unchanged for as long as it lives, and it holds a null in the place of an object, which never crosses.
struct Variant::Collection {
    std::vector<std::string> keys;
    std::vector<Variant> values;
    std::vector<HaylenString> contractKeys;
    std::vector<HaylenVariant> contractValues;
    bool crossing = true;
};

inline Variant Variant::fromBool(bool value) noexcept {
    return Variant(Data(std::in_place_type<bool>, value));
}

inline Variant Variant::fromInteger(std::int64_t value) noexcept {
    return Variant(Data(std::in_place_type<std::int64_t>, value));
}

inline Variant Variant::fromNumber(double value) noexcept {
    return Variant(Data(std::in_place_type<double>, value));
}

inline Variant Variant::fromString(std::string value) noexcept {
    return Variant(Data(std::in_place_type<std::string>, std::move(value)));
}

inline Variant Variant::fromVec2(math::Vec2 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec2>, value));
}

inline Variant Variant::fromVec3(math::Vec3 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec3>, value));
}

inline Variant Variant::fromVec4(math::Vec4 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec4>, value));
}

inline Variant Variant::fromDVec3(math::DVec3 value) noexcept {
    return Variant(Data(std::in_place_type<math::DVec3>, value));
}

inline Variant Variant::fromQuat(math::Quat value) noexcept {
    return Variant(Data(std::in_place_type<math::Quat>, value));
}

inline Variant Variant::fromColor(math::Color value) noexcept {
    return Variant(Data(std::in_place_type<math::Color>, value));
}

inline Variant Variant::fromObject(Object value) noexcept {
    return Variant(Data(std::in_place_type<Object>, value));
}

inline Variant Variant::fromList(std::vector<Variant> items) {
    return Variant(Data(std::in_place_type<List>, List{.collection = makeCollection({}, std::move(items))}));
}

inline Variant Variant::fromMap(std::vector<std::pair<std::string, Variant>> entries) {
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

inline bool Variant::getBool() const {
    if (const bool* value = std::get_if<bool>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Boolean);
}

// A number without a fraction reads as an integer, since scripts and files do not always tell the two apart.
inline std::int64_t Variant::getInteger() const {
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

inline double Variant::getNumber() const {
    if (const double* value = std::get_if<double>(&data)) {
        return *value;
    }

    if (const std::int64_t* value = std::get_if<std::int64_t>(&data)) {
        return static_cast<double>(*value);
    }

    throwWrongKind(Kind::Number);
}

inline const std::string& Variant::getString() const {
    if (const std::string* value = std::get_if<std::string>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::String);
}

inline math::Vec2 Variant::getVec2() const {
    if (const math::Vec2* value = std::get_if<math::Vec2>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec2);
}

inline math::Vec3 Variant::getVec3() const {
    if (const math::Vec3* value = std::get_if<math::Vec3>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec3);
}

inline math::Vec4 Variant::getVec4() const {
    if (const math::Vec4* value = std::get_if<math::Vec4>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec4);
}

inline math::DVec3 Variant::getDVec3() const {
    if (const math::DVec3* value = std::get_if<math::DVec3>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Dvec3);
}

inline math::Quat Variant::getQuat() const {
    if (const math::Quat* value = std::get_if<math::Quat>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Quat);
}

inline math::Color Variant::getColor() const {
    if (const math::Color* value = std::get_if<math::Color>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Color);
}

inline Variant::Object Variant::getObject() const {
    if (const Object* value = std::get_if<Object>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Object);
}

inline std::span<const Variant> Variant::getList() const {
    return getCollection(Kind::List).values;
}

inline std::span<const std::string> Variant::getKeys() const {
    return getCollection(Kind::Map).keys;
}

inline std::span<const Variant> Variant::getValues() const {
    return getCollection(Kind::Map).values;
}

inline const Variant* Variant::find(std::string_view key) const {
    const Collection& map = getCollection(Kind::Map);
    const auto found = std::ranges::lower_bound(map.keys, key, {}, [](const std::string& known) { return std::string_view(known); });
    if (found == map.keys.end() || *found != key) {
        return nullptr;
    }

    return &map.values[static_cast<std::size_t>(found - map.keys.begin())];
}

inline bool Variant::canCross() const noexcept {
    if (const List* list = std::get_if<List>(&data)) {
        return list->collection->crossing;
    }

    if (const Map* map = std::get_if<Map>(&data)) {
        return map->collection->crossing;
    }

    return getKind() != Kind::Object;
}

inline HaylenVariant Variant::getContractValue() const noexcept {
    HaylenVariant result{};
    if (!canCross()) {
        return result;
    }

    switch (getKind()) {
    case Kind::Boolean:
        result.kind = HAYLEN_VARIANT_BOOL;
        result.value.boolean = getBool();
        break;
    case Kind::Integer:
        result.kind = HAYLEN_VARIANT_INTEGER;
        result.value.integer = getInteger();
        break;
    case Kind::Number:
        result.kind = HAYLEN_VARIANT_NUMBER;
        result.value.number = getNumber();
        break;
    case Kind::String:
        result.kind = HAYLEN_VARIANT_STRING;
        result.value.string = {getString().data(), getString().size()};
        break;
    case Kind::Vec2:
        result.kind = HAYLEN_VARIANT_VEC2;
        result.value.vec2 = {getVec2().x, getVec2().y};
        break;
    case Kind::Vec3:
        result.kind = HAYLEN_VARIANT_VEC3;
        result.value.vec3 = {getVec3().x, getVec3().y, getVec3().z};
        break;
    case Kind::Vec4:
        result.kind = HAYLEN_VARIANT_VEC4;
        result.value.vec4 = {getVec4().x, getVec4().y, getVec4().z, getVec4().w};
        break;
    case Kind::Quat:
        result.kind = HAYLEN_VARIANT_QUAT;
        result.value.quat = {getQuat().x, getQuat().y, getQuat().z, getQuat().w};
        break;
    case Kind::Color:
        result.kind = HAYLEN_VARIANT_COLOR;
        result.value.color = {getColor().r, getColor().g, getColor().b, getColor().a};
        break;
    case Kind::Dvec3:
        result.kind = HAYLEN_VARIANT_DVEC3;
        result.value.dvec3 = {getDVec3().x, getDVec3().y, getDVec3().z};
        break;
    case Kind::List: {
        const Collection& items = getCollection(Kind::List);
        result.kind = HAYLEN_VARIANT_LIST;
        result.value.list = {items.contractValues.data(), items.contractValues.size()};
        break;
    }
    case Kind::Map: {
        const Collection& entries = getCollection(Kind::Map);
        result.kind = HAYLEN_VARIANT_MAP;
        result.value.map = {entries.contractKeys.data(), entries.contractValues.data(), entries.contractValues.size()};
        break;
    }
    case Kind::Null:
    case Kind::Object:
        break;
    }

    return result;
}

inline void Variant::throwWrongKind(Kind expected) const {
    throw std::invalid_argument(std::format("Expected a value of the kind \"{}\", but got one of the kind \"{}\".", core::EnumNames<Kind>::name(expected), core::EnumNames<Kind>::name(getKind())));
}

inline void Variant::throwWrongItem(std::size_t index, Kind expected, std::string_view reason) {
    throw std::invalid_argument(std::format("Every item of the list must be a value of the kind \"{}\", and item {} is not. {}", core::EnumNames<Kind>::name(expected), index + 1, reason));
}

inline void Variant::throwOutOfRange(std::int64_t value) {
    throw std::invalid_argument(std::format("The integer {} is out of the range that this value takes.", value));
}

inline void Variant::throwOutOfRange(std::uint64_t value) {
    throw std::invalid_argument(std::format("The integer {} is larger than the largest integer that a value holds.", value));
}

inline bool Variant::isEqual(const Collection& first, const Collection& second) {
    return first.keys == second.keys && first.values == second.values;
}

// The C form is made once here, so handing a list or a map to the plugin contract copies nothing. A value that holds an object, itself or inside a list or a map, leaves the collection unable to cross.
inline std::shared_ptr<const Variant::Collection> Variant::makeCollection(std::vector<std::string> keys, std::vector<Variant> values) {
    auto collection = std::make_shared<Collection>();
    collection->keys = std::move(keys);
    collection->values = std::move(values);
    collection->contractKeys.reserve(collection->keys.size());
    for (const std::string& key : collection->keys) {
        collection->contractKeys.push_back({key.data(), key.size()});
    }

    collection->contractValues.reserve(collection->values.size());
    for (const Variant& value : collection->values) {
        collection->crossing = collection->crossing && value.canCross();
        collection->contractValues.push_back(value.getContractValue());
    }

    return collection;
}

inline const Variant::Collection& Variant::getCollection(Kind expected) const {
    if (const List* list = std::get_if<List>(&data); list != nullptr && expected == Kind::List) {
        return *list->collection;
    }

    if (const Map* map = std::get_if<Map>(&data); map != nullptr && expected == Kind::Map) {
        return *map->collection;
    }

    throwWrongKind(expected);
}

inline void Variant::requireObjectType(const Object& object, const std::type_info& expected) {
    if (object.type == nullptr || *object.type != expected) {
        throw std::invalid_argument("The object is not of the type that this value takes.");
    }
}

} // namespace haylen::core
