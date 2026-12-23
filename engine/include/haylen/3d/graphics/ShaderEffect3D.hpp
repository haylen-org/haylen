#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The base of an effect of the post chain that draws one shader package of 3D of the app through a post material, such as the pixelation or the halftone: the effect turns its options into the values of the shader in `render` and the base runs its passes. The package loads with the first view that runs the effect. An effect that leaves every view as its options say and reads no more than its own pixels in the tiles of a capture needs to say no more.
class ShaderEffect3D : public PostEffect3D {
  public:
    ~ShaderEffect3D() override;

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  protected:
    // The shader package of the effect, the stage it runs at, what its shader reads of a view, which the effect knows before the package loads, and the passes of its post material.
    struct Program {
        std::string_view package;
        Stage stage = Stage::Output;
        Needs needs{};
        std::vector<PostMaterial3D::Pass> passes{};
    };

    ShaderEffect3D(graphics::Device& device, Program program);

    // The post material that draws the effect, whose values the effect sets before `draw`.
    [[nodiscard]] PostMaterial3D& prepareMaterial(const Frame& frame);

    // Draws the view with the values of the material.
    Result draw(const Frame& frame);

    // The light of a view that the effect leaves as it is.
    [[nodiscard]] static Result keep(const Frame& frame) noexcept;

    // A color of the options as the shader reads it: as the view writes its colors at the stage of the output, or as light of the image at the stage of the scene, with its alpha.
    [[nodiscard]] static std::array<float, 4> encodeOutput(const Frame& frame, const math::Color& color) noexcept;
    [[nodiscard]] static std::array<float, 4> encodeLight(const Frame& frame, const math::Color& color) noexcept;

    // Throws `std::invalid_argument` for a color that holds a number that is not finite, which the message names, such as `ink of a halftone`.
    static void checkColor(const math::Color& color, std::string_view name);

    // The farthest that the effect may read from a pixel of the frame in pixels inside a tile of a capture, 0 in a whole view, which has no bound.
    [[nodiscard]] static float getReach(const Frame& frame) noexcept;

  private:
    struct State;
    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
