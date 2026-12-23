#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// An antialiasing of 3D views that a shader of an app or a plugin writes, such as a filter that smooths the edges of one frame or a method that gathers samples over frames. The shader is a `.shader` package compiled from a source that includes `haylen/3d/antialiasing3d.glsl` and declares one program, whose uniforms and textures take their values through `set` and `setTexture`. The material asks the view for the depth or the motion of its G-buffer when a program of the shader declares the textures that `haylen/3d/post3d.glsl` gives them, and it keeps the image that it drew in the frame before for a shader that declares the history of `haylen/3d/antialiasing3d.glsl`, for every slot of a view and for the added light of a view that has it. Cameras take the material by the name it takes with `Renderer3D::addAntialiasing`. Every method runs on the frame thread.
class AntialiasingMaterial3D final : public Antialiasing3D {
  public:
    // The most offsets that a jitter goes through before it starts again.
    static constexpr std::size_t kMaxJitter = static_cast<std::size_t>(ViewEffect3D::kNoiseFrames);

    // The shader, its passes, as `PostMaterial3D` takes them, where none means one pass of the program itself, and the offsets of the samples of the view in pixels, right and down, each from -0.5 to 0.5, which the frames take in turns, where none leaves the samples at the center of each pixel.
    struct Options {
        graphics::Shader shader;
        std::vector<PostMaterial3D::Pass> passes{};
        std::vector<math::Vec2> jitter{};
    };

    // Throws `std::invalid_argument` as `PostMaterial3D` does for its shader and its passes, and for a jitter of more than `kMaxJitter` offsets or with an offset out of its range.
    AntialiasingMaterial3D(graphics::Device& device, Options options);
    ~AntialiasingMaterial3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // Sets a uniform or a texture of the shader by name, as `graphics::ShaderValues` does.
    void set(std::string_view name, std::span<const float> values);
    void set(std::string_view name, math::Color value);
    void setTexture(std::string_view name, graphics::Texture texture);

    // Sets every value at once. Throws as `graphics::ShaderValues::check` does for values of another shader.
    void setValues(graphics::ShaderValues values);
    [[nodiscard]] const graphics::ShaderValues& getValues() const noexcept;

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float enlargement) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
