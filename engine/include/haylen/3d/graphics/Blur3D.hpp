#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// The blur of 3D views, which blurs the whole image, such as behind a menu that opens over the game: by the bell of Gauss, by an even box or by a bilateral filter, which smooths the surfaces and keeps the edges between unlike colors. The 3D renderer offers one with the default options under the name `blur`.
class Blur3D final : public ShaderEffect3D {
  public:
    enum class Mode : std::uint8_t {
        Gaussian,
        Box,
        Bilateral,
    };

    // The mode, its radius in points, up to 64, where 0 leaves the view as it is, and the difference between two colors that the bilateral filter takes as an edge.
    struct Options {
        // The largest radius in points.
        static constexpr float kMaxRadius = 64.0F;

        Mode mode = Mode::Gaussian;
        float radius = 6.0F;
        float tolerance = 0.15F;

        // Throws `std::invalid_argument` for a radius outside 0 to 64 or a tolerance that is not a finite number above 0.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Blur3D(graphics::Device& device);
    Blur3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    Options options;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Blur3D::Mode> : EnumTable<haylen::graphics3d::Blur3D::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"gaussian", Value::Gaussian}, {"box", Value::Box}, {"bilateral", Value::Bilateral}}};
};

} // namespace haylen::core
