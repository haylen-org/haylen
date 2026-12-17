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
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The radial blur of 3D views, which spins the image around a center or zooms it toward that center, as a camera that turns or rushes forward while its shutter is open does, such as for a boost of speed or a hit. While the person asked the system for less motion, views show their light without it. The 3D renderer offers one with the default options under the name `radialBlur`.
class RadialBlur3D final : public PostEffect3D {
  public:
    enum class Mode : std::uint8_t {
        Spin,
        Zoom,
    };

    // The mode, its strength, the angle of the spin in radians from 0 to 1 or the share of the way to the center from 0 to 0.5, the center as a share of the size of the image from its top-left corner, and the lookups, from 4 to 32.
    struct Options {
        Mode mode = Mode::Zoom;
        float strength = 0.1F;
        math::Vec2 center{0.5F, 0.5F};
        int samples = 12;

        // Throws `std::invalid_argument` for a strength outside the range of the mode, a center that is not finite, or samples outside 4 to 32.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit RadialBlur3D(graphics::Device& device);
    RadialBlur3D(graphics::Device& device, const Options& options);
    ~RadialBlur3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    struct State;
    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::RadialBlur3D::Mode> {
    using Value = haylen::graphics3d::RadialBlur3D::Mode;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"spin", Value::Spin}, {"zoom", Value::Zoom}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }

    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
