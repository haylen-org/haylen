#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"

namespace haylen::nodes3d {

// What a value of the type `ref` of a behavior graph refers to: an object of the glTF file by its index, a delay that the graph scheduled or an event that reached it. The graph never looks inside it.
struct BehaviorReference3D {
    enum class Kind : std::uint8_t {
        None,
        Node,
        Mesh,
        Primitive,
        Material,
        Camera,
        Animation,
        Skin,
        Scene,
        Light,
        LightProfile,
        Environment,
        Delay,
        Event,
    };

    Kind kind = Kind::None;

    // The index of the object, or the number of the delay or the event. The number of a primitive holds the index of its mesh in the upper 32 bits and its own in the lower ones.
    std::uint64_t id = 0;

    [[nodiscard]] static BehaviorReference3D fromPrimitive(std::uint32_t mesh, std::uint32_t primitive) noexcept {
        return {.kind = Kind::Primitive, .id = (static_cast<std::uint64_t>(mesh) << 32U) | primitive};
    }

    // The object that a pointer such as `/nodes/3` names, no object for `null` and an empty text, or none for a text that names nothing that a graph refers to.
    [[nodiscard]] static std::optional<BehaviorReference3D> fromText(std::string_view text);

    [[nodiscard]] bool isNull() const noexcept {
        return kind == Kind::None;
    }

    // Writes the segment of a pointer that names the object at the end of `pointer`, when `pointer` ends at the collection that holds such objects, such as `/nodes/` for a node. Returns whether it does.
    [[nodiscard]] bool appendTo(std::string& pointer) const;

    // The pointer of the object in the object model of the file, such as `/nodes/3`, or `null`.
    [[nodiscard]] std::string toText() const;

    friend bool operator==(const BehaviorReference3D& left, const BehaviorReference3D& right) noexcept = default;

  private:
    [[nodiscard]] std::string getCollection() const;

    // The index that a text writes without a sign, a space or a zero in front, or none.
    [[nodiscard]] static std::optional<std::uint64_t> readIndex(std::string_view text);
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::BehaviorReference3D::Kind> : EnumTable<haylen::nodes3d::BehaviorReference3D::Kind> {
    static constexpr std::array<Entry, 14> kNames{{
        {"none", Value::None},
        {"node", Value::Node},
        {"mesh", Value::Mesh},
        {"primitive", Value::Primitive},
        {"material", Value::Material},
        {"camera", Value::Camera},
        {"animation", Value::Animation},
        {"skin", Value::Skin},
        {"scene", Value::Scene},
        {"light", Value::Light},
        {"lightProfile", Value::LightProfile},
        {"environment", Value::Environment},
        {"delay", Value::Delay},
        {"event", Value::Event},
    }};
};

} // namespace haylen::core
