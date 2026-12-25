#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/WaveSpectrum3D.hpp"

namespace haylen::graphics3d {

class WaterKit3D;

// The water of a render world, which moves the surfaces that draw with its material, a material of the water surface shader of the engine, such as the grid of a sea or the mesh of a pool that the app adds itself. Its long waves are the same sums that `math::GerstnerWaves3D` gives the physics, so what floats rides the waves that show, and the water of a wind adds the short waves of its spectrum on the GPU, which only the eye sees. It sinks under what pushes it, whose wake runs away as waves and leaves foam behind, flows with a current like a river, gathers the light of the suns into lines on what lies under it, fills the view of a camera that dives and shows nothing inside the boxes that keep it out, such as the dry hold of a boat. `Graphics3DPlugin::createWater` makes it, and it moves once `RenderWorld3D::addPart` adds it to a world. A material belongs to one water, and it keeps what the water wrote last once the water leaves its world.
class Water3D final : public RenderWorld3D::Part {
  public:
    // The most waves that the water surface shader sums, the most pushers and the most boxes that keep the water out.
    static constexpr std::size_t kMaxWaves = 16;
    static constexpr std::size_t kMaxPushers = 8;
    static constexpr std::size_t kMaxExclusions = 8;

    // The most texels along a side of each square of the short waves.
    static constexpr int kMaxDetailSize = 256;

    // The most texels along a side of the square that holds the wakes.
    static constexpr int kMaxWakeSize = 512;

    // The most texels along a side of the picture of the caustics.
    static constexpr int kMaxCausticsSize = 512;

    // The parts of the water that depend on the device, on its material or on the other waters of its world: the short waves of a wind, the wakes of what pushes the water, what it mirrors besides the sky, the lines of light on what lies under it and the view of a camera under water.
    enum class Feature : std::uint8_t {
        Detail,
        Wake,
        Reflections,
        Caustics,
        Underwater,
    };

    // What the water mirrors around the light of the sky and of the reflection probes, which it always takes: nothing more, the opaque surfaces that the view already shows, which costs a search over the screen for each pixel of water that transmits light, or the whole world, drawn once more for each view as still water mirrors it and tilted by the waves.
    enum class Reflections : std::uint8_t {
        Sky,
        Screen,
        Planar,
    };

    // What pushes the water in the world, such as a boat, a duck or a person who wades through it: where it stands, its radius in meters and how deep the water sinks under it in meters. The water rises in a ring around it with foam, and one that comes, moves or leaves sends waves out. What floats on the water of 3D physics keeps to the waves alone.
    struct Pusher {
        math::Vec3 center{};
        float radius = 0.5F;
        float depth = 0.1F;
    };

    // The current of the water in meters per second, which carries its ripples, its foam and its wakes, as the water of 3D physics carries what floats: a velocity along `x` and `z` of the world, to which a map adds the velocity of each place, such as a river that runs faster in its middle. The map holds rows of `columns` velocities, row by row from its corner at the lowest `x` and `z`, over an area of the size in meters along `x` and `z` around a center.
    struct Flow {
        math::Vec2 velocity{};
        std::vector<math::Vec2> map{};
        int columns = 0;
        math::Vec3 center{};
        math::Vec2 size{};
    };

    struct Options {
        std::optional<Material3D> material{};

        // The long waves, or the sea of a wind, whose long waves take their place and whose short waves the GPU adds.
        math::GerstnerWaves3D waves{};
        std::optional<math::WaveSpectrum3D> spectrum{};

        // The time of the water in seconds, which its waves, its ripples, its foam, its current, its wake and its caustics all follow, such as the time of the water of the physics, or nothing for the time of the world.
        std::optional<double> time{};

        // Where the zero of the render world lies in the space of the waves, such as the origin of the tree of its nodes, so the waves stay in place as that origin moves. A world that shifts its origin moves it.
        math::DVec3 origin{};
        std::vector<Pusher> pushers{};
        std::vector<math::Obb3D> exclusions{};
        Flow flow{};

        // The texels along a side of each of the three squares that hold the short waves, 64, 128 or 256, or 0 for a sea of its long waves alone.
        int detailSize = kMaxDetailSize;

        // The seconds after which the foam of a short wave that broke keeps about a third of itself.
        float foamLife = 2.0F;

        // The texels along a side of the square that holds the wakes, 128, 256 or 512, or 0 for water that only sinks under what pushes it, with the side of the square in meters and the seconds after which a wave of a wake keeps about a third of itself.
        int wakeSize = kMaxWakeSize;
        float wakeArea = 40.0F;
        float wakeLife = 6.0F;

