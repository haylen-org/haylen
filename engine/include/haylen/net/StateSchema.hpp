#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::net {

// Describes the types of the objects that a `StateReplicator` shares between the players of a match: the fields of each type with the range and the precision that decide their bits on the network, who receives them, who writes them and how a player shows them between two steps. Every player describes the same types in the same order, which `getHash` tells two players apart by.
class StateSchema final {
  public:
    static constexpr std::size_t kMaxTypes = 4096;
    static constexpr std::size_t kMaxFields = 64;
    static constexpr std::size_t kMaxTextSize = 255;

    enum class FieldKind : std::uint8_t { Boolean, Integer, Number, Vec2, Vec3, Quat, Color, String };

    // Who receives a field: everyone, only the owner of the object, such as its ammunition, or everyone but the owner.
    enum class Audience : std::uint8_t { Everyone, Owner, Others };

    // Who writes a field: the authority of the match, or the owner of the object while a player owns it, such as the place that the head of a player looks at.
    enum class Writer : std::uint8_t { Authority, Owner };

    struct Field {
        std::string name{};
        FieldKind kind = FieldKind::Number;

        // The smallest and the largest value of an integer, a number, or each component of a vector or a color. An integer without a range takes 32 bits with a sign, and a color without one goes from 0 to 1.
        std::optional<double> min{};
        std::optional<double> max{};

        // The step between two values of a number or a component, and the largest error in radians of a rotation. A number with a range and no precision takes 16 bits, and one with neither travels as a float of 32 bits.
        std::optional<double> precision{};

        // The most bytes of a string.
        std::size_t maxSize = 64;

        Audience audience = Audience::Everyone;
        Writer writer = Writer::Authority;

        // Whether a player shows the values between two received steps, for a number, a vector, a rotation or a color.
        bool interpolate = false;

        // The change between two received steps from which the value jumps instead, such as a teleport, in the unit of the field, or 0 for a value that never jumps.
        double snapDistance = 0.0;

        // Whether a change of the value that a player shows is an event.
        bool notify = false;

        // The value of an object that nobody wrote yet, which is false, 0 or the end of the range closest to it, a rotation without a turn, white or an empty string when it is missing.
        std::optional<core::Variant> initial{};
    };

    struct Type {
        std::string name{};
        std::vector<Field> fields{};

        // The field that holds the place of the object, a vector, from which the distance to the viewpoint of a player is measured, or an empty name.
        std::string position{};

        // How soon the changes of an object travel when they do not all fit, compared with the other objects.
        double priority = 1.0;

        // The distance from the viewpoint of a player within which it receives the object, or 0 for any distance.
        double radius = 0.0;
    };

    // Adds a type and returns its index. Throws `std::invalid_argument` for a name that another type or field has, and for a field whose options do not fit its kind.
    std::size_t add(Type type);

    [[nodiscard]] std::span<const Type> getTypes() const noexcept {
        return types;
    }

    [[nodiscard]] std::optional<std::size_t> findType(std::string_view name) const noexcept;
    [[nodiscard]] static std::optional<std::size_t> findField(const Type& type, std::string_view name) noexcept;

    // A hash of everything that decides the bits of a packet, which differs between two players whose types differ. Every packet of a replicator carries a part of it.
    [[nodiscard]] std::uint32_t getHash() const;

  private:
    static void checkField(const Type& type, const Field& field);
    [[noreturn]] static void refuse(const Type& type, const Field& field, std::string_view reason);

    std::vector<Type> types;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::StateSchema::FieldKind> : EnumTable<haylen::net::StateSchema::FieldKind> {
    static constexpr std::array<Entry, 8> kNames{{{"boolean", Value::Boolean}, {"integer", Value::Integer}, {"number", Value::Number}, {"vec2", Value::Vec2}, {"vec3", Value::Vec3}, {"quat", Value::Quat}, {"color", Value::Color}, {"string", Value::String}}};
};

template <> struct EnumNames<haylen::net::StateSchema::Audience> : EnumTable<haylen::net::StateSchema::Audience> {
    static constexpr std::array<Entry, 3> kNames{{{"everyone", Value::Everyone}, {"owner", Value::Owner}, {"others", Value::Others}}};
};

template <> struct EnumNames<haylen::net::StateSchema::Writer> : EnumTable<haylen::net::StateSchema::Writer> {
    static constexpr std::array<Entry, 2> kNames{{{"authority", Value::Authority}, {"owner", Value::Owner}}};
};

} // namespace haylen::core
