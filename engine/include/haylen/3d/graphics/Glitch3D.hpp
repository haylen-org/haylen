#pragma once

#include <string>
#include <vector>

#include "haylen/3d/graphics/ShaderEffect3D.hpp"

namespace haylen::graphics3d {

// The glitch of 3D views, the faults of a broken signal: bands of lines that slip sideways, blocks that show the image from beside them and colors that split. While the person asked the system for less motion, its faults hold still. The 3D renderer offers one with the default options under the name `glitch`.
class Glitch3D final : public ShaderEffect3D {
  public:
    // The strength, a share from 0 to 1, how many times in a second the faults change, where 0 holds them still, the height of a band in points and the farthest that a band slips, as a share of the width of the view.
    struct Options {
        float strength = 0.5F;
        float rate = 10.0F;
        float bandHeight = 8.0F;
        float slip = 0.08F;

        // Throws `std::invalid_argument` for a strength or a slip outside 0 to 1, a rate that is negative or not finite or a band height below 1 or not finite.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Glitch3D(graphics::Device& device);
    Glitch3D(graphics::Device& device, const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    // The seeds that the faults take before they repeat.
    static constexpr float kSeedCycle = 512.0F;

    std::vector<float> times;
    Options options;
};

} // namespace haylen::graphics3d