        // The middle of the square of the wakes in the world, such as the boat of the player, or nothing for the camera of the first view of the world in each frame.
        std::optional<math::Vec3> wakeCenter{};

        // The height of the still water in the world, around which the waves rise and sink and which mirrors the world.
        float level = 0.0F;

        // What the water mirrors. The size of the planar reflections against the view, from 0.1 to 1, and the layers that they show, such as those without the grass of a shore, count for `Planar` alone.
        Reflections reflections = Reflections::Sky;
        float reflectionScale = 0.5F;
        std::uint32_t reflectionLayers = 0xFFFFFFFFU;

        // Whether the directional lights without a cookie of their own draw the moving net of light on everything under the level that their light reaches, which one water of a world does at a time, with the texels along a side of its picture, 128, 256 or 512, the meters along that side and the depth in meters where its lines are sharpest.
        bool caustics = false;
        int causticsSize = 256;
        float causticsArea = 6.0F;
        float causticsDepth = 2.0F;

        // Whether a camera under the surface, over which the mesh of the water lies, sees through the water, in its color and as far as its material lets the light through.
        bool underwater = true;
    };

    // Throws `std::invalid_argument` for options without a material of the water surface shader, with both waves and a spectrum, with a detail size other than 0, 64, 128 or 256, a wake size other than 0, 128, 256 or 512, a caustics size other than 128, 256 or 512, a reflection scale outside of 0.1 to 1 and a foam life, a wake area, a wake life, a caustics area or a caustics depth that is not finite and above 0, and for what the setters refuse.
    Water3D(std::shared_ptr<WaterKit3D> sharedKit, Options value);
    ~Water3D() override;

    // The options with what the setters changed, whose waves are the long waves of the spectrum when the water has one.
    [[nodiscard]] const Options& getOptions() const noexcept;

    // Sets the waves, which take the spectrum away. Throws `std::invalid_argument` for more than `kMaxWaves` waves.
    void setWaves(math::GerstnerWaves3D value);

    // Sets the sea of a wind with its long and its short waves, or takes it away with nothing, which leaves water without waves.
    void setSpectrum(std::optional<math::WaveSpectrum3D> value);

    // Sets the time of the water, or lets it follow the time of the world with nothing. Throws `std::invalid_argument` for a time that is not finite.
    void setTime(std::optional<double> value);

    // Throws `std::invalid_argument` for an origin that is not finite.
    void setOrigin(const math::DVec3& value);

    // Throws `std::invalid_argument` for more than `kMaxPushers` pushers or one with a number that is not finite, a radius that is not above 0 or a depth below 0.
    void setPushers(std::vector<Pusher> value);

    // Throws `std::invalid_argument` for more than `kMaxExclusions` boxes or a box whose numbers are not finite or whose half extents are not above zero.
    void setExclusions(std::vector<math::Obb3D> value);

    // Throws `std::invalid_argument` for velocities that are not finite or above what a half float holds, and for a map whose velocities fill no rows of its columns, that has no center and no size above zero or that is larger than a texture of the device.
    void setFlow(Flow value);

    // Throws `std::invalid_argument` for a center that is not finite.
    void setWakeCenter(std::optional<math::Vec3> value);

    // Throws `std::invalid_argument` for a level that is not finite.
    void setLevel(float value);
    void setReflections(Reflections value) noexcept;
    void setCaustics(bool value) noexcept;
    void setUnderwater(bool value) noexcept;

    // The height in meters from trough to crest, the mean of the highest third, of the short waves that the water draws and that the physics does not see, 0 for water without them.
    [[nodiscard]] float getDetailHeight() const noexcept;

    // How a part of the water runs on this device, with the sentence that says why where it does not run as itself.
    [[nodiscard]] ViewEffect3D::Support getSupport(Feature feature) const;

    void precede(Renderer3D& renderer, const RenderWorld3D::View& view) override;
    [[nodiscard]] Effect getEffect(const RenderWorld3D& world, const RenderWorld3D::View& view) override;
    void see(const RenderWorld3D::View& view) override;
    void prepare(RenderWorld3D& world) override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Water3D::Feature> : EnumTable<haylen::graphics3d::Water3D::Feature> {
    static constexpr std::array<Entry, 5> kNames{{{"detail", Value::Detail}, {"wake", Value::Wake}, {"reflections", Value::Reflections}, {"caustics", Value::Caustics}, {"underwater", Value::Underwater}}};
};

template <> struct EnumNames<haylen::graphics3d::Water3D::Reflections> : EnumTable<haylen::graphics3d::Water3D::Reflections> {
    static constexpr std::array<Entry, 3> kNames{{{"sky", Value::Sky}, {"screen", Value::Screen}, {"planar", Value::Planar}}};
};

} // namespace haylen::core
