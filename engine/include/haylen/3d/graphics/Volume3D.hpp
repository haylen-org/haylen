#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class VolumeKit3D;

// The values of a `VolumeData3D` in a box of the world, such as a scan of a body, the heat of a machine or a fire, which a ray through each pixel marches through, so it shows from outside and from inside. A transfer function turns each value into a color and an alpha, and the ray jumps over the blocks of values that show nothing. It takes the lights of the view with their shadows and casts none. `Graphics3DPlugin::createVolume` makes the volumes, and they show once `RenderWorld3D::addPart` adds them to a world.
class Volume3D final : public RenderWorld3D::Part {
  public:
    // The most steps of a ray, which `volume3d.glsl` repeats.
    static constexpr int kMaxSteps = 1024;
    static constexpr int kMaxNoiseOctaves = 8;

    // The color in sRGB and the alpha of a value, from 0 at the start of the window to 1 at its end.
    struct TransferPoint {
        float value = 0.0F;
        math::Color color = math::Color::white();

        friend bool operator==(const TransferPoint&, const TransferPoint&) = default;
    };

    // The noise that eats into the values, by the share `amount` of a value at most, as the flames of a fire need: its cells in each meter of the box, how fast it drifts through the box in meters per second of the time of the world, and its octaves with the strength of each next one.
    struct Noise {
        float amount = 0.0F;
        float frequency = 2.0F;
        math::Vec3 speed{};
        int octaves = 3;
        float gain = 0.5F;
        std::uint16_t seed = 0;

        friend bool operator==(const Noise&, const Noise&) = default;
    };

    // The parts of a volume that no device draws as they are.
    enum class Feature : std::uint8_t {
        CastShadows,
        PathTracing,
    };

    // The box has its center at the origin of the transform and `size` meters along each side, and without a size its longest side is one meter and every cell a cube. The transfer function holds at least one point, in the order of their values, blended between two of them, and the window names the values of the data at its two ends. The density is the share of the light that a meter of the world with an alpha of 1 takes, as the extinction of a medium. The emission adds light to the light that a volume reflects, or to the color of one that is not lit. The crop keeps a part of the box, in shares of its sides from 0 to 1. A step of the ray has a size in cells of the data, and grows where the box needs more than `maxSteps` of them, so no volume ends early.
    struct Options {
        std::shared_ptr<VolumeData3D> data{};
        std::optional<math::Vec3> size{};
        std::vector<TransferPoint> transfer{{.value = 0.0F, .color = {1.0F, 1.0F, 1.0F, 0.0F}}, {.value = 1.0F}};
        math::FloatRange window{0.0F, 1.0F};
        float density = 10.0F;
        math::Color color = math::Color::white();
        float emission = 0.0F;
        Noise noise{};
        math::Box3D crop{math::Vec3{}, math::Vec3{1.0F, 1.0F, 1.0F}};
        float stepSize = 1.0F;
        int maxSteps = 512;
        bool lit = true;
        bool toneMapped = true;
        bool fog = true;
        int renderOrder = 0;
        std::uint32_t layers = 0xFFFFFFFFU;
        bool receivesShadows = true;
        bool visible = true;
        bool pickable = false;
        math::Mat4 transform = math::Mat4::identity();
    };

    // Throws `std::invalid_argument` as `setOptions` does.
    Volume3D(std::shared_ptr<VolumeKit3D> sharedKit, Options value);
    ~Volume3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // The sides of the box in meters before the transform.
    [[nodiscard]] math::Vec3 getSize() const noexcept;

    // The setters throw `std::invalid_argument` for data past the largest 3D texture of the device, a transfer function without points or out of order, an empty window, a crop outside the box and numbers out of range or not finite, and leave the volume as it was. The narrow ones allocate nothing, so a control may drag them in every frame.
    void setOptions(Options value);
    void setTransfer(std::span<const TransferPoint> value);
    void setWindow(math::FloatRange value);
    void setDensity(float value);
    void setCrop(const math::Box3D& value);
    void setColor(math::Color value);
    void setTransform(const math::Mat4& value);

    // How a part of the volume draws, with the sentence that says why where it does not draw as itself.
    [[nodiscard]] static ViewEffect3D::Support getSupport(Feature feature);

    void prepare(RenderWorld3D& world) override;
    [[nodiscard]] bool owns(MeshInstance3D instance) const noexcept override;

    // A ray meets the volume where half of its light is gone, by the values without their noise.
    [[nodiscard]] std::optional<RenderWorld3D::Hit> raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const override;
    [[nodiscard]] std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    struct State;

    static void check(const Options& value);
    static void check(std::span<const TransferPoint> value);
    static void check(math::FloatRange value);
    static void check(const math::Box3D& value);
    static void check(const Noise& value);
    static void checkDensity(float value);
    static void checkColor(math::Color value);

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Volume3D::Feature> : EnumTable<haylen::graphics3d::Volume3D::Feature> {
    static constexpr std::array<Entry, 2> kNames{{{"castShadows", Value::CastShadows}, {"pathTracing", Value::PathTracing}}};
};

} // namespace haylen::core
