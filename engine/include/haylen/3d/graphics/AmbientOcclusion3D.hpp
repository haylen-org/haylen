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

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics3d {

// The ambient occlusion of the surfaces of 3D views, which darkens the light of the sky, the ambient and hemisphere lights, in creases, corners and the gaps between objects, where the surfaces around a point hide much of the sky above it. It measures at half the size of the view either by the horizons that the surfaces around each point raise along two slices of its hemisphere, which give the share of the cosine-weighted sky it sees and which a denoiser gathers over the frames as the slices turn, or by how many of 12 points spread through its hemisphere lie behind what the view sees, and then blurs that at the size of the view across surfaces of one depth only into the red channel of the occlusion image, so the darkening of one surface never bleeds onto another. The horizons measure on the modern tier and the points on the portable tier, unless the options name a method. The 3D renderer offers one with the default options under the name `ambientOcclusion`, and an app adds others with options of their own through `Renderer3D::addEffect`.
class AmbientOcclusion3D final : public ViewEffect3D {
  public:
    enum class Method : std::uint8_t {
        Horizons,
        Hemisphere,
    };

    // The radius in meters within which surfaces hide one another, the strength of the darkening, the bias of the points of the hemisphere, the share of the radius by which a surface must lie in front of a point to hide it, which keeps flat surfaces from darkening themselves, the method, which follows the tier when it is empty, and the share of the history of the horizons that each frame keeps.
    struct Options {
        float radius = 0.5F;
        float intensity = 1.0F;
        float bias = 0.05F;
        std::optional<Method> method;
        float history = 0.9F;

        // Throws `std::invalid_argument` for a radius that is not a finite number above 0, an intensity below 0, a bias outside 0 to 1 and a history that `Denoiser3D::Options::check` refuses.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit AmbientOcclusion3D(graphics::Device& device);
    AmbientOcclusion3D(graphics::Device& device, const Options& options);
    ~AmbientOcclusion3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    // The method that the effect measures by on a device of the tier with the capabilities: the method of the options or of the tier, and the points where the device draws no half floats, which the horizons gather their history in.
    [[nodiscard]] Method getMethod(Tier3D tier, const gpu::Device::Capabilities& capabilities) const noexcept;

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Outputs getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    bool render(const Surfaces& surfaces) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::AmbientOcclusion3D::Method> {
    using Value = haylen::graphics3d::AmbientOcclusion3D::Method;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"horizons", Value::Horizons}, {"hemisphere", Value::Hemisphere}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
