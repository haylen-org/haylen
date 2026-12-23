#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// What a surface that the engine ships needs of the material, the mesh and the instance that it draws, in the words of the API. An app cannot change the variants of such a surface, so a draw that none of them serves fails with what the draw lacks.
class SurfaceNeeds3D final {
  public:
    // The sentence that a draw of the surface fails with, from the name of its shader package, such as `fur3d`, and the features that the draw asked for, which no variant of the surface takes together.
    [[nodiscard]] static std::string describe(std::string_view package, const graphics::Shader& shader, std::span<const std::string_view> asked);

  private:
    // A feature of the surface program with what a draw changes for a variant that always takes it, and for a variant that never does. An empty text marks a feature that the renderer picks by itself.
    struct Need {
        std::string_view feature;
        std::string_view taken;
        std::string_view refused;
    };

    // The features that name the pass of a variant, whose lines a shader leaves out for a pass that it never draws in.
    static constexpr std::array<std::string_view, 5> kPasses{"additive", "caster", "gbuffer", "outline", "reveal"};

    // The attributes of a mesh, which a variant ignores when it does not take them.
    static constexpr std::array<std::string_view, 4> kAttributes{"color", "normal", "tangent", "uv"};

    static constexpr std::array<Need, 17> kNeeds{{
        {"additive", "", "a material of another alpha mode than \"blend\", or a camera whose \"clear\" is not \"depth\""},
        {"caster", "", "an instance whose \"castsShadows\" is false"},
        {"caustics", "", "a material without caustics"},
        {"color", "a mesh with vertex colors", ""},
        {"gbuffer", "", "a material of the alpha mode \"blend\""},
        {"lit", "a material of the model \"lit\"", "a material of the model \"unlit\""},
        {"mask", "a material of the alpha mode \"mask\" or \"hashed\"", "a material whose alpha mode is neither \"mask\" nor \"hashed\""},
        {"morph", "", "a mesh without morph targets"},
        {"normal", "a mesh with normals", ""},
        {"outline", "", "an instance without an outline"},
        {"reveal", "", "a material of another alpha mode than \"blend\", or a camera whose \"transparency\" is \"sorted\" with a material whose \"reactive\" is false"},
        {"skin", "", "a mesh without a skin"},
        {"soft", "", "a material whose \"softDistance\" is 0"},
        {"tangent", "a mesh with tangents", ""},
        {"transmission", "a material whose \"transmission\" is above 0", "a material whose \"transmission\" is 0"},
        {"transmittance", "a material of the alpha mode \"blend\", or an instance whose \"castsShadows\" is false", "an instance whose \"castsShadows\" is false"},
        {"uv", "a mesh with texture coordinates", ""},
    }};

    // The surfaces that the engine draws its own objects with, by their packages. Every other package that no material takes as its shader belongs to the standard surface.
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 5> kObjects{{{"line3d", "A line of 3D"}, {"octahedral3d", "An impostor of 3D"}, {"point3d", "A set of points of 3D"}, {"sprite3d", "A sprite of 3D"}, {"text3d", "A text of 3D"}}};

    [[nodiscard]] static std::string getSubject(std::string_view package);
    [[nodiscard]] static std::vector<std::string_view> findNeeds(const graphics::Shader& shader, std::span<const std::string_view> asked);
    [[nodiscard]] static std::string_view findText(std::string_view feature, bool taken);
    [[nodiscard]] static bool holds(std::span<const std::string_view> names, std::string_view name);
};

} // namespace haylen::graphics3d
