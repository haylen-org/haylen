#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics3d {

// The depth of field of 3D views, which keeps sharp what lies in focus and blurs what lies in front of it and behind it into the discs of light, or the shapes of the blades of an aperture, that a lens draws from bright points out of focus. The blur grows with the distance from a band in focus over transitions in meters, follows the lens, the aperture and the sensor of the physical camera of the view, or grows away from a band across the image, as the lens of a tilt-shift camera makes a scene look like a model. A sharp surface in front of a blurred background keeps its edge, and a blurred surface in front spreads over what lies behind it. The 3D renderer offers one with the default options under the name `depthOfField`.
class DepthOfField3D final : public PostEffect3D {
  public:
    // What decides the blur: the distances of the options, the physical camera of the view, or a band across the image.
    enum class Mode : std::uint8_t {
        Distance,
        Physical,
        TiltShift,
    };

    // The distance in meters that lies in focus, which the physical mode takes as the distance its lens focuses at, the half width in meters of the band around it that stays sharp, and the meters over which the blur grows to its most in front of that band and behind it. The most blur as a share of the height of the image, and the blades of the aperture, 0 for a round one or 3 to 16. The band of a tilt shift: its middle as a share of the height of the image from the top, its half width and the share of the height over which the blur grows away from it.
    struct Options {
        Mode mode = Mode::Distance;
        float focusDistance = 10.0F;
        float focusRange = 1.0F;
        float nearTransition = 2.0F;
        float farTransition = 10.0F;
        float maxBlur = 0.01F;
        int blades = 0;
        float bandCenter = 0.5F;
        float bandWidth = 0.1F;
        float bandTransition = 0.2F;

        // Throws `std::invalid_argument` for a distance or a transition that is not a finite number above 0, a range below 0, a most blur outside 0 to 0.05, blades outside 0 or 3 to 16, or a band outside the image.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit DepthOfField3D(graphics::Device& device);
    DepthOfField3D(graphics::Device& device, const Options& options);
    ~DepthOfField3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    void checkSettings(const PostSettings3D& settings) const override;

    // Throws `std::invalid_argument` in the physical mode for a camera without a physical camera.
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    struct State;
    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::DepthOfField3D::Mode> {
    using Value = haylen::graphics3d::DepthOfField3D::Mode;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"distance", Value::Distance}, {"physical", Value::Physical}, {"tiltShift", Value::TiltShift}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }

    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
