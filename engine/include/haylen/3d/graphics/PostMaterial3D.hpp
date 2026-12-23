#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// A post material of 3D views, an effect that runs a shader of an app or a plugin at a stage of the post chain, such as a vignette or scanlines at the stage of the display, an outline at the stage of the lens or a glow made of passes on smaller images. The shader is a `.shader` package compiled from a source that includes `haylen/3d/post3d.glsl` and declares one program, whose uniforms and textures take their values through `set` and `setTexture`. The material asks the view for the depth, the normals or the motion of its G-buffer when a program of the shader declares the textures that `haylen/3d/post3d.glsl` gives them. A camera that names the material in its post chain may give it values of its own, its `Settings`, which it draws the views of that camera with in place of its own values, so each camera tunes one material. In a view whose camera clears only its depth, the material runs its program on the light that the view adds to what lies behind it too, as `PostEffect3D::Frame` describes. Every method runs on the frame thread.
class PostMaterial3D final : public PostEffect3D {
  public:
    // A pass of the material: the features of the variant of the program of the shader that it draws, as the source declares them with `@feature` and `@variants`, and the number that divides the size of the view into the size of its image, rounded up. Each pass reads the image of the pass before it, the first one the image of the view, and the last one draws the result at the size of the view.
    struct Pass {
        std::vector<std::string> features;
        int scale = 1;
    };

    // The shader, the stage that the material runs at, the display by default, and its passes, where none means one pass of the program itself.
    struct Options {
        graphics::Shader shader;
        Stage stage = Stage::Display;
        std::vector<Pass> passes{};
    };

    // The largest number that divides the size of the view into the image of a pass.
    static constexpr int kMaxScale = 16;

    // The values that a camera gives the material, with the shader that they were set for, which must be the shader of the material.
    struct Settings {
        graphics::Shader shader{};
        graphics::ShaderValues values{};

        [[nodiscard]] bool operator==(const Settings&) const = default;
    };

    // Throws `std::invalid_argument` for a shader that is empty, that holds more or fewer than one program of its source, that declares a multisampled texture, a storage buffer or a texture of its own at a binding of the library, for a pass whose variant the shader lacks, a scale out of range or a last pass whose scale is not 1.
    PostMaterial3D(graphics::Device& device, Options options);
    ~PostMaterial3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;

    // Sets a uniform or a texture of the shader by name, as `graphics::ShaderValues` does, for every camera that gives the material no values of its own.
    void set(std::string_view name, std::span<const float> values);
    void set(std::string_view name, math::Color value);
    void setTexture(std::string_view name, graphics::Texture texture);

    // Sets every value at once. Throws as `graphics::ShaderValues::check` does for values of another shader.
    void setValues(graphics::ShaderValues values);

    // The values that the material draws with when a camera gives it none.
    [[nodiscard]] const graphics::ShaderValues& getValues() const noexcept;

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;

    // Draws the view with the values, whatever settings its camera gives, as an effect made on a post material does with the values of its own options. The values must fit the shader of the material.
    Result draw(const Frame& frame, const graphics::ShaderValues& values);

    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    struct State;

    static void checkShader(const graphics::Shader& shader);
    static void checkPass(const Pass& pass, bool last);

    void drawPasses(const Frame& frame, const graphics::ShaderValues& values, gpu::Device::Image source, gpu::Device::Image target, std::string_view label);

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
