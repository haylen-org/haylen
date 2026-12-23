#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// An effect of the screen of 3D views that a shader of an app or a plugin writes, such as an ambient occlusion of its own, reflections or indirect light, which the lit surfaces of the view then read. The shader is a `.shader` package compiled from a source that includes `haylen/3d/effect3d.glsl` and declares one program, whose uniforms and textures take their values through `set` and `setTexture`. The material asks the view for the motion and for the light of the frame before when a program of the shader declares the textures that the library gives them. A shader that measures each pixel with few samples spreads them by the noise of the library and takes a denoiser, which gathers them over the frames and lets the passes draw at a share of the size of the view. Cameras take the material by the name it takes with `Renderer3D::addEffect`. Every method runs on the frame thread.
class EffectMaterial3D final : public ViewEffect3D {
  public:
    // The image of the light of the screen that the material writes: the share of the light of the sky that reaches each pixel, the reflections or the indirect light.
    enum class Output : std::uint8_t {
        Occlusion,
        Reflections,
        Indirect,
    };

    // The shader, its passes, as `PostMaterial3D` takes them, where none means one pass of the program itself, the image it writes and the options of its denoiser, where none writes what the last pass measured as it is. The last pass takes a scale of its own only with a denoiser, whose result then reaches the size of the view without crossing the edges of its surfaces.
    struct Options {
        graphics::Shader shader;
        std::vector<PostMaterial3D::Pass> passes{};
        Output output = Output::Occlusion;
        std::optional<Denoiser3D::Options> denoise{};
    };

    // Throws `std::invalid_argument` as `PostMaterial3D` does for its shader and its passes, and for options of the denoiser that `Denoiser3D::Options::check` refuses.
    EffectMaterial3D(graphics::Device& device, Options options);
    ~EffectMaterial3D() override;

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
    [[nodiscard]] Outputs getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    bool render(const Surfaces& surfaces) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::EffectMaterial3D::Output> : EnumTable<haylen::graphics3d::EffectMaterial3D::Output> {
    static constexpr std::array<Entry, 3> kNames{{{"occlusion", Value::Occlusion}, {"reflections", Value::Reflections}, {"indirect", Value::Indirect}}};
};

} // namespace haylen::core
