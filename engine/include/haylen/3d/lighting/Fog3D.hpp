#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::lighting3d {

// The fog of a 3D world, which a world or a camera takes: it hides what lies far from the eye behind light of its own, on every surface whose material takes it and on the background of the view. A copy is the same fog, so a change of its options reaches every world and camera that takes it.
class Fog3D final {
  public:
    // How the fog hides more with the distance: in a straight line from its start to its end, by the share of the light that each meter takes away, as a real fog does, or by the square of that, which keeps what is near clear and closes faster behind it.
    enum class Falloff : std::uint8_t {
        Linear,
        Exponential,
        ExponentialSquared,
    };

    // The options of a fog. The light that it gives by itself is the color times the intensity, in the units that the exposure of a view takes, as the light of an environment, and the share `environment` of it comes from the environment of the view, from the side that each ray looks toward, times the same color. An exponential fog takes the share `density` of the light away in each meter, at the height in the world that `height` names, and thins out above it by the share `heightFalloff` in each meter, 0 for a fog that is the same at any height, and grows denser below it. It starts `startDistance` meters from the eye, and a linear one hides all it can at `endDistance` meters. The fog hides at most `maxOpacity` of a surface, and the share `backgroundOpacity` of that of the background. It scatters the share `scattering` of the light of the lights, 0 for a fog of its own light alone, which goes on along its way for an anisotropy above 0, so the fog glows around the sun, and back toward the light for one below. A `volumetric` fog also shows the shadows, the lamps and the cookies in the light that it scatters, up to `volumetricDistance` meters from the eye, and goes on behind them with the glow of the sun alone.
    struct Options {
        Falloff falloff = Falloff::Exponential;
        math::Color color = math::Color::fromHex(0xB8C4CFFF);
        float intensity = 1.0F;
        float environment = 0.0F;
        float density = 0.02F;
        float height = 0.0F;
        float heightFalloff = 0.0F;
        float startDistance = 0.0F;
        float endDistance = 100.0F;
        float maxOpacity = 1.0F;
        float backgroundOpacity = 1.0F;
        float scattering = 0.0F;
        float anisotropy = 0.6F;
        bool volumetric = false;
        float volumetricDistance = 100.0F;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // The densest fog, the fastest that it thins out with the height, and the strongest that it sends light on or back.
    static constexpr float kMaxDensity = 100.0F;
    static constexpr float kMaxHeightFalloff = 100.0F;
    static constexpr float kMaxAnisotropy = 0.95F;

    // Throws `std::invalid_argument` with a sentence for options that `setOptions` refuses.
    [[nodiscard]] static Fog3D create(const Options& options);

    // Takes new options, which the next frame draws. Throws `std::invalid_argument` for a number that is not finite or lies outside its range, an end that does not lie past the start, or a fog that thins out with the height without the exponential falloffs, with a sentence that names the option.
    void setOptions(const Options& value);
    [[nodiscard]] const Options& getOptions() const noexcept;

    // A number that no other fog of the process takes, and the version, which grows with every change of the options.
    [[nodiscard]] std::uint32_t getId() const noexcept;
    [[nodiscard]] std::uint32_t getVersion() const noexcept;

    [[nodiscard]] bool operator==(const Fog3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;

    explicit Fog3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void check(const Options& options);

    std::shared_ptr<State> state;
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::Fog3D::Falloff> : EnumTable<haylen::lighting3d::Fog3D::Falloff> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"exponential", Value::Exponential}, {"exponentialSquared", Value::ExponentialSquared}}};
};

} // namespace haylen::core
