#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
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
        Bool,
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

    // A reference to an object of a C++ type that a value reads but never changes, such as the scene of an event. A null pointer refers to no object.
    struct Object {
        const std::type_info* type = nullptr;
        const void* pointer = nullptr;

        [[nodiscard]] bool operator==(const Object&) const noexcept = default;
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

    // Whether the value crosses the plugin contract as it is: every value but an object, which crosses only as the handle of its registered type, and a list or a map that holds one.
    [[nodiscard]] bool canCross() const noexcept;

    // The C form of the items of a list or of the keys and values of a map, which the value made once and keeps, so a list or a map crosses the plugin contract without a copy. A value that cannot cross holds null in it.
    [[nodiscard]] HaylenVariantList getContractList() const;
    [[nodiscard]] HaylenVariantMap getContractMap() const;

    // Returns the kind that holds values of the C++ type, or nothing for a type that no kind holds. Every arithmetic type is a number or an integer, an enum with names is an integer, a pointer to a class is an object, an optional value is the kind of its value, which an empty optional reads as null, and a `std::vector` of a type that a kind holds is a list, such as the points of a curve in a `std::vector<math::Vec2>`.
    template <typename Value> [[nodiscard]] static constexpr std::optional<Kind> kindOf() noexcept {
        using Plain = std::remove_cvref_t<Value>;
        if constexpr (isOptional<Plain>()) {
            return kindOf<typename Plain::value_type>();
        } else if constexpr (isVector<Plain>()) {
            return kindOf<typename Plain::value_type>().has_value() ? std::optional<Kind>(Kind::List) : std::nullopt;
        } else if constexpr (std::is_same_v<Plain, bool>) {
            return Kind::Bool;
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

    // Reads the value as a C++ value of a type that `kindOf` knows, where an object reads as a pointer to a constant object, null reads as an empty optional and a list reads as a `std::vector` whose items each read as its item type. Throws `std::invalid_argument` for a value of another kind, an integer out of the range of the type, an object of another type and a list with an item that its item type does not take.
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
        {"bool", Value::Bool},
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

} // namespace haylen::core
