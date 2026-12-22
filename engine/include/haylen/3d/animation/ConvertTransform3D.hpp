#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `convertTransform`: drives one part of a bone from another part of a source bone, each measured from its rest pose along one axis of the bone, such as a corrective bone of the elbow that moves out as the elbow bends, or a wheel whose turn follows how far its axle moved. The value of the source maps from its range onto the range of the driven part, held at the ends, and replaces that part of the local transform of the bone.
class ConvertTransform3D final : public SkeletonModifier3D {
  public:
    // A part of the local transform of a bone, measured from the rest pose: the move along the axis in meters, the turn around it in radians, or the ratio of the scale on it.
    enum class Part : std::uint8_t {
        Position,
        Rotation,
        Scale,
    };

    enum class Axis : std::uint8_t {
        X,
        Y,
        Z,
    };

    // One side of the conversion: the part and the axis, and the range of its values.
    struct Channel {
        Part part = Part::Rotation;
        Axis axis = Axis::X;
        float min = 0.0F;
        float max = 1.0F;
    };

    struct Settings {
        std::string source{};
        std::string bone{};
        Channel from{};
        Channel to{};
    };

    // Throws `std::invalid_argument` for a range of the source whose ends are the same, which maps nothing, and ends that are not finite.
    explicit ConvertTransform3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a bone that the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `source`, `bone`, `from` and `to`, each side an object with `part`, `axis`, `min` and `max`, of a description.
    [[nodiscard]] static std::shared_ptr<ConvertTransform3D> read(const core::JsonReader& description);

  private:
    [[nodiscard]] static float measure(const math::Transform3D& local, const math::Transform3D& rest, const Channel& channel);
    static void write(math::Transform3D& local, const math::Transform3D& rest, const Channel& channel, float value);
    [[nodiscard]] static math::Vec3 unitOf(Axis axis) noexcept;
    [[nodiscard]] static Channel readChannel(const core::JsonReader& description);

    Settings settings;
    std::size_t source = 0;
    std::size_t bone = 0;
    math::Transform3D sourceRest{};
    math::Transform3D boneRest{};
};

} // namespace haylen::animation3d

namespace haylen::core {

template <> struct EnumNames<haylen::animation3d::ConvertTransform3D::Part> : EnumTable<haylen::animation3d::ConvertTransform3D::Part> {
    static constexpr std::array<Entry, 3> kNames{{{"position", Value::Position}, {"rotation", Value::Rotation}, {"scale", Value::Scale}}};
};

template <> struct EnumNames<haylen::animation3d::ConvertTransform3D::Axis> : EnumTable<haylen::animation3d::ConvertTransform3D::Axis> {
    static constexpr std::array<Entry, 3> kNames{{{"x", Value::X}, {"y", Value::Y}, {"z", Value::Z}}};
};

} // namespace haylen::core
